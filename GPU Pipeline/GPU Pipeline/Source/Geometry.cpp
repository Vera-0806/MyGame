#define NOMINMAX
#define _USE_MATH_DEFINES
#include "Geometry.h"
#include "RenderSupport.h"
#include "GraphicsMath.h"
#include "GEMLoader.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <type_traits>
#include <optional>
#include <stdexcept>
#include <vector>
#include <utility>

namespace
{
static_assert(sizeof(STATIC_VERTEX) == 48);
static_assert(sizeof(Matrix) == 64);

class VertexLayoutCache
{
public:
    static const D3D12_INPUT_LAYOUT_DESC& getStaticLayout()
    {
        static const D3D12_INPUT_ELEMENT_DESC inputLayoutStatic[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"TANGENT",  0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
        };
        static const D3D12_INPUT_LAYOUT_DESC desc = {inputLayoutStatic, 4};
        return desc;
    }
};

}

Mesh::Mesh(Mesh&& other) noexcept
    : vertexBuffer(std::exchange(other.vertexBuffer, nullptr)),
      indexBuffer(std::exchange(other.indexBuffer, nullptr)),
      vbView(other.vbView), ibView(other.ibView),
      inputLayoutDesc(other.inputLayoutDesc), numMeshIndices(other.numMeshIndices),
      topology(other.topology)
{
}

Mesh::~Mesh()
{
    if (indexBuffer) indexBuffer->Release();
    if (vertexBuffer) vertexBuffer->Release();
}

void Mesh::init(Core* core, void* vertices, int vertexSizeInBytes, int numVertices,
                unsigned int* indices, int numIndices, D3D_PRIMITIVE_TOPOLOGY primitiveTopology)
{
    const int indicesPerPrimitive = primitiveTopology == D3D_PRIMITIVE_TOPOLOGY_LINELIST ? 2 : 3;
    if (numVertices <= 0 || numIndices <= 0 || numIndices % indicesPerPrimitive != 0)
        throw std::runtime_error("Invalid mesh primitive count.");
    topology = primitiveTopology;
    for (int i = 0; i < numIndices; i++)
        if (indices[i] >= static_cast<unsigned int>(numVertices))
            throw std::runtime_error("Mesh index is out of bounds.");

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
    HRESULT hr = core->device->CreateCommittedResource(&heapprops, D3D12_HEAP_FLAG_NONE,
        &vbDesc, D3D12_RESOURCE_STATE_COMMON, NULL, IID_PPV_ARGS(&vertexBuffer));
    if (FAILED(hr))
        throw std::runtime_error("Unable to allocate a vertex buffer.");
    core->uploadResource(vertexBuffer, vertices, numVertices * vertexSizeInBytes,
        D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);

    vbView.BufferLocation = vertexBuffer->GetGPUVirtualAddress();
    vbView.StrideInBytes = vertexSizeInBytes;
    vbView.SizeInBytes = numVertices * vertexSizeInBytes;

    D3D12_RESOURCE_DESC ibDesc;
    memset(&ibDesc, 0, sizeof(D3D12_RESOURCE_DESC));
    ibDesc.Width = numIndices * sizeof(unsigned int);
    ibDesc.Height = 1;
    ibDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    ibDesc.DepthOrArraySize = 1;
    ibDesc.MipLevels = 1;
    ibDesc.SampleDesc.Count = 1;
    ibDesc.SampleDesc.Quality = 0;
    ibDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    hr = core->device->CreateCommittedResource(&heapprops, D3D12_HEAP_FLAG_NONE,
        &ibDesc, D3D12_RESOURCE_STATE_COMMON, NULL, IID_PPV_ARGS(&indexBuffer));
    if (FAILED(hr))
        throw std::runtime_error("Unable to allocate an index buffer.");
    core->uploadResource(indexBuffer, indices, numIndices * sizeof(unsigned int),
        D3D12_RESOURCE_STATE_INDEX_BUFFER);

    ibView.BufferLocation = indexBuffer->GetGPUVirtualAddress();
    ibView.Format = DXGI_FORMAT_R32_UINT;
    ibView.SizeInBytes = numIndices * sizeof(unsigned int);
    numMeshIndices = numIndices;
}

