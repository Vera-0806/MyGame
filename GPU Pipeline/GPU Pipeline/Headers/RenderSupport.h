#pragma once

#include "Core.h"
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>

class PSOManager
{
public:
	void createPSO(Core* core, std::string name, ID3DBlob* vs, ID3DBlob* ps, D3D12_INPUT_LAYOUT_DESC layout,
		D3D12_PRIMITIVE_TOPOLOGY_TYPE topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, bool depthEnabled = true);
	void bind(Core* core, std::string name);
	void release();

private:
	std::unordered_map<std::string, ID3D12PipelineState*> psos;
};

struct ConstantBufferVariable
{
	unsigned int offset;
	unsigned int size;
};

class ConstantBuffer
{
public:
	ID3D12Resource* constantBuffer;
	unsigned char* buffer;
	unsigned int cbSizeInBytes;
	unsigned int maxDrawCalls;
	unsigned int offsetIndex;
	std::string name;
	std::map<std::string, ConstantBufferVariable> constantBufferData;

	void init(Core* core, unsigned int sizeInBytes, unsigned int _maxDrawCalls = 1024);
	void update(void* data, unsigned int sizeInBytes);
	void update(std::string name, void* data);
	D3D12_GPU_VIRTUAL_ADDRESS getGPUAddress() const;
	void next();
	void release();
};

class ShaderManager
{
public:
	static std::filesystem::path getShaderPath(const wchar_t* name);
	ID3DBlob* load(const wchar_t* filename, const char* entry, const char* profile);
	void release();

private:
	std::map<std::filesystem::path, ID3DBlob*> shaders;
};

class TextureSet
{
public:
	TextureSet(Core* core, ID3DBlob* pixelShader);
	~TextureSet();

	D3D12_GPU_DESCRIPTOR_HANDLE load(Core* core, const std::filesystem::path& filename,
		const std::filesystem::path& normalMap = {});
	void bind(Core* core) const;

private:
	struct Impl;
	std::unique_ptr<Impl> textures;
};

