#define NOMINMAX
#include "RenderSupport.h"

#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <wrl/client.h>

void PSOManager::createPSO(Core* core, std::string name, ID3DBlob* vs, ID3DBlob* ps, D3D12_INPUT_LAYOUT_DESC layout,
	D3D12_PRIMITIVE_TOPOLOGY_TYPE topologyType, bool depthEnabled)
{
	if (psos.find(name) != psos.end())
		return;

	D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
	desc.InputLayout = layout;
	desc.pRootSignature = core->rootSignature;
	desc.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
	desc.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };

	D3D12_RASTERIZER_DESC rasterDesc = {};
	rasterDesc.FillMode = D3D12_FILL_MODE_SOLID;
	rasterDesc.CullMode = D3D12_CULL_MODE_NONE;
	rasterDesc.FrontCounterClockwise = FALSE;
	rasterDesc.DepthBias = D3D12_DEFAULT_DEPTH_BIAS;
	rasterDesc.DepthBiasClamp = D3D12_DEFAULT_DEPTH_BIAS_CLAMP;
	rasterDesc.SlopeScaledDepthBias = D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS;
	rasterDesc.DepthClipEnable = TRUE;
	rasterDesc.MultisampleEnable = FALSE;
	rasterDesc.AntialiasedLineEnable = FALSE;
	rasterDesc.ForcedSampleCount = 0;
	rasterDesc.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF;
	desc.RasterizerState = rasterDesc;

	D3D12_DEPTH_STENCIL_DESC depthStencilDesc = {};
	depthStencilDesc.DepthEnable = depthEnabled;
	depthStencilDesc.DepthWriteMask = depthEnabled ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
	depthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
	depthStencilDesc.StencilEnable = FALSE;
	desc.DepthStencilState = depthStencilDesc;

	D3D12_BLEND_DESC blendDesc = {};
	blendDesc.AlphaToCoverageEnable = FALSE;
	blendDesc.IndependentBlendEnable = FALSE;
	const D3D12_RENDER_TARGET_BLEND_DESC defaultRenderTargetBlend = {
		FALSE, FALSE, D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
		D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD,
		D3D12_LOGIC_OP_NOOP, D3D12_COLOR_WRITE_ENABLE_ALL
	};
	for (int i = 0; i < D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT; i++)
		blendDesc.RenderTarget[i] = defaultRenderTargetBlend;
	desc.BlendState = blendDesc;

	desc.SampleMask = UINT_MAX;
	desc.PrimitiveTopologyType = topologyType;
	desc.NumRenderTargets = 1;
	desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
	desc.SampleDesc.Count = 1;

	ID3D12PipelineState* pso;
	HRESULT hr = core->device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&pso));
	if (FAILED(hr)) throw std::runtime_error("CreateGraphicsPipelineState failed.");
	psos.insert({ name, pso });
}

void PSOManager::bind(Core* core, std::string name)
{
	core->getCommandList()->SetPipelineState(psos[name]);
}

void PSOManager::release()
{
	for (const auto& entry : psos)
		entry.second->Release();
	psos.clear();
}

std::filesystem::path ShaderManager::getShaderPath(const wchar_t* name)
{
	wchar_t modulePath[MAX_PATH];
	DWORD length = GetModuleFileNameW(NULL, modulePath, MAX_PATH);
	if (length == 0 || length >= MAX_PATH)
		throw std::runtime_error("Unable to locate the shader directory.");

	return std::filesystem::path(modulePath).parent_path() / name;
}

namespace
{

	std::string readShader(const std::filesystem::path& filename)
	{
		std::ifstream file(filename);
		if (!file)
			throw std::runtime_error("Unable to open shader file: " + filename.filename().string());
		std::stringstream buffer;
		buffer << file.rdbuf();
		return buffer.str();
	}

}