void Mesh::init(Core* core, std::vector<STATIC_VERTEX> vertices,
                std::vector<unsigned int> indices, D3D_PRIMITIVE_TOPOLOGY primitiveTopology)
{
    init(core, vertices.data(), sizeof(STATIC_VERTEX), static_cast<int>(vertices.size()),
        indices.data(), static_cast<int>(indices.size()), primitiveTopology);
    inputLayoutDesc = VertexLayoutCache::getStaticLayout();
}

void Mesh::draw(Core* core, UINT instanceCount) const
{
    core->getCommandList()->IASetPrimitiveTopology(topology);
    core->getCommandList()->IASetVertexBuffers(0, 1, &vbView);
    core->getCommandList()->IASetIndexBuffer(&ibView);
    core->getCommandList()->DrawIndexedInstanced(numMeshIndices, instanceCount, 0, 0, 0);
}

namespace
{
STATIC_VERTEX addVertex(Vec3 p, Vec3 n, float tu, float tv)
{
    STATIC_VERTEX v;
    v.pos = p;
    v.normal = n;
    v.tangent = Vec4(0, 0, 0, 1.0f);
    v.tu = tu;
    v.tv = tv;
    return v;
}

void initPlane(Core* core, Mesh& mesh)
{
    std::vector<STATIC_VERTEX> vertices;
    vertices.push_back(addVertex(Vec3(-1, 0, -1), Vec3(0, 1, 0), 0, 0));
    vertices.push_back(addVertex(Vec3(1, 0, -1), Vec3(0, 1, 0), 1, 0));
    vertices.push_back(addVertex(Vec3(-1, 0, 1), Vec3(0, 1, 0), 0, 1));
    vertices.push_back(addVertex(Vec3(1, 0, 1), Vec3(0, 1, 0), 1, 1));

    std::vector<unsigned int> indices;
    indices.push_back(2);
    indices.push_back(1);
    indices.push_back(0);
    indices.push_back(1);
    indices.push_back(2);
    indices.push_back(3);
    mesh.init(core, vertices, indices);
}

struct GrassVertex
{
    Vec3 position;
    float u;
    float v;
    float phase;
};

struct GrassFrame
{
    Matrix viewProjection;
    float time;
    float padding[3];
};

static_assert(sizeof(GrassFrame) == 80);

struct TreeFrame
{
    Matrix viewProjection;
    std::array<Vec4, GeometryDraw::MaxTreeInstances> instances;
};

static_assert(sizeof(TreeFrame) == 64 + GeometryDraw::MaxTreeInstances * 16);

void initGrass(Core* core, Mesh& mesh, const std::vector<Vec3>& patches)
{
    constexpr unsigned int bands = 4;
    const Vec3 cardAxes[] = {Vec3(0.23f, 0, 0), Vec3(0, 0, 0.23f)};
    std::vector<GrassVertex> vertices;
    std::vector<unsigned int> indices;
    for (const Vec3& patch : patches)
    {
        for (int tuft = 0; tuft < 12; ++tuft)
        {
            const int row = tuft / 4;
            const int column = tuft % 4;
            const Vec3 root = patch + Vec3(-0.65f + 0.43f * column + 0.1f * (row % 2),
                0, -0.34f + 0.34f * row);
            const float height = 0.68f + 0.09f * ((row + column) % 3);
            const float phase = root.x * 1.8f + root.z * 1.1f;
            for (const Vec3& axis : cardAxes)
            {
                const auto first = static_cast<unsigned int>(vertices.size());
                for (unsigned int band = 0; band <= bands; ++band)
                {
                    const float t = static_cast<float>(band) / bands;
                    const Vec3 middle = root + Vec3(0, t * height, 0);
                    vertices.push_back({middle - axis, 0, 1 - t, phase});
                    vertices.push_back({middle + axis, 1, 1 - t, phase});
                    if (band < bands)
                    {
                        const auto a = first + band * 2;
                        indices.insert(indices.end(), {a, a + 1, a + 2, a + 2, a + 1, a + 3});
                    }
                }
            }
        }
    }

    mesh.init(core, vertices.data(), sizeof(GrassVertex), static_cast<int>(vertices.size()),
        indices.data(), static_cast<int>(indices.size()));
}

class BezierCurve
{
public:
    explicit BezierCurve(const std::array<Vec3, 4>& points) : controlPoints(points) {}

