#define NOMINMAX
#include "ImagingDraw.h"
#include "Geometry.h"
#include "RenderSupport.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <d3d12shader.h>
#include <filesystem>
#include <limits>
#include <map>
#include <numbers>
#include <stdexcept>
#include <utility>
#include <vector>
#include <wincodec.h>
#include <wrl/client.h>
#include "GEMLoader.h"

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace
{
using Microsoft::WRL::ComPtr;
using std::filesystem::path;

constexpr DXGI_FORMAT TextureFormat = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
constexpr UINT MaxTextureTables = 64;

void check(HRESULT result, const char* message)
{
    if (FAILED(result))
        throw std::runtime_error(message);
}

class ComApartment
{
public:
    ComApartment()
    {
        const HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (result != RPC_E_CHANGED_MODE)
        {
            check(result, "Unable to initialize COM for texture loading.");
            initialized = true;
        }
    }

    ~ComApartment()
    {
        if (initialized)
            CoUninitialize();
    }

private:
    bool initialized = false;
};

ComPtr<IWICImagingFactory> createImagingFactory()
{
    ComPtr<IWICImagingFactory> factory;
    check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)),
        "Unable to create the Windows image decoder.");
    return factory;
}

using Rgba = std::array<unsigned char, 4>;

float toLinear(unsigned char value)
{
    const float s = value / 255.0f;
    return s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
}

unsigned char toSrgb(float value)
{
    const float s = value <= 0.0031308f ? value * 12.92f : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
    return static_cast<unsigned char>(std::lround(std::clamp(s, 0.0f, 1.0f) * 255.0f));
}

struct CpuTexture
{
    UINT width;
    UINT height;
    std::vector<Rgba> pixels;

    static CpuTexture load(IWICImagingFactory* factory, const path& filename)
    {
        ComPtr<IWICBitmapDecoder> decoder;
        if (FAILED(factory->CreateDecoderFromFilename(filename.c_str(), nullptr, GENERIC_READ,
            WICDecodeMetadataCacheOnDemand, &decoder)))
            throw std::runtime_error("Unable to open texture: " + filename.filename().string());

        ComPtr<IWICBitmapFrameDecode> frame;
        check(decoder->GetFrame(0, &frame), "Unable to read the texture frame.");

        UINT width = 0, height = 0;
        check(frame->GetSize(&width, &height), "Unable to read the texture dimensions.");
        if (!width || !height || width > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
            height > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION)
            throw std::runtime_error("Unsupported texture dimensions.");

        ComPtr<IWICFormatConverter> converter;
        check(factory->CreateFormatConverter(&converter), "Unable to create the texture format converter.");
        
        check(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
            WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom),
            "Unable to convert the texture to RGBA.");

        CpuTexture texture{width, height, std::vector<Rgba>(static_cast<size_t>(width) * height)};
        check(converter->CopyPixels(nullptr, width * sizeof(Rgba),
            static_cast<UINT>(texture.pixels.size() * sizeof(Rgba)),
            reinterpret_cast<BYTE*>(texture.pixels.data())), "Unable to decode the texture pixels.");
        return texture;
    }

    Rgba sampleBilinear(float u, float v) const
    {
        const float x = std::clamp(u, 0.0f, 1.0f) * width - 0.5f;
        const float y = std::clamp(v, 0.0f, 1.0f) * height - 0.5f;
        const int x0 = static_cast<int>(std::floor(x));
        const int y0 = static_cast<int>(std::floor(y));
        const float tx = x - x0, ty = y - y0;

        const auto texel = [this](int column, int row) -> const Rgba&
        {
            column = std::clamp(column, 0, static_cast<int>(width) - 1);
            row = std::clamp(row, 0, static_cast<int>(height) - 1);
            return pixels[static_cast<size_t>(row) * width + column];
        };

        const Rgba& a = texel(x0, y0);
        const Rgba& b = texel(x0 + 1, y0);
        const Rgba& c = texel(x0, y0 + 1);
        const Rgba& d = texel(x0 + 1, y0 + 1);
        Rgba colour{};
        for (size_t channel = 0; channel < 3; ++channel)
        {
            const float top = std::lerp(toLinear(a[channel]), toLinear(b[channel]), tx);
            const float bottom = std::lerp(toLinear(c[channel]), toLinear(d[channel]), tx);
            colour[channel] = toSrgb(std::lerp(top, bottom, ty));
        }
        colour[3] = static_cast<unsigned char>(std::lround(
            std::lerp(std::lerp(float(a[3]), float(b[3]), tx), std::lerp(float(c[3]), float(d[3]), tx), ty)));
        return colour;
    }
};

