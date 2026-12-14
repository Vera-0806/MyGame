#pragma once

#include "Core.h"
#include "GraphicsMath.h"
#include <filesystem>
#include <memory>
#include <vector>

struct STATIC_VERTEX
{
    Vec3 pos;
    Vec3 normal;
    Vec4 tangent;
    float tu;
    float tv;
};
class Mesh
{
public:
    Mesh() = default;
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;
    Mesh(Mesh&& other) noexcept;
    ~Mesh();

    void init(Core* core, void* vertices, int vertexSizeInBytes, int numVertices,
              unsigned int* indices, int numIndices,
              D3D_PRIMITIVE_TOPOLOGY topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    void init(Core* core, std::vector<STATIC_VERTEX> vertices,
              std::vector<unsigned int> indices,
              D3D_PRIMITIVE_TOPOLOGY topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    void draw(Core* core, UINT instanceCount = 1) const;

private:
    ID3D12Resource* vertexBuffer = nullptr;
    ID3D12Resource* indexBuffer = nullptr;
    D3D12_VERTEX_BUFFER_VIEW vbView{};
    D3D12_INDEX_BUFFER_VIEW ibView{};
    D3D12_INPUT_LAYOUT_DESC inputLayoutDesc{};
    unsigned int numMeshIndices = 0;
    D3D_PRIMITIVE_TOPOLOGY topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
};

class ShaderManager;

class GeometryDraw
{
public:
    static constexpr unsigned int MaxTreeInstances = 64;
    enum class BeaconMesh { Box, Sphere };

    GeometryDraw();
    ~GeometryDraw();

    void init(Core* core, ShaderManager& shaders, const char* mode, BeaconMesh beaconMesh = BeaconMesh::Box);
    void draw(Core* core, float time, float aspect);
    void draw(Core* core, const Matrix& viewProjection);
    void drawGame(Core* core, const Matrix& viewProjection, const Vec3& groundHalfSize,
        const std::vector<Matrix>& obstacles, const Matrix& skyClipToWorld);
    void initGrassPatches(Core* core, const std::vector<Vec3>& patches);
    void initTrees(Core* core, ShaderManager& shaders, const std::vector<Vec4>& instances,
        const std::filesystem::path& modelFile, const std::filesystem::path& albedoFile);
    void drawGrass(Core* core, const Matrix& viewProjection, float windTime);
    void drawBeacon(Core* core, const Matrix& world, const Matrix& viewProjection, bool active);
    void release();

private:
    struct Impl;
    std::unique_ptr<Impl> geometry;
};