    Vec3 evaluate(float t) const
    {
        const float u = 1.0f - t;
        return controlPoints[0] * (u * u * u) + controlPoints[1] * (3.0f * u * u * t)
             + controlPoints[2] * (3.0f * u * t * t) + controlPoints[3] * (t * t * t);
    }

private:
    std::array<Vec3, 4> controlPoints;
};

void initBezier(Core* core, Mesh& mesh)
{
    const std::array<Vec3, 4> points = {
        Vec3(-3.1f, -1.1f, 0), Vec3(-1.8f, 2.1f, 0),
        Vec3(1.2f, -2.0f, 0), Vec3(3.1f, 1.1f, 0)
    };
    const BezierCurve curve(points);
    constexpr unsigned int segments = 96;
    std::vector<STATIC_VERTEX> vertices;
    std::vector<unsigned int> indices;

    for (unsigned int i = 0; i <= segments; ++i)
    {
        const float t = static_cast<float>(i) / segments;
        vertices.push_back(addVertex(curve.evaluate(t), Vec3(1, 1, 1), 0, 0));
        if (i > 0)
            indices.insert(indices.end(), {i - 1, i});
    }

    const auto firstControl = static_cast<unsigned int>(vertices.size());
    for (unsigned int i = 0; i < points.size(); ++i)
    {
        Vec3 point = points[i];
        point.z = 0.025f;
        vertices.push_back(addVertex(point, Vec3(0, 1, 1), 0, 0));
        if (i > 0)
            indices.insert(indices.end(), {firstControl + i - 1, firstControl + i});
    }
    mesh.init(core, std::move(vertices), std::move(indices), D3D_PRIMITIVE_TOPOLOGY_LINELIST);
}

struct StaticMeshTransforms
{
    Matrix world;
    Matrix viewProjection;
    Matrix worldInverseTranspose;
};

static_assert(sizeof(StaticMeshTransforms) == 3 * sizeof(Matrix));

class StaticModelShader
{
public:
    void init(Core* core)
    {
        constants.init(core, sizeof(StaticMeshTransforms));
    }

    void updateTransforms(const Matrix& world, const Matrix& viewProjection)
    {
        StaticMeshTransforms transforms{world, viewProjection, world.invert().transpose()};
        constants.update(&transforms, sizeof(transforms));
    }

    void apply(Core* core)
    {
        core->getCommandList()->SetGraphicsRootConstantBufferView(0, constants.getGPUAddress());
        constants.next();
    }