struct ImagingVertex
{
    Vec3 position;
    float u;
    float v;
};

const std::array<ImagingVertex, 3> DemoVertices = {{
    {Vec3(0, 0.78f, 0), 0.5f, 0},
    {Vec3(-0.78f, -0.73f, 0), 0, 1},
    {Vec3(0.78f, -0.73f, 0), 1, 1}
}};

float edge(const Vec3& a, const Vec3& b, const Vec3& p)
{
    return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
}

CpuTexture rasterizeTriangle(const CpuTexture& source)
{
    constexpr UINT size = 512;
    CpuTexture frame{size, size, std::vector<Rgba>(size * size, Rgba{0, 0, 255, 255})};
    const auto& [a, b, c] = DemoVertices;
    const float area = edge(a.position, b.position, c.position);
    for (UINT y = 0; y < size; ++y)
    {
        for (UINT x = 0; x < size; ++x)
        {
            const Vec3 p(2.0f * (x + 0.5f) / size - 1.0f, 1.0f - 2.0f * (y + 0.5f) / size, 0);
            const float wa = edge(b.position, c.position, p) / area;
            const float wb = edge(c.position, a.position, p) / area;
            const float wc = edge(a.position, b.position, p) / area;
            if (wa >= 0 && wb >= 0 && wc >= 0)
                frame.pixels[y * size + x] = source.sampleBilinear(
                    wa * a.u + wb * b.u + wc * c.u, wa * a.v + wb * b.v + wc * c.v);
        }
    }
    return frame;
}

struct ClipVertex
{
    Vec4 position;
    Vec3 normal;
    Vec3 colour;
    float u = 0;
    float v = 0;
};

struct ScreenVertex
{
    Vec3 position;
    float inverseW;
};

class CpuRasterizer
{
public:
    static constexpr UINT Size = 768;

    CpuRasterizer()
        : colour{Size, Size, std::vector<Rgba>(Size * Size, Rgba{0, 0, 255, 255})},
          depth(Size * Size, std::numeric_limits<float>::infinity())
    {
    }

    template<typename Shade>
    void draw(const std::array<ClipVertex, 3>& triangle, const Shade& shade)
    {
        const std::array<Vec4, 6> planes = {{
            Vec4(1, 0, 0, 1), Vec4(-1, 0, 0, 1),
            Vec4(0, 1, 0, 1), Vec4(0, -1, 0, 1),
            Vec4(0, 0, 1, 0), Vec4(0, 0, -1, 1)
        }};
        
        std::array<ClipVertex, 9> polygon;
        std::copy(triangle.begin(), triangle.end(), polygon.begin());
        size_t count = triangle.size();
        for (const Vec4& plane : planes)
        {
            std::array<ClipVertex, 9> clipped;
            size_t clippedCount = 0;
            const ClipVertex* previous = &polygon[count - 1];
            float previousDistance = plane.Dot(previous->position);
            for (size_t i = 0; i < count; ++i)
            {
                const ClipVertex& current = polygon[i];
                const float distance = plane.Dot(current.position);
                if ((previousDistance < 0 && distance > 0) ||
                    (previousDistance > 0 && distance < 0))
                {
                    const float t = previousDistance / (previousDistance - distance);
                    clipped[clippedCount++] = {
                        lerp(previous->position, current.position, t),
                        lerp(previous->normal, current.normal, t),
                        lerp(previous->colour, current.colour, t),
                        std::lerp(previous->u, current.u, t),
                        std::lerp(previous->v, current.v, t)
                    };
                }
                if (distance >= 0)
                    clipped[clippedCount++] = current;
                previous = &current;
                previousDistance = distance;
            }
            if (clippedCount < 3)
                return;
            std::copy_n(clipped.begin(), clippedCount, polygon.begin());
            count = clippedCount;
        }

        for (size_t i = 1; i + 1 < count; ++i)
            rasterize(polygon[0], polygon[i], polygon[i + 1], shade);
    }

