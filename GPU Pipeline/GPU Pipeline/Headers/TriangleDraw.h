#pragma once

#include "RenderSupport.h"
#include <vector>

class TriangleDraw
{
public:
	enum class Mode { Basic, Pulse, Lights };

	void init(Core* core, ShaderManager& shaders, Mode mode);
	void draw(Core* core, float deltaTime, int width, int height);
	void release();

private:
	struct ScreenSpaceTriangle
	{
		ID3D12Resource* vertexBuffer;
		D3D12_VERTEX_BUFFER_VIEW vbView;
		D3D12_INPUT_ELEMENT_DESC inputLayout[2];
		D3D12_INPUT_LAYOUT_DESC inputLayoutDesc;

		void init(Core* core);
		void init(Core* core, void* vertices, int vertexSizeInBytes, int numVertices);
		void draw(Core* core);
	};

	ScreenSpaceTriangle prim;
	PSOManager psos;
	std::vector<ConstantBuffer> psConstantBuffers;
	Mode mode = Mode::Basic;
	float time = 0.0f;
};
