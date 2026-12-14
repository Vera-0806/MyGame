#pragma once

#include <filesystem>
#include <memory>
#include <string_view>

class Core;
class ShaderManager;
class Matrix;

class AnimationDraw
{
public:
    AnimationDraw();
    ~AnimationDraw();

    static bool accepts(std::string_view arguments);
    void init(Core* core, ShaderManager& shaders, std::string_view arguments,
        const std::filesystem::path& modelFile = {}, const std::filesystem::path& albedoFile = {});
    void draw(Core* core, float deltaTime, float aspect);
    void playClip(std::string_view name, bool loop);
    bool clipFinished() const;
    void updatePose(float deltaTime);
    void drawModel(Core* core, const Matrix& world, const Matrix& viewProjection);
    void release();

private:
    struct Impl;
    std::unique_ptr<Impl> animation;
};
