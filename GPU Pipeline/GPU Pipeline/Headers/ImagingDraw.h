#pragma once

#include <memory>

class Core;
class ShaderManager;

class ImagingDraw
{
public:
    enum class Mode { None, Texture, TexturedGem, Cpu, CpuProjection, CpuProjectionFar, CpuGem };

    ImagingDraw();
    ~ImagingDraw();

    static Mode modeFor(const char* argument);
    void init(Core* core, ShaderManager& shaders, Mode mode);
    void draw(Core* core, float aspect);
    void release();

private:
    struct Impl;
    std::unique_ptr<Impl> imaging;
};