    void release()
    {
        constants.release();
    }

private:
    ConstantBuffer constants{};
};

class Cube : public Mesh
{
public:
    void init(Core* core);
    void draw(Core* core, PSOManager* psos, StaticModelShader* shaders) const
    {
        psos->bind(core, "StaticModelUntextured");
        shaders->apply(core);
        Mesh::draw(core);
    }
};

void Cube::init(Core* core)
{
    std::vector<STATIC_VERTEX> vertices;
    Vec3 p0 = Vec3(-1.0f, -1.0f, -1.0f);
    Vec3 p1 = Vec3(1.0f, -1.0f, -1.0f);
    Vec3 p2 = Vec3(1.0f, 1.0f, -1.0f);
    Vec3 p3 = Vec3(-1.0f, 1.0f, -1.0f);
    Vec3 p4 = Vec3(-1.0f, -1.0f, 1.0f);
    Vec3 p5 = Vec3(1.0f, -1.0f, 1.0f);
    Vec3 p6 = Vec3(1.0f, 1.0f, 1.0f);
    Vec3 p7 = Vec3(-1.0f, 1.0f, 1.0f);

    vertices.push_back(addVertex(p0, Vec3(0.0f, 0.0f, -1.0f), 0.0f, 1.0f));
    vertices.push_back(addVertex(p1, Vec3(0.0f, 0.0f, -1.0f), 1.0f, 1.0f));
    vertices.push_back(addVertex(p2, Vec3(0.0f, 0.0f, -1.0f), 1.0f, 0.0f));
    vertices.push_back(addVertex(p3, Vec3(0.0f, 0.0f, -1.0f), 0.0f, 0.0f));

    vertices.push_back(addVertex(p5, Vec3(0.0f, 0.0f, 1.0f), 0.0f, 1.0f));
    vertices.push_back(addVertex(p4, Vec3(0.0f, 0.0f, 1.0f), 1.0f, 1.0f));
    vertices.push_back(addVertex(p7, Vec3(0.0f, 0.0f, 1.0f), 1.0f, 0.0f));
    vertices.push_back(addVertex(p6, Vec3(0.0f, 0.0f, 1.0f), 0.0f, 0.0f));

    vertices.push_back(addVertex(p4, Vec3(-1.0f, 0.0f, 0.0f), 0.0f, 1.0f));
    vertices.push_back(addVertex(p0, Vec3(-1.0f, 0.0f, 0.0f), 1.0f, 1.0f));
    vertices.push_back(addVertex(p3, Vec3(-1.0f, 0.0f, 0.0f), 1.0f, 0.0f));
    vertices.push_back(addVertex(p7, Vec3(-1.0f, 0.0f, 0.0f), 0.0f, 0.0f));

    vertices.push_back(addVertex(p1, Vec3(1.0f, 0.0f, 0.0f), 0.0f, 1.0f));
    vertices.push_back(addVertex(p5, Vec3(1.0f, 0.0f, 0.0f), 1.0f, 1.0f));
    vertices.push_back(addVertex(p6, Vec3(1.0f, 0.0f, 0.0f), 1.0f, 0.0f));
    vertices.push_back(addVertex(p2, Vec3(1.0f, 0.0f, 0.0f), 0.0f, 0.0f));

    vertices.push_back(addVertex(p3, Vec3(0.0f, 1.0f, 0.0f), 0.0f, 1.0f));
    vertices.push_back(addVertex(p2, Vec3(0.0f, 1.0f, 0.0f), 1.0f, 1.0f));
    vertices.push_back(addVertex(p6, Vec3(0.0f, 1.0f, 0.0f), 1.0f, 0.0f));
    vertices.push_back(addVertex(p7, Vec3(0.0f, 1.0f, 0.0f), 0.0f, 0.0f));

    vertices.push_back(addVertex(p4, Vec3(0.0f, -1.0f, 0.0f), 0.0f, 1.0f));
    vertices.push_back(addVertex(p5, Vec3(0.0f, -1.0f, 0.0f), 1.0f, 1.0f));
    vertices.push_back(addVertex(p1, Vec3(0.0f, -1.0f, 0.0f), 1.0f, 0.0f));
    vertices.push_back(addVertex(p0, Vec3(0.0f, -1.0f, 0.0f), 0.0f, 0.0f));

    std::vector<unsigned int> indices;
    indices.push_back(0);
    indices.push_back(1);
    indices.push_back(2);
    indices.push_back(0);
    indices.push_back(2);
    indices.push_back(3);
    indices.push_back(4);
    indices.push_back(5);
    indices.push_back(6);
    indices.push_back(4);
    indices.push_back(6);
    indices.push_back(7);
    indices.push_back(8);
    indices.push_back(9);
    indices.push_back(10);
    indices.push_back(8);
    indices.push_back(10);
    indices.push_back(11);
    indices.push_back(12);
    indices.push_back(13);
    indices.push_back(14);
    indices.push_back(12);
    indices.push_back(14);
    indices.push_back(15);
    indices.push_back(16);
    indices.push_back(17);
    indices.push_back(18);
    indices.push_back(16);
    indices.push_back(18);
    indices.push_back(19);
    indices.push_back(20);
    indices.push_back(21);
    indices.push_back(22);
    indices.push_back(20);
    indices.push_back(22);
    indices.push_back(23);
    Mesh::init(core, vertices, indices);
}

void initSphere(Core* core, Mesh& mesh, int rings, int segments, float radius)
{
    std::vector<STATIC_VERTEX> vertices;
    for (int lat = 0; lat <= rings; lat++)
    {
        float theta = lat * M_PI / rings;
        float sinTheta = sinf(theta);
        float cosTheta = cosf(theta);
        for (int lon = 0; lon <= segments; lon++)
        {
            float phi = lon * 2.0f * M_PI / segments;
            float sinPhi = sinf(phi);
            float cosPhi = cosf(phi);
            Vec3 position(radius * sinTheta * cosPhi,
                          radius * cosTheta,
                          radius * sinTheta * sinPhi);
            Vec3 normal = position.normalize();
            float tu = 1.0f - (float)lon / segments;
            float tv = 1.0f - (float)lat / rings;
            vertices.push_back(addVertex(position, normal, tu, tv));
        }
    }

    std::vector<unsigned int> indices;
    for (int lat = 0; lat < rings; lat++)
    {
        for (int lon = 0; lon < segments; lon++)
        {
            int current = lat * (segments + 1) + lon;
            int next = current + segments + 1;
            indices.push_back(current);
            indices.push_back(next);
            indices.push_back(current + 1);
            indices.push_back(current + 1);
            indices.push_back(next);
            indices.push_back(next + 1);
        }
    }
    mesh.init(core, vertices, indices);
}

class StaticMesh
{
public:
    std::vector<Mesh*> meshes;