    CpuTexture takeImage() { return std::move(colour); }

private:
    static ScreenVertex toScreen(const ClipVertex& vertex)
    {
        const float inverseW = 1.0f / vertex.position.w;
        constexpr float halfSize = Size * 0.5f;
        return {Vec3((vertex.position.x * inverseW + 1.0f) * halfSize,
                     (1.0f - vertex.position.y * inverseW) * halfSize,
                     vertex.position.z * inverseW), inverseW};
    }

    static bool isTopLeft(const Vec3& a, const Vec3& b)
    {
        return b.y < a.y || (b.y == a.y && b.x > a.x);
    }

    template<typename Shade>
    void rasterize(const ClipVertex& a, const ClipVertex& b, const ClipVertex& c, const Shade& shade)
    {
        if (a.position.w <= 0 || b.position.w <= 0 || c.position.w <= 0)
            return;

        const ScreenVertex v0 = toScreen(a);
        ScreenVertex v1 = toScreen(b);
        ScreenVertex v2 = toScreen(c);
        const ClipVertex* attr1 = &b;
        const ClipVertex* attr2 = &c;
        float area = edge(v0.position, v1.position, v2.position);
        if (area == 0)
            return;
        if (area < 0)
        {
            std::swap(v1, v2);
            std::swap(attr1, attr2);
            area = -area;
        }

        const Vec3& s0 = v0.position;
        const Vec3& s1 = v1.position;
        const Vec3& s2 = v2.position;
        const int left = std::max(0, static_cast<int>(std::ceil(std::min({s0.x, s1.x, s2.x}) - 0.5f)));
        const int top = std::max(0, static_cast<int>(std::ceil(std::min({s0.y, s1.y, s2.y}) - 0.5f)));
        const int right = std::min(int(Size) - 1, static_cast<int>(std::floor(std::max({s0.x, s1.x, s2.x}) - 0.5f)));
        const int bottom = std::min(int(Size) - 1, static_cast<int>(std::floor(std::max({s0.y, s1.y, s2.y}) - 0.5f)));
        const bool e0Inclusive = isTopLeft(s1, s2);
        const bool e1Inclusive = isTopLeft(s2, s0);
        const bool e2Inclusive = isTopLeft(s0, s1);
        const float inverseArea = 1.0f / area;

        for (int y = top; y <= bottom; ++y)
        {
            for (int x = left; x <= right; ++x)
            {
                const Vec3 sample(x + 0.5f, y + 0.5f, 0);
                const float e0 = edge(s1, s2, sample);
                const float e1 = edge(s2, s0, sample);
                const float e2 = edge(s0, s1, sample);
                if (e0 < 0 || (e0 == 0 && !e0Inclusive) ||
                    e1 < 0 || (e1 == 0 && !e1Inclusive) ||
                    e2 < 0 || (e2 == 0 && !e2Inclusive))
                    continue;

                const float l0 = e0 * inverseArea, l1 = e1 * inverseArea, l2 = e2 * inverseArea;
                
                const float z = l0 * s0.z + l1 * s1.z + l2 * s2.z;
                const size_t index = static_cast<size_t>(y) * Size + x;
                if (z >= depth[index])
                    continue;

                const float w0 = l0 * v0.inverseW, w1 = l1 * v1.inverseW, w2 = l2 * v2.inverseW;
                const float w = 1.0f / (w0 + w1 + w2);
                colour.pixels[index] = shade(
                    (a.normal * w0 + attr1->normal * w1 + attr2->normal * w2) * w,
                    (a.colour * w0 + attr1->colour * w1 + attr2->colour * w2) * w,
                    (a.u * w0 + attr1->u * w1 + attr2->u * w2) * w,
                    (a.v * w0 + attr1->v * w1 + attr2->v * w2) * w);
                depth[index] = z;
            }
        }
    }

    CpuTexture colour;
    std::vector<float> depth;
};