ID3DBlob* ShaderManager::load(const wchar_t* filename, const char* entry, const char* profile)
{
	const auto sourcePath = getShaderPath(filename);
	auto cachePath = sourcePath;
	cachePath += L".";
	cachePath += std::filesystem::path(entry).wstring();
	cachePath += L".";
	cachePath += std::filesystem::path(profile).wstring();
	cachePath += L".cso";

	const auto existing = shaders.find(cachePath);
	if (existing != shaders.end())
		return existing->second;

	ID3DBlob* shader = nullptr;
	const auto sourceTime = std::filesystem::last_write_time(sourcePath);
	std::error_code cacheError;
	const auto cacheTime = std::filesystem::last_write_time(cachePath, cacheError);
	if (!cacheError && cacheTime >= sourceTime &&
		SUCCEEDED(D3DReadFileToBlob(cachePath.c_str(), &shader)))
	{
		shaders.emplace(cachePath, shader);
		return shader;
	}

	const std::string source = readShader(sourcePath);
	Microsoft::WRL::ComPtr<ID3DBlob> status;
	const HRESULT hr = D3DCompile(
		source.c_str(), source.size(), NULL, NULL, NULL,
		entry, profile, 0, 0, &shader, status.GetAddressOf());
	if (FAILED(hr))
	{
		const char* message = status ? static_cast<const char*>(status->GetBufferPointer()) : "Shader compilation failed.";
		throw std::runtime_error(sourcePath.filename().string() + " (" + entry + "): " + message);
	}

	D3DWriteBlobToFile(shader, cachePath.c_str(), TRUE);
	shaders.emplace(cachePath, shader);
	return shader;
}

void ShaderManager::release()
{
	for (auto& entry : shaders)
		entry.second->Release();
	shaders.clear();
}

void ConstantBuffer::init(Core* core, unsigned int sizeInBytes, unsigned int _maxDrawCalls)
{
	cbSizeInBytes = (sizeInBytes + 255) & ~255;
	maxDrawCalls = _maxDrawCalls;
	unsigned int cbSizeInBytesAligned = cbSizeInBytes * maxDrawCalls;
	offsetIndex = 0;

	D3D12_HEAP_PROPERTIES heapprops = {};
	heapprops.Type = D3D12_HEAP_TYPE_UPLOAD;
	heapprops.CreationNodeMask = 1;
	heapprops.VisibleNodeMask = 1;
	D3D12_RESOURCE_DESC cbDesc = {};
	cbDesc.Width = cbSizeInBytesAligned;
	cbDesc.Height = 1;
	cbDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	cbDesc.DepthOrArraySize = 1;
	cbDesc.MipLevels = 1;
	cbDesc.SampleDesc.Count = 1;
	cbDesc.SampleDesc.Quality = 0;
	cbDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	core->device->CreateCommittedResource(&heapprops, D3D12_HEAP_FLAG_NONE, &cbDesc, D3D12_RESOURCE_STATE_GENERIC_READ, NULL, IID_PPV_ARGS(&constantBuffer));
	constantBuffer->Map(0, NULL, (void**)&buffer);
}

void ConstantBuffer::update(void* data, unsigned int sizeInBytes)
{
	unsigned int offset = offsetIndex * cbSizeInBytes;
	memcpy(&buffer[offset], data, sizeInBytes);
}

void ConstantBuffer::update(std::string name, void* data)
{
	ConstantBufferVariable cbVariable = constantBufferData.at(name);
	unsigned int offset = offsetIndex * cbSizeInBytes;

	memcpy(&buffer[offset + cbVariable.offset], data, cbVariable.size);
}

D3D12_GPU_VIRTUAL_ADDRESS ConstantBuffer::getGPUAddress() const
{
	return (constantBuffer->GetGPUVirtualAddress() + (offsetIndex * cbSizeInBytes));
}

void ConstantBuffer::next()
{
	offsetIndex++;
	if (offsetIndex >= maxDrawCalls)
		offsetIndex = 0;
}

void ConstantBuffer::release()
{
	if (constantBuffer)
	{
		constantBuffer->Unmap(0, nullptr);
		constantBuffer->Release();
		constantBuffer = nullptr;
		buffer = nullptr;
	}
}