    ~StaticMesh()
    {
        release();
    }

    void init(Core* core, std::string filename)
    {
        if (!std::filesystem::is_regular_file(filename))
            throw std::runtime_error("Static model is missing: " + filename);

        static_assert(sizeof(STATIC_VERTEX) == sizeof(GEMLoader::GEMStaticVertex));
        static_assert(std::is_trivially_copyable_v<STATIC_VERTEX>);
        static_assert(offsetof(STATIC_VERTEX, pos) == offsetof(GEMLoader::GEMStaticVertex, position));
        static_assert(offsetof(STATIC_VERTEX, normal) == offsetof(GEMLoader::GEMStaticVertex, normal));
        static_assert(offsetof(STATIC_VERTEX, tangent) == offsetof(GEMLoader::GEMStaticVertex, tangent));
        static_assert(offsetof(STATIC_VERTEX, tu) == offsetof(GEMLoader::GEMStaticVertex, u));
        static_assert(offsetof(STATIC_VERTEX, tv) == offsetof(GEMLoader::GEMStaticVertex, v));

        GEMLoader::GEMModelLoader loader;
        if (loader.isAnimatedModel(filename))
            throw std::runtime_error("Expected a static GEM model: " + filename);
        std::vector<GEMLoader::GEMMesh> gemmeshes;
        loader.load(filename, gemmeshes);
        for (int i = 0; i < static_cast<int>(gemmeshes.size()); i++)
        {
            Mesh* mesh = new Mesh();
            std::unique_ptr<Mesh> pending(mesh);
            std::vector<STATIC_VERTEX> vertices;
            for (int j = 0; j < static_cast<int>(gemmeshes[i].verticesStatic.size()); j++)
            {
                STATIC_VERTEX v;
                memcpy(&v, &gemmeshes[i].verticesStatic[j], sizeof(STATIC_VERTEX));
                vertices.push_back(v);
            }
            mesh->init(core, vertices, gemmeshes[i].indices);
            meshes.push_back(mesh);
            pending.release();
        }
        if (meshes.empty())
            throw std::runtime_error("No static meshes found in " + filename);
    }

    void release()
    {
        for (Mesh* mesh : meshes)
            delete mesh;
        meshes.clear();
    }
};

}