CpuTexture renderProjectedTriangle(float distance)
{
    const auto projection = Matrix::perspective(std::numbers::pi_v<float> / 4.0f, 1.0f, 0.1f, 100.0f);
    const std::array<ClipVertex, 3> triangle = {{
        {projection.mul(Vec4(0, 0.3f, distance)), Vec3(), Vec3(1, 0, 0)},
        {projection.mul(Vec4(0.3f, -0.3f, distance)), Vec3(), Vec3(0, 1, 0)},
        {projection.mul(Vec4(-0.3f, -0.3f, distance)), Vec3(), Vec3(0, 0, 1)}
    }};

    CpuRasterizer rasterizer;
    rasterizer.draw(triangle, [](const Vec3&, const Vec3& colour, float, float) -> Rgba
    {
        return {toSrgb(colour.x), toSrgb(colour.y), toSrgb(colour.z), 255};
    });
    return rasterizer.takeImage();
}

CpuTexture renderGem(IWICImagingFactory* factory)
{
    const path model = ShaderManager::getShaderPath(L"Models/acacia_003.gem");
    if (!std::filesystem::is_regular_file(model))
        throw std::runtime_error("The CPU rasterizer GEM model is missing.");

    std::vector<GEMLoader::GEMMesh> parts;
    GEMLoader::GEMModelLoader loader;
    loader.load(model.string(), parts);
    if (parts.empty())
        throw std::runtime_error("The CPU rasterizer GEM model has no meshes.");

    const Matrix world = Matrix::scaling(Vec3(0.008f, 0.008f, 0.008f));
    Matrix normalMatrix = world.invert().transpose();
    const Matrix view = Matrix::lookAt(Vec3(8.5f, 3.1f, -8.5f), Vec3(0, 2.55f, 0), Vec3(0, 1, 0));
    const Matrix wvp = Matrix::perspective(std::numbers::pi_v<float> / 4.0f, 1.0f, 0.1f, 100.0f) * view * world;
    const Vec3 light = Vec3(0.5f, 1, -0.4f).normalize();
    std::map<path, CpuTexture> albedos;
    CpuRasterizer rasterizer;
    for (auto& part : parts)
    {
        if (part.verticesStatic.empty() || part.indices.empty() || part.indices.size() % 3 != 0)
            throw std::runtime_error("Invalid static GEM triangle mesh.");

        const auto filename = part.material.find("albedo").getValue();
        const CpuTexture* albedo = nullptr;
        if (!filename.empty())
        {
            const auto texture = model.parent_path() / L"Textures" / path(filename).filename();
            auto found = albedos.find(texture);
            if (found == albedos.end())
                found = albedos.emplace(texture, CpuTexture::load(factory, texture)).first;
            albedo = &found->second;
        }

        std::vector<ClipVertex> vertices;
        vertices.reserve(part.verticesStatic.size());
        for (const auto& vertex : part.verticesStatic)
        {
            const auto& p = vertex.position;
            const auto& n = vertex.normal;
            vertices.push_back({wvp.mul(Vec4(p.x, p.y, p.z)), normalMatrix.mulVec(Vec3(n.x, n.y, n.z)),
                Vec3(), vertex.u, vertex.v});
        }

        const auto shade = [albedo, &light](const Vec3& normal, const Vec3&, float u, float v) -> Rgba
        {
            const float lengthSquared = normal.lengthSquare();
            const float cosine = lengthSquared > 0
                ? std::max(0.0f, normal.Dot(light) / std::sqrt(lengthSquared)) : 0.0f;
            const float lighting = 0.28f + 0.72f * cosine;
            const Rgba base = albedo ? albedo->sampleBilinear(u, v) : Rgba{95, 170, 115, 255};
            return {toSrgb(toLinear(base[0]) * lighting), toSrgb(toLinear(base[1]) * lighting),
                toSrgb(toLinear(base[2]) * lighting), 255};
        };

        for (size_t i = 0; i < part.indices.size(); i += 3)
            rasterizer.draw({vertices.at(part.indices[i]), vertices.at(part.indices[i + 1]),
                vertices.at(part.indices[i + 2])}, shade);
    }
    return rasterizer.takeImage();
}

CpuTexture renderCpu(ImagingDraw::Mode mode, IWICImagingFactory* factory)
{
    switch (mode)
    {
    case ImagingDraw::Mode::CpuProjection:
        return renderProjectedTriangle(1.0f);
    case ImagingDraw::Mode::CpuProjectionFar:
        return renderProjectedTriangle(2.0f);
    case ImagingDraw::Mode::CpuGem:
        return renderGem(factory);
    default:
        return rasterizeTriangle(CpuTexture::load(factory, ShaderManager::getShaderPath(L"ImagingTest.png")));
    }
}

