#define NOMINMAX
#include "Animation.h"
#include "Geometry.h"
#include "RenderSupport.h"
#include "GEMLoader.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <map>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
constexpr size_t MaxBones = 256;

struct AnimatedVertex
{
    Vec3 position;
    Vec3 normal;
    Vec4 tangent;
    float u;
    float v;
    std::array<unsigned int, 4> boneIds;
    std::array<float, 4> boneWeights;
};

struct RigidVertex
{
    Vec3 position;
    Vec3 normal;
};

struct Bone
{
    std::string name;
    Matrix inverseBind;
    int parent;
};

struct BonePose
{
    Vec3 position;
    Quaternion rotation;
    Vec3 scale;
};

struct AnimationSequence
{
    float framesPerSecond;
    std::vector<std::vector<BonePose>> frames;
};

struct Animation
{
    std::vector<Bone> bones;
    Matrix globalInverse;
    std::map<std::string, AnimationSequence> sequences;
};

struct AnimationPalette
{
    Matrix world;
    Matrix viewProjection;
    std::array<Matrix, MaxBones> skin;
};

static_assert(sizeof(AnimationPalette) == (2 + MaxBones) * 64);

constexpr D3D12_INPUT_ELEMENT_DESC RigidLayout[] = {
    {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(RigidVertex, position), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(RigidVertex, normal), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
};

constexpr D3D12_INPUT_ELEMENT_DESC AnimatedLayout[] = {
    {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(AnimatedVertex, position), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(AnimatedVertex, normal), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TANGENT", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(AnimatedVertex, tangent), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(AnimatedVertex, u), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"BONEIDS", 0, DXGI_FORMAT_R32G32B32A32_UINT, 0, offsetof(AnimatedVertex, boneIds), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"BONEWEIGHTS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(AnimatedVertex, boneWeights), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
};

Vec3 vector(const GEMLoader::GEMVec3& v)
{
    return Vec3(v.x, v.y, v.z);
}

std::string clipKey(std::string name)
{
    for (char& c : name)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return name;
}

Animation loadAnimation(const GEMLoader::GEMAnimation& source)
{
    if (source.bones.empty() || source.bones.size() > MaxBones)
        throw std::runtime_error("The model needs between 1 and 256 bones.");

    Animation result;
    result.globalInverse = Matrix(source.globalInverse.m);
    for (size_t i = 0; i < source.bones.size(); ++i)
    {
        const auto& bone = source.bones[i];
        if (bone.parentIndex < -1 || bone.parentIndex >= static_cast<int>(i))
            throw std::runtime_error("The GEM skeleton must list parents before children.");
        result.bones.push_back({bone.name, Matrix(bone.offset.m), bone.parentIndex});
    }

    for (const auto& clip : source.animations)
    {
        if (!(clip.ticksPerSecond > 0) || !std::isfinite(clip.ticksPerSecond) || clip.frames.empty())
            throw std::runtime_error("Invalid GEM animation timing.");

        AnimationSequence sequence{clip.ticksPerSecond, {}};
        sequence.frames.reserve(clip.frames.size());
        for (const auto& frame : clip.frames)
        {
            const auto boneCount = result.bones.size();
            if (frame.positions.size() != boneCount || frame.rotations.size() != boneCount ||
                frame.scales.size() != boneCount)
                throw std::runtime_error("Animation frame does not match its skeleton.");

            auto& poses = sequence.frames.emplace_back();
            poses.reserve(boneCount);
            for (size_t i = 0; i < boneCount; ++i)
            {
                const auto& q = frame.rotations[i].q;
                poses.push_back({vector(frame.positions[i]), Quaternion(q[0], q[1], q[2], q[3]),
                    vector(frame.scales[i])});
            }
        }
        result.sequences.emplace(clipKey(clip.name), std::move(sequence));
    }
    return result;
}

class AnimationInstance
{
public:
    void play(const AnimationSequence& sequence, bool shouldLoop = true)
    {
        clip = &sequence;
        elapsed = 0.0f;
        loop = shouldLoop;
        finished = false;
    }

    bool hasFinished() const
    {
        return finished;
    }

    void update(const Animation& animation, float deltaTime, std::array<Matrix, MaxBones>& skin)
    {
        const float duration = static_cast<float>(clip->frames.size()) / clip->framesPerSecond;
        const float nextTime = elapsed + deltaTime;

        finished = !loop && nextTime >= duration;
        elapsed = loop ? std::fmod(nextTime, duration) : std::min(nextTime, duration);

        const float tick = elapsed * clip->framesPerSecond;
        const float lastFrame = static_cast<float>(clip->frames.size() - 1);
        const float sample = loop ? tick : std::min(tick, lastFrame);
        const float whole = std::floor(sample);
        const size_t frame = static_cast<size_t>(whole) % clip->frames.size();
        const size_t nextFrame = loop ? (frame + 1) % clip->frames.size() : std::min(frame + 1, clip->frames.size() - 1);

        const auto& current = clip->frames[frame];
        const auto& next = clip->frames[nextFrame];
        const float fraction = sample - whole;

        for (size_t i = 0; i < animation.bones.size(); ++i)
        {
            const auto& a = current[i];
            const auto& b = next[i];
            const auto& bone = animation.bones[i];
            const Matrix local = Matrix::translation(lerp(a.position, b.position, fraction)) *
                Quaternion::slerp(a.rotation, b.rotation, fraction).toMatrix() *
                Matrix::scaling(lerp(a.scale, b.scale, fraction));
            modelPose[i] = bone.parent < 0 ? local : modelPose[bone.parent] * local;
            skin[i] = animation.globalInverse * modelPose[i] * bone.inverseBind;
        }
    }

    Matrix attachmentTransform(const Animation& animation, size_t bone) const
    {
        return animation.globalInverse * modelPose[bone];
    }

private:
    const AnimationSequence* clip = nullptr;
    float elapsed = 0;
    std::array<Matrix, MaxBones> modelPose;

    bool loop = true;
    bool finished = false;
};

AnimatedVertex convertVertex(const GEMLoader::GEMAnimatedVertex& source, size_t boneCount)
{
    AnimatedVertex vertex{vector(source.position), vector(source.normal),
        Vec4(source.tangent.x, source.tangent.y, source.tangent.z, source.tangent.w), source.u, source.v};
    float weightTotal = 0;
    for (size_t i = 0; i < vertex.boneIds.size(); ++i)
    {
        const float weight = source.boneWeights[i];
        if (!std::isfinite(weight) || weight < 0 || (weight > 0 && source.bonesIDs[i] >= boneCount))
            throw std::runtime_error("Invalid GEM bone influence.");
        vertex.boneIds[i] = weight > 0 ? source.bonesIDs[i] : 0;
        vertex.boneWeights[i] = weight;
        weightTotal += weight;
    }
    if (!(weightTotal > 0) || !std::isfinite(weightTotal))
        throw std::runtime_error("Animated vertex has no usable bone weights.");
    for (float& weight : vertex.boneWeights)
        weight /= weightTotal;

    return vertex;
}

size_t findBone(const Animation& animation, std::string_view name)
{
    for (size_t i = 0; i < animation.bones.size(); ++i)
        if (animation.bones[i].name == name)
            return i;
    throw std::runtime_error("The object attachment bone was not found.");
}

void initCylinder(Core* core, Mesh& mesh)
{
    constexpr unsigned int segments = 48;
    constexpr float radius = 0.5f;
    constexpr float halfHeight = 1.0f;
    std::vector<RigidVertex> vertices;
    std::vector<unsigned int> indices;

    for (unsigned int i = 0; i < segments; ++i)
    {
        const float angle = 2.0f * std::numbers::pi_v<float> * i / segments;
        const Vec3 normal(std::cos(angle), 0, std::sin(angle));
        vertices.push_back({Vec3(radius * normal.x, -halfHeight, radius * normal.z), normal});
        vertices.push_back({Vec3(radius * normal.x, halfHeight, radius * normal.z), normal});
        const auto left = 2 * i;
        const auto right = 2 * ((i + 1) % segments);
        indices.insert(indices.end(), {left, left + 1, right, right, left + 1, right + 1});
    }

    for (unsigned int cap = 0; cap < 2; ++cap)
    {
        const float direction = cap == 0 ? -1.0f : 1.0f;
        const Vec3 normal(0, direction, 0);
        const auto center = static_cast<unsigned int>(vertices.size());
        vertices.push_back({Vec3(0, direction * halfHeight, 0), normal});
        for (unsigned int i = 0; i < segments; ++i)
        {
            vertices.push_back({vertices[2 * i + cap].position, normal});
            const auto first = center + 1 + i;
            const auto next = center + 1 + (i + 1) % segments;
            if (cap == 0)
                indices.insert(indices.end(), {center, first, next});
            else
                indices.insert(indices.end(), {center, next, first});
        }
    }

    mesh.init(core, vertices.data(), sizeof(RigidVertex), static_cast<int>(vertices.size()),
        indices.data(), static_cast<int>(indices.size()));
}
}

struct AnimationDraw::Impl
{
    void init(Core* core, ShaderManager& shaders, std::string_view arguments,
        const std::filesystem::path& modelFile, const std::filesystem::path& albedoFile)
    {
        cylinderOnly = arguments == "cylinder";
        auto* rigidVs = shaders.load(L"AnimatedVS.hlsl", "RigidVS", "vs_5_0");
        auto* rigidPs = shaders.load(L"AnimatedVS.hlsl", "CylinderPS", "ps_5_0");
        psos.createPSO(core, "Cylinder", rigidVs, rigidPs, {RigidLayout, 2});
        initCylinder(core, cylinder);
        constants.init(core, static_cast<unsigned int>(sizeof(AnimationPalette)), 8);

        if (cylinderOnly)
            return;

        const bool showTangentUv = arguments == "animation-uv";
        const auto clip = (arguments == "animation" || showTangentUv) ? std::string("run") :
            clipKey(std::string(arguments.substr(std::string_view("animation ").size())));
        const auto modelPath = modelFile.empty() ? ShaderManager::getShaderPath(L"Models/TRex.gem") : modelFile;
        if (!std::filesystem::is_regular_file(modelPath))
            throw std::runtime_error("The animated model is missing: " + modelPath.string());

        GEMLoader::GEMModelLoader loader;
        if (!loader.isAnimatedModel(modelPath.string()))
            throw std::runtime_error("Model is missing its animation data: " + modelPath.string());

        std::vector<GEMLoader::GEMMesh> parts;
        GEMLoader::GEMAnimation source;
        loader.load(modelPath.string(), parts, source);
        rig = loadAnimation(source);
        const auto selected = rig.sequences.find(clip);
        if (selected == rig.sequences.end())
            throw std::runtime_error("Unknown animation. Use attack, death, idle, idle2, roar, run or walk.");
        playback.play(selected->second);
        attachmentBone = findBone(rig, "Fingers_L");

        for (auto& part : parts)
        {
            std::vector<AnimatedVertex> vertices;
            vertices.reserve(part.verticesAnimated.size());
            for (const auto& v : part.verticesAnimated)
                vertices.push_back(convertVertex(v, rig.bones.size()));
            meshes.emplace_back().init(core, vertices.data(), sizeof(AnimatedVertex), static_cast<int>(vertices.size()),
                part.indices.data(), static_cast<int>(part.indices.size()));
        }
        if (meshes.empty())
            throw std::runtime_error("TRex.gem has no animated meshes.");

        auto* animatedVs = shaders.load(L"AnimatedVS.hlsl", "VS", "vs_5_0");
        const char* pixelEntry = showTangentUv ? "TangentUvPS" : "PS";
        if (!albedoFile.empty())
            pixelEntry = "TrexSkinPS";
        auto* animatedPs = shaders.load(L"AnimatedVS.hlsl", pixelEntry, "ps_5_0");
        psos.createPSO(core, "Animated", animatedVs, animatedPs, {AnimatedLayout, 6});
        if (!albedoFile.empty())
        {
            skinMaterial = std::make_unique<TextureSet>(core, animatedPs);
            skinTexture = skinMaterial->load(core, albedoFile);
        }
    }

    void bindConstants(Core* core, unsigned int size)
    {
        constants.update(&palette, size);
        core->getCommandList()->SetGraphicsRootConstantBufferView(0, constants.getGPUAddress());
        constants.next();
    }

    void drawSkinned(Core* core, const Matrix& world, const Matrix& viewProjection)
    {
        palette.world = world;
        palette.viewProjection = viewProjection;

        psos.bind(core, "Animated");
        bindConstants(core, static_cast<unsigned int>(sizeof(palette)));
        if (skinMaterial)
        {
            skinMaterial->bind(core);
            core->getCommandList()->SetGraphicsRootDescriptorTable(Core::TextureRootParameter, skinTexture);
        }
        for (const auto& mesh : meshes)
            mesh.draw(core);
    }

    void draw(Core* core, float deltaTime, float aspect)
    {
        core->beginRenderPass();

        if (cylinderOnly)
        {
            turn = std::fmod(turn + deltaTime, 2.0f * std::numbers::pi_v<float>);
            Matrix tilt;
            tilt.rotationZ(0.5f);
            const Matrix view = Matrix::lookAt(
                Vec3(4.0f * std::cos(turn), 2.4f, 4.0f * std::sin(turn)), Vec3(0, 0, 0), Vec3(0, 1, 0));
            palette.viewProjection = Matrix::perspective(0.785398163f, aspect, 0.1f, 100.0f) * view;
            palette.world = tilt;
        }
        else
        {
            const Matrix world = Matrix::scaling(Vec3(0.01f, 0.01f, 0.01f));
            const Matrix view = Matrix::lookAt(Vec3(-13.8f, 8.3f, -12.0f), Vec3(0, 2.7f, 0), Vec3(0, 1, 0));
            palette.viewProjection = Matrix::perspective(0.785398163f, aspect, 0.1f, 100.0f) * view;
            palette.world = world;
            playback.update(rig, deltaTime, palette.skin);

            drawSkinned(core, world, palette.viewProjection);

            const Matrix grip = Matrix::translation(Vec3(0, 0.24f, 0)) *
                Matrix::scaling(Vec3(0.32f, 0.66f, 0.32f));
            palette.world = world * playback.attachmentTransform(rig, attachmentBone) * grip;
        }

        psos.bind(core, "Cylinder");
        palette.skin[0] = palette.world.invert().transpose();
        bindConstants(core, static_cast<unsigned int>(offsetof(AnimationPalette, skin) + sizeof(Matrix)));
        cylinder.draw(core);
    }

    ~Impl()
    {
        constants.release();
        psos.release();
    }

    bool cylinderOnly = false;
    float turn = 0;
    size_t attachmentBone = 0;
    Animation rig;
    AnimationInstance playback;
    AnimationPalette palette;
    std::vector<Mesh> meshes;
    Mesh cylinder;
    std::unique_ptr<TextureSet> skinMaterial;
    D3D12_GPU_DESCRIPTOR_HANDLE skinTexture{};
    PSOManager psos;
    ConstantBuffer constants{};
};

AnimationDraw::AnimationDraw() = default;
AnimationDraw::~AnimationDraw() = default;

bool AnimationDraw::accepts(std::string_view arguments)
{
    return arguments == "animation" || arguments.starts_with("animation ") || arguments == "animation-uv" || arguments == "cylinder";
}

void AnimationDraw::init(Core* core, ShaderManager& shaders, std::string_view arguments,
    const std::filesystem::path& modelFile, const std::filesystem::path& albedoFile)
{
    auto pending = std::make_unique<Impl>();
    pending->init(core, shaders, arguments, modelFile, albedoFile);
    animation = std::move(pending);
}

void AnimationDraw::draw(Core* core, float deltaTime, float aspect)
{
    animation->draw(core, deltaTime, aspect);
}

void AnimationDraw::release()
{
    animation.reset();
}

void AnimationDraw::playClip(std::string_view name, bool loop)
{
    animation->playback.play(
        animation->rig.sequences.at(clipKey(std::string(name))), loop);
}

bool AnimationDraw::clipFinished() const
{
    return animation->playback.hasFinished();
}

void AnimationDraw::updatePose(float deltaTime)
{
    animation->playback.update(
        animation->rig, deltaTime, animation->palette.skin);
}

void AnimationDraw::drawModel(
    Core* core, const Matrix& world, const Matrix& viewProjection)
{
    animation->drawSkinned(core, world, viewProjection);
}