struct GeometryDraw::Impl
{
    void init(Core* core, ShaderManager& shaders, const char* mode, BeaconMesh beaconMesh)
    {
        auto* vs = shaders.load(L"StaticMesh.hlsl", "VS", "vs_5_0");
        auto* ps = shaders.load(L"StaticMesh.hlsl", "PS", "ps_5_0");
        const bool bezierMode = std::strcmp(mode, "bezier") == 0;
        psos.createPSO(core, "StaticModelUntextured", vs, ps, VertexLayoutCache::getStaticLayout(),
            bezierMode ? D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE : D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE);
        const bool mygame = std::strcmp(mode, "mygame") == 0;
        if (mygame)
        {
            if (beaconMesh == BeaconMesh::Sphere)
                initSphere(core, beaconSphere.emplace(), 24, 32, 1.0f);

            auto* off = shaders.load(L"StaticMesh.hlsl", "BeaconOffPS", "ps_5_0");
            auto* on = shaders.load(L"StaticMesh.hlsl", "BeaconOnPS", "ps_5_0");

            psos.createPSO(core, "BeaconOff", vs, off, VertexLayoutCache::getStaticLayout());
            psos.createPSO(core, "BeaconOn", vs, on, VertexLayoutCache::getStaticLayout());

            auto* groundPs = shaders.load(L"StaticMesh.hlsl", "GroundPS", "ps_5_0");
            auto* obstaclePs = shaders.load(L"StaticMesh.hlsl", "ObstaclePS", "ps_5_0");
            psos.createPSO(core, "GroundLit", vs, groundPs, VertexLayoutCache::getStaticLayout());
            psos.createPSO(core, "ObstacleLit", vs, obstaclePs, VertexLayoutCache::getStaticLayout());

            materials = std::make_unique<TextureSet>(core, groundPs);
            auto* skyVs = shaders.load(L"Sky.hlsl", "VS", "vs_5_0");
            auto* skyPs = shaders.load(L"Sky.hlsl", "PS", "ps_5_0");
            psos.createPSO(core, "Sky", skyVs, skyPs, {}, D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, false);
            skyTexture = materials->load(core, ShaderManager::getShaderPath(L"Models/Textures/MyGameSky.png"));
            skyFrame.init(core, sizeof(Matrix), 8);

            groundTexture = materials->load(core, ShaderManager::getShaderPath(L"Models/Textures/MyGameGround.png"));
            obstacleTexture = materials->load(core, ShaderManager::getShaderPath(L"Models/Textures/MyGameStone.png"),
                ShaderManager::getShaderPath(L"Models/Textures/MyGameStoneNormal.png"));

            auto* grassVs = shaders.load(L"Grass.hlsl", "VS", "vs_5_0");
            auto* grassPs = shaders.load(L"Grass.hlsl", "PS", "ps_5_0");
            static const D3D12_INPUT_ELEMENT_DESC grassLayout[] = {
                {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(GrassVertex, position),
                    D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
                {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(GrassVertex, u),
                    D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
                {"TEXCOORD", 1, DXGI_FORMAT_R32_FLOAT, 0, offsetof(GrassVertex, phase),
                    D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
            };
            psos.createPSO(core, "Grass", grassVs, grassPs, {grassLayout, 3});
            grassTexture = materials->load(core, ShaderManager::getShaderPath(L"Models/Textures/MyGameGrass.png"));
            grassFrame.init(core, sizeof(GrassFrame), 8);
        }

        meshShader.init(core);

        if (bezierMode)
        {
            initBezier(core, bezier.emplace());
            return;
        }

        if (std::strcmp(mode, "gem") == 0)
        {
            model.init(core, ShaderManager::getShaderPath(L"Models/acacia_003.gem").string());
            return;
        }

        const bool geometryMode = std::strcmp(mode, "geometry") == 0;
        const bool scene = mygame || geometryMode;
        if (scene || std::strcmp(mode, "plane") == 0)
            initPlane(core, plane.emplace());
        if (scene || std::strcmp(mode, "cube") == 0)
            cube.emplace().init(core);
        normalDemo = std::strcmp(mode, "normals") == 0;
        if (geometryMode || normalDemo || std::strcmp(mode, "sphere") == 0)
            initSphere(core, sphere.emplace(), 24, 32, 1.0f);
    }

    void draw(Core* deviceCore, float time, float aspect, const Matrix* gameViewProjection = nullptr,
        const Matrix* gameGroundWorld = nullptr, const std::vector<Matrix>* obstacles = nullptr,
        const Matrix* skyClipToWorld = nullptr)
    {
        Core& core = *deviceCore;
        core.beginRenderPass();
        const bool litLevel = materials && gameGroundWorld;
        if (litLevel)
        {
            materials->bind(&core);
            drawSky(&core, *skyClipToWorld);
        }
        psos.bind(&core, "StaticModelUntextured");

        if (bezier)
        {
            const Matrix view = Matrix::lookAt(Vec3(0, 0, -10), Vec3(0, 0, 0), Vec3(0, 1, 0));
            const Matrix projection = Matrix::perspective(0.785398163f, aspect, 0.1f, 100.0f);
            meshShader.updateTransforms(Matrix(), projection.mul(view));
            meshShader.apply(&core);
            bezier->draw(&core);
            return;
        }

        Matrix vp;
        if (gameViewProjection)
        {
            vp = *gameViewProjection;
        }
        else
        {
            const Vec3 eye(11.0f * std::cos(time), 5.0f, 11.0f * std::sin(time));
            const Matrix view = Matrix::lookAt(eye, Vec3(0, 1, 0), Vec3(0, 1, 0));
            const Matrix projection = Matrix::perspective(0.785398163f, aspect, 0.1f, 100.0f);
            vp = projection * view;
        }

        if (plane)
        {
            Mesh& mesh = *plane;
            StaticModelShader* shaders = &meshShader;
            Matrix planeWorld;
            if (litLevel)
            {
                planeWorld = *gameGroundWorld;
            }
            else if (cube)
            {
                planeWorld.scaling(4, 1, 4);
                planeWorld.translation(0, -1, 0);
            }
            if (litLevel)
            {
                psos.bind(&core, "GroundLit");
                core.getCommandList()->SetGraphicsRootDescriptorTable(Core::TextureRootParameter, groundTexture);
            }
            shaders->updateTransforms(planeWorld, vp);
            shaders->apply(&core);
            mesh.draw(&core);
        }

        if (cube)
        {
            Cube& cube = *this->cube;
            StaticModelShader& shaders = meshShader;

            if (litLevel)
            {
                psos.bind(&core, "ObstacleLit");
                core.getCommandList()->SetGraphicsRootDescriptorTable(Core::TextureRootParameter, obstacleTexture);
                for (const Matrix& cubeWorld : *obstacles)
                {
                    shaders.updateTransforms(cubeWorld, vp);
                    shaders.apply(&core);
                    static_cast<const Mesh&>(cube).draw(&core);
                }
                psos.bind(&core, "StaticModelUntextured");
            }
            else
            {
                shaders.updateTransforms(Matrix(), vp);
                cube.draw(&core, &psos, &shaders);
                if (plane)
                {
                    const Matrix cubeWorld = Matrix::translation(Vec3(5.0f, 0, 0));
                    shaders.updateTransforms(cubeWorld, vp);
                    cube.draw(&core, &psos, &shaders);
                }
            }
        }

        if (sphere)
        {
            Matrix sphereWorld;
            if (plane) sphereWorld.translation(-3, 1, 0);
            if (normalDemo)
            {
                sphereWorld.scaling(2.4f, 1.15f, 1.6f);
                sphereWorld.a[0][1] = 1.35f;
                sphereWorld.translation(0, 1, 0);
            }
            meshShader.updateTransforms(sphereWorld, vp);
            meshShader.apply(&core);
            sphere->draw(&core);
        }

        Matrix world;
        world = Matrix::scaling(Vec3(0.01f, 0.01f, 0.01f));
        auto& meshes = model.meshes;
        for (int i = 0; i < meshes.size(); i++)
        {
            meshShader.updateTransforms(world, vp);
            meshShader.apply(&core);
            meshes[i]->draw(&core);
        }
    }

    void drawSky(Core* core, Matrix clipToWorld)
    {
        skyFrame.update(&clipToWorld, sizeof(clipToWorld));
        psos.bind(core, "Sky");
        auto* commands = core->getCommandList();
        commands->SetGraphicsRootConstantBufferView(0, skyFrame.getGPUAddress());
        commands->SetGraphicsRootDescriptorTable(Core::TextureRootParameter, skyTexture);
        commands->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        commands->DrawInstanced(3, 1, 0, 0);
        skyFrame.next();
    }

    void drawGrass(Core* core, const Matrix& viewProjection, float windTime)
    {
        if (!grass)
            return;

        GrassFrame frame{viewProjection, windTime, {}};
        grassFrame.update(&frame, sizeof(frame));
        psos.bind(core, "Grass");
        materials->bind(core);
        auto* commands = core->getCommandList();
        commands->SetGraphicsRootConstantBufferView(0, grassFrame.getGPUAddress());
        commands->SetGraphicsRootDescriptorTable(Core::TextureRootParameter, grassTexture);
        grass->draw(core);
        grassFrame.next();
    }

    void initGrassPatches(Core* core, const std::vector<Vec3>& patches)
    {
        if (!patches.empty())
            initGrass(core, grass.emplace(), patches);
    }

    void initTrees(Core* core, ShaderManager& shaders, const std::vector<Vec4>& instances,
        const std::filesystem::path& modelFile, const std::filesystem::path& albedoFile)
    {
        if (instances.empty())
            return;
        if (instances.size() > treeData.instances.size())
            throw std::runtime_error("Too many tree instances for the tree shader.");

        auto* vs = shaders.load(L"Trees.hlsl", "VS", "vs_5_0");
        auto* ps = shaders.load(L"Trees.hlsl", "PS", "ps_5_0");
        psos.createPSO(core, "Trees", vs, ps, VertexLayoutCache::getStaticLayout());
        trees.init(core, modelFile.string());
        treeTexture = materials->load(core, albedoFile);
        treeFrame.init(core, sizeof(TreeFrame), 8);
        std::copy(instances.begin(), instances.end(), treeData.instances.begin());
        treeCount = static_cast<UINT>(instances.size());
    }

    void drawTrees(Core* core, const Matrix& viewProjection)
    {
        if (treeCount == 0)
            return;

        treeData.viewProjection = viewProjection;
        treeFrame.update(&treeData, sizeof(treeData));
        psos.bind(core, "Trees");
        auto* commands = core->getCommandList();
        commands->SetGraphicsRootConstantBufferView(0, treeFrame.getGPUAddress());
        commands->SetGraphicsRootDescriptorTable(Core::TextureRootParameter, treeTexture);
        for (const Mesh* part : trees.meshes)
            part->draw(core, treeCount);
        treeFrame.next();
    }

    void drawBeacon(Core* core, const Matrix& world, const Matrix& viewProjection, bool active)
    {
        if (!cube)
            return;

        psos.bind(core, active ? "BeaconOn" : "BeaconOff");
        meshShader.updateTransforms(world, viewProjection);
        meshShader.apply(core);

        const Mesh& beacon = beaconSphere ? *beaconSphere : static_cast<const Mesh&>(*cube);
        beacon.draw(core);
    }

    void release()
    {
        psos.release();
        meshShader.release();
        grass.reset();
        skyFrame.release();
        grassFrame.release();
        treeFrame.release();
        treeCount = 0;
        trees.release();
        materials.reset();
        model.release();
        bezier.reset();
        sphere.reset();
        beaconSphere.reset();
        cube.reset();
        plane.reset();
    }

private:
    PSOManager psos;
    std::unique_ptr<TextureSet> materials;
    ConstantBuffer skyFrame{};
    D3D12_GPU_DESCRIPTOR_HANDLE skyTexture{};
    D3D12_GPU_DESCRIPTOR_HANDLE groundTexture{};
    D3D12_GPU_DESCRIPTOR_HANDLE obstacleTexture{};
    std::optional<Mesh> grass;
    ConstantBuffer grassFrame{};
    D3D12_GPU_DESCRIPTOR_HANDLE grassTexture{};
    StaticMesh trees;
    TreeFrame treeData{};
    ConstantBuffer treeFrame{};
    D3D12_GPU_DESCRIPTOR_HANDLE treeTexture{};
    UINT treeCount = 0;
    StaticModelShader meshShader;
    std::optional<Mesh> plane, sphere, bezier, beaconSphere;
    bool normalDemo = false;
    std::optional<Cube> cube;
    StaticMesh model;
};


GeometryDraw::GeometryDraw() : geometry(std::make_unique<Impl>()) {}

GeometryDraw::~GeometryDraw() = default;

void GeometryDraw::init(Core* core, ShaderManager& shaders, const char* mode, BeaconMesh beaconMesh)
{
    geometry->init(core, shaders, mode, beaconMesh);
}

void GeometryDraw::draw(Core* core, float time, float aspect)
{
    geometry->draw(core, time, aspect);
}

void GeometryDraw::draw(Core* core, const Matrix& viewProjection)
{
    geometry->draw(core, 0.0f, 1.0f, &viewProjection);
}

void GeometryDraw::drawGame(Core* core, const Matrix& viewProjection, const Vec3& groundHalfSize,
    const std::vector<Matrix>& obstacles, const Matrix& skyClipToWorld)
{
    const Matrix groundWorld = Matrix::translation(Vec3(0, -1, 0)) * Matrix::scaling(groundHalfSize);
    geometry->draw(core, 0.0f, 1.0f, &viewProjection, &groundWorld, &obstacles, &skyClipToWorld);
    geometry->drawTrees(core, viewProjection);
}

void GeometryDraw::initGrassPatches(Core* core, const std::vector<Vec3>& patches)
{
    geometry->initGrassPatches(core, patches);
}

void GeometryDraw::initTrees(Core* core, ShaderManager& shaders, const std::vector<Vec4>& instances,
    const std::filesystem::path& modelFile, const std::filesystem::path& albedoFile)
{
    geometry->initTrees(core, shaders, instances, modelFile, albedoFile);
}

void GeometryDraw::drawGrass(Core* core, const Matrix& viewProjection, float windTime)
{
    geometry->drawGrass(core, viewProjection, windTime);
}

void GeometryDraw::release()
{
    geometry->release();
}

void GeometryDraw::drawBeacon(Core* core, const Matrix& world, const Matrix& viewProjection, bool active)
{
    geometry->drawBeacon(core, world, viewProjection, active);
}