struct Texture
{
    ComPtr<ID3D12Resource> resource;
    ComPtr<ID3D12Resource> normal;
    D3D12_GPU_DESCRIPTOR_HANDLE table{};
};

class TextureManager
{
public:
    explicit TextureManager(Core* core, UINT reflectedSlot) : slot(reflectedSlot)
    {
        D3D12_DESCRIPTOR_HEAP_DESC desc{};
        desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        desc.NumDescriptors = MaxTextureTables * Core::TextureTableSize;
        desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        check(core->device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&heap)),
            "Unable to create the texture descriptor heap.");
        descriptorSize = core->device->GetDescriptorHandleIncrementSize(desc.Type);
    }

    D3D12_GPU_DESCRIPTOR_HANDLE load(Core* core, IWICImagingFactory* factory, const path& filename,
        const path& normalMap = {})
    {
        const auto key = std::make_pair(filename, normalMap);
        if (const auto existing = textures.find(key); existing != textures.end())
            return existing->second.table;
        const CpuTexture color = CpuTexture::load(factory, filename);
        if (normalMap.empty())
            return uploadTable(core, key, color, nullptr);
        const CpuTexture normal = CpuTexture::load(factory, normalMap);
        return uploadTable(core, key, color, &normal);
    }

    D3D12_GPU_DESCRIPTOR_HANDLE add(Core* core, const path& filename, const CpuTexture& image)
    {
        const auto key = std::make_pair(filename, path{});
        if (const auto existing = textures.find(key); existing != textures.end())
            return existing->second.table;
        return uploadTable(core, key, image, nullptr);
    }

    void bind(Core* core) const
    {
        ID3D12DescriptorHeap* heaps[] = {heap.Get()};
        core->getCommandList()->SetDescriptorHeaps(1, heaps);
    }

private:
    D3D12_GPU_DESCRIPTOR_HANDLE uploadTable(Core* core, const std::pair<path, path>& key,
        const CpuTexture& image, const CpuTexture* normal)
    {
        const auto tableIndex = textures.size();
        if (tableIndex >= MaxTextureTables)
            throw std::runtime_error("Texture descriptor heap is full.");
        if (normal && slot + 1 >= Core::TextureTableSize)
            throw std::runtime_error("No SRV slot for the material normal map.");

        Texture texture;
        texture.resource = upload(core, image, TextureFormat);
        if (normal)
            texture.normal = upload(core, *normal, DXGI_FORMAT_R8G8B8A8_UNORM);

        const size_t offset = tableIndex * Core::TextureTableSize * descriptorSize;
        texture.table = heap->GetGPUDescriptorHandleForHeapStart();
        texture.table.ptr += offset;
        auto cpu = heap->GetCPUDescriptorHandleForHeapStart();
        cpu.ptr += offset;
        D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srv.Texture2D.MipLevels = 1;
        for (UINT i = 0; i < Core::TextureTableSize; ++i, cpu.ptr += descriptorSize)
        {
            const bool normalSlot = texture.normal && i == slot + 1;
            srv.Format = normalSlot ? DXGI_FORMAT_R8G8B8A8_UNORM : TextureFormat;
            auto* resource = normalSlot ? texture.normal.Get() : (i == slot ? texture.resource.Get() : nullptr);
            core->device->CreateShaderResourceView(resource, &srv, cpu);
        }
        return textures.emplace(key, std::move(texture)).first->second.table;
    }

    static ComPtr<ID3D12Resource> upload(Core* core, const CpuTexture& image, DXGI_FORMAT format)
    {
        D3D12_HEAP_PROPERTIES memory{};
        memory.Type = D3D12_HEAP_TYPE_DEFAULT;
        memory.CreationNodeMask = 1;
        memory.VisibleNodeMask = 1;

        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        desc.Width = image.width;
        desc.Height = image.height;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.Format = format;
        desc.SampleDesc.Count = 1;

        ComPtr<ID3D12Resource> resource;
        check(core->device->CreateCommittedResource(&memory, D3D12_HEAP_FLAG_NONE, &desc,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&resource)),
            "Unable to allocate the GPU texture.");

        D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
        UINT64 size = 0;
        core->device->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, nullptr, nullptr, &size);
        if (size > std::numeric_limits<unsigned int>::max())
            throw std::runtime_error("Texture upload is too large.");

        std::vector<unsigned char> upload(static_cast<size_t>(size));
        for (UINT row = 0; row < image.height; ++row)
        {
            std::memcpy(upload.data() + footprint.Offset + static_cast<size_t>(row) * footprint.Footprint.RowPitch,
                image.pixels.data() + static_cast<size_t>(row) * image.width, image.width * sizeof(Rgba));
        }
        core->uploadResource(resource.Get(), upload.data(), static_cast<unsigned int>(size),
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &footprint);
        return resource;
    }

    ComPtr<ID3D12DescriptorHeap> heap;
    std::map<std::pair<path, path>, Texture> textures;
    UINT descriptorSize = 0;
    UINT slot;
};

