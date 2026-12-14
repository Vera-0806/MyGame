#define NOMINMAX
#include "TriangleDraw.h"
#include "GraphicsMath.h"

#include <d3d12shader.h>

namespace
{
struct PRIM_VERTEX
{
	Vec3 position;
	Colour colour;
};
}

void TriangleDraw::ScreenSpaceTriangle::init(Core* core)
{
	PRIM_VERTEX vertices[3];
	vertices[0].position = Vec3(0, 1.0f, 0);
	vertices[0].colour = Colour(0, 1.0f, 0);
	vertices[1].position = Vec3(-1.0f, -1.0f, 0);
	vertices[1].colour = Colour(1.0f, 0, 0);
	vertices[2].position = Vec3(1.0f, -1.0f, 0);
	vertices[2].colour = Colour(0, 0, 1.0f);

	init(core, &vertices[0], sizeof(PRIM_VERTEX), 3);

	inputLayout[0] = { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 };
	inputLayout[1] = { "COLOUR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0,D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 };

	inputLayoutDesc.NumElements = 2;
	inputLayoutDesc.pInputElementDescs = inputLayout;
}

void TriangleDraw::ScreenSpaceTriangle::init(Core* core, void* vertices, int vertexSizeInBytes, int numVertices)
{
	D3D12_HEAP_PROPERTIES heapprops = {};
	heapprops.Type = D3D12_HEAP_TYPE_DEFAULT;
	heapprops.CreationNodeMask = 1;
	heapprops.VisibleNodeMask = 1;

	D3D12_RESOURCE_DESC vbDesc = {};
	vbDesc.Width = numVertices * vertexSizeInBytes;
	vbDesc.Height = 1;
	vbDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	vbDesc.DepthOrArraySize = 1;
	vbDesc.MipLevels = 1;
	vbDesc.SampleDesc.Count = 1;
	vbDesc.SampleDesc.Quality = 0;
	vbDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

	core->device->CreateCommittedResource(&heapprops, D3D12_HEAP_FLAG_NONE, &vbDesc, D3D12_RESOURCE_STATE_COMMON, NULL, IID_PPV_ARGS(&vertexBuffer));
	core->uploadResource(vertexBuffer, vertices, numVertices * vertexSizeInBytes, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);

	vbView.BufferLocation = vertexBuffer->GetGPUVirtualAddress();
	vbView.StrideInBytes = vertexSizeInBytes;
	vbView.SizeInBytes = numVertices * vertexSizeInBytes;
}

void TriangleDraw::ScreenSpaceTriangle::draw(Core* core)
{
	core->getCommandList()->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	core->getCommandList()->IASetVertexBuffers(0, 1, &vbView);
	core->getCommandList()->DrawInstanced(3, 1, 0, 0);
}

void TriangleDraw::init(Core* core, ShaderManager& shaders, Mode selectedMode)
{
	mode = selectedMode;
	time = 0.0f;
	const wchar_t* pixelShaderFilename = L"LightsPS.hlsl";
	if (mode == Mode::Basic)
		pixelShaderFilename = L"TrianglePS.hlsl";
	else if (mode == Mode::Pulse)
		pixelShaderFilename = L"PulsePS.hlsl";

	prim.init(core);
	auto* vertexShader = shaders.load(L"TriangleVS.hlsl", "VS", "vs_5_0");
	auto* pixelShader = shaders.load(pixelShaderFilename, "PS", "ps_5_0");

	psos.createPSO(core, "Triangle", vertexShader, pixelShader, prim.inputLayoutDesc);

	if (mode != Mode::Basic)
	{
		ID3D12ShaderReflection* reflection;
		D3DReflect(pixelShader->GetBufferPointer(), pixelShader->GetBufferSize(), IID_PPV_ARGS(&reflection));

		D3D12_SHADER_DESC desc;
		reflection->GetDesc(&desc);

		for (int i = 0; i < desc.ConstantBuffers; i++)
		{
			ConstantBuffer buffer;
			ID3D12ShaderReflectionConstantBuffer* constantBuffer = reflection->GetConstantBufferByIndex(i);
			D3D12_SHADER_BUFFER_DESC cbDesc;
			constantBuffer->GetDesc(&cbDesc);
			buffer.name = cbDesc.Name;

			for (int j = 0; j < cbDesc.Variables; j++)
			{
				ID3D12ShaderReflectionVariable* var = constantBuffer->GetVariableByIndex(j);
				D3D12_SHADER_VARIABLE_DESC vDesc;
				var->GetDesc(&vDesc);

				ConstantBufferVariable bufferVariable;
				bufferVariable.offset = vDesc.StartOffset;
				bufferVariable.size = vDesc.Size;

				buffer.constantBufferData.insert({ vDesc.Name, bufferVariable });
			}

			buffer.init(core, cbDesc.Size);
			psConstantBuffers.push_back(buffer);
		}

		reflection->Release();
	}
}

void TriangleDraw::draw(Core* core, float deltaTime, int width, int height)
{
	core->beginRenderPass();

	if (mode != Mode::Basic)
	{
		time += deltaTime;
		psConstantBuffers[0].update("time", &time);

		if (mode == Mode::Lights)
		{
			Vec4 lights[4];
			for (int i = 0; i < 4; ++i)
			{
				const float angle = time + (i * M_PI / 2.0f);
				lights[i] = Vec4(width / 2.0f + cosf(angle) * (width * 0.3f),
					height / 2.0f + sinf(angle) * (height * 0.3f), 0, 0);
			}
			psConstantBuffers[0].update("lights", lights);
		}

		for (ConstantBuffer& buffer : psConstantBuffers)
		{
			core->getCommandList()->SetGraphicsRootConstantBufferView(1, buffer.getGPUAddress());
			buffer.next();
		}
	}

	psos.bind(core, "Triangle");
	prim.draw(core);
}

void TriangleDraw::release()
{
	psos.release();

	for (ConstantBuffer& buffer : psConstantBuffers)
		buffer.release();
	psConstantBuffers.clear();

	prim.vertexBuffer->Release();
}