UINT textureSlot(ID3DBlob* shader)
{
    ComPtr<ID3D12ShaderReflection> reflection;
    check(D3DReflect(shader->GetBufferPointer(), shader->GetBufferSize(), IID_PPV_ARGS(&reflection)),
        "Unable to reflect the texture shader.");
    D3D12_SHADER_INPUT_BIND_DESC binding{};
    check(reflection->GetResourceBindingDescByName("tex", &binding), "Texture binding tex was not found.");
    if (binding.Type != D3D_SIT_TEXTURE || binding.Space != 0 ||
        binding.BindCount != 1 || binding.BindPoint >= Core::TextureTableSize)
        throw std::runtime_error("Texture binding is outside the SRV table.");
    return binding.BindPoint;
}

struct TexturedMesh
{
    Mesh mesh;
    D3D12_GPU_DESCRIPTOR_HANDLE texture{};
};

void initMesh(Mesh& mesh, Core* core, std::vector<ImagingVertex>& vertices, std::vector<unsigned int>& indices)
{
    mesh.init(core, vertices.data(), sizeof(ImagingVertex), static_cast<int>(vertices.size()),
        indices.data(), static_cast<int>(indices.size()));
}
}

struct TextureSet::Impl
{
    Impl(Core* core, ID3DBlob* shader) : manager(core, textureSlot(shader)) {}

    TextureManager manager;
};

TextureSet::TextureSet(Core* core, ID3DBlob* pixelShader)
    : textures(std::make_unique<Impl>(core, pixelShader))
{
}

TextureSet::~TextureSet() = default;

D3D12_GPU_DESCRIPTOR_HANDLE TextureSet::load(Core* core, const std::filesystem::path& filename,
    const std::filesystem::path& normalMap)
{
    ComApartment apartment;
    const auto factory = createImagingFactory();
    return textures->manager.load(core, factory.Get(), filename, normalMap);
}

void TextureSet::bind(Core* core) const
{
    textures->manager.bind(core);
}

struct ImagingDraw::Impl
{
    void init(Core* core, ShaderManager& shaders, Mode mode)
    {
        model = mode == Mode::TexturedGem;
        ID3DBlob* vs = shaders.load(L"Imaging.hlsl", model ? "ModelVS" : "ScreenVS", "vs_5_0");
        ID3DBlob* ps = shaders.load(L"Imaging.hlsl", "PS", "ps_5_0");
        const D3D12_INPUT_ELEMENT_DESC inputLayout[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(ImagingVertex, position),
             D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(ImagingVertex, u),
             D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
        };
        psos.createPSO(core, "Imaging", vs, ps, {inputLayout, 2});
        textures = std::make_unique<TextureManager>(core, textureSlot(ps));

        ComApartment apartment;
        const auto factory = createImagingFactory();

        if (model)
        {
            loadModel(core, factory.Get());
            transform.init(core, sizeof(Matrix));
            return;
        }

        auto& surface = meshes.emplace_back();
        if (mode != Mode::Texture)
        {
            surface.texture = textures->add(core, L"CPU rasterized frame", renderCpu(mode, factory.Get()));

            std::vector<ImagingVertex> vertices = {
                {Vec3(-1, 1, 0), 0, 0}, {Vec3(-1, -1, 0), 0, 1},
                {Vec3(1, 1, 0), 1, 0}, {Vec3(1, -1, 0), 1, 1}
            };
            std::vector<unsigned int> indices{0, 1, 2, 2, 1, 3};
            initMesh(surface.mesh, core, vertices, indices);
        }
        else
        {
            surface.texture = textures->load(core, factory.Get(), ShaderManager::getShaderPath(L"ImagingTest.png"));
            std::vector<ImagingVertex> vertices(DemoVertices.begin(), DemoVertices.end());
            std::vector<unsigned int> indices{0, 1, 2};
            initMesh(surface.mesh, core, vertices, indices);
        }
    }

    void loadModel(Core* core, IWICImagingFactory* factory)
    {
        const path filename = ShaderManager::getShaderPath(L"Models/acacia_003.gem");
        if (!std::filesystem::is_regular_file(filename))
            throw std::runtime_error("The textured GEM model is missing.");

        GEMLoader::GEMModelLoader loader;
        std::vector<GEMLoader::GEMMesh> source;
        loader.load(filename.string(), source);
        for (auto& part : source)
        {
            const auto albedo = part.material.find("albedo").getValue();
            if (albedo.empty() || part.verticesStatic.empty())
                throw std::runtime_error("The GEM mesh needs static vertices and an albedo texture.");

            auto& surface = meshes.emplace_back();
            const path texturePath = filename.parent_path() / L"Textures" / path(albedo).filename();
            surface.texture = textures->load(core, factory, texturePath);
            std::vector<ImagingVertex> vertices;
            vertices.reserve(part.verticesStatic.size());
            for (const auto& v : part.verticesStatic)
                vertices.push_back({Vec3(v.position.x, v.position.y, v.position.z), v.u, v.v});
            initMesh(surface.mesh, core, vertices, part.indices);
        }

        if (meshes.empty())
            throw std::runtime_error("The textured GEM model contains no meshes.");
    }

    void draw(Core* core, float aspect)
    {
        core->beginRenderPass();
        textures->bind(core);
        psos.bind(core, "Imaging");
        auto* commandList = core->getCommandList();

        if (model)
        {
            const Matrix world = Matrix::scaling(Vec3(0.008f, 0.008f, 0.008f));
            const Matrix view = Matrix::lookAt(Vec3(8.5f, 3.1f, -8.5f), Vec3(0, 2.55f, 0), Vec3(0, 1, 0));
            Matrix wvp = Matrix::perspective(0.785398163f, aspect, 0.1f, 100.0f) * view * world;
            transform.update(&wvp, sizeof(wvp));
            commandList->SetGraphicsRootConstantBufferView(0, transform.getGPUAddress());
            transform.next();
        }

        for (const auto& surface : meshes)
        {
            commandList->SetGraphicsRootDescriptorTable(Core::TextureRootParameter, surface.texture);
            surface.mesh.draw(core);
        }
    }

    ~Impl()
    {
        transform.release();
        psos.release();
    }

    bool model = false;
    PSOManager psos;
    ConstantBuffer transform{};
    std::unique_ptr<TextureManager> textures;
    std::vector<TexturedMesh> meshes;
};

ImagingDraw::ImagingDraw() = default;
ImagingDraw::~ImagingDraw() = default;

ImagingDraw::Mode ImagingDraw::modeFor(const char* argument)
{
    if (std::strcmp(argument, "texture") == 0)
        return Mode::Texture;
    if (std::strcmp(argument, "textured-gem") == 0)
        return Mode::TexturedGem;
    if (std::strcmp(argument, "cpu") == 0)
        return Mode::Cpu;
    if (std::strcmp(argument, "cpu-projection") == 0)
        return Mode::CpuProjection;
    if (std::strcmp(argument, "cpu-projection-far") == 0)
        return Mode::CpuProjectionFar;
    if (std::strcmp(argument, "cpu-gem") == 0)
        return Mode::CpuGem;
    return Mode::None;
}

void ImagingDraw::init(Core* core, ShaderManager& shaders, Mode mode)
{
    auto pending = std::make_unique<Impl>();
    pending->init(core, shaders, mode);
    imaging = std::move(pending);
}

void ImagingDraw::draw(Core* core, float aspect)
{
    imaging->draw(core, aspect);
}

void ImagingDraw::release()
{
    imaging.reset();
}
