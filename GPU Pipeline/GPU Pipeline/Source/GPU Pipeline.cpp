#define NOMINMAX
#include "Window.h"
#include "Animation.h"
#include "Geometry.h"
#include "ImagingDraw.h"
#include "TriangleDraw.h"
#include "MyGame.h"

#include <chrono>
#include <cstring>

namespace
{
class Timer
{
public:
	float dt()
	{
		const auto now = std::chrono::steady_clock::now();
		const std::chrono::duration<float> elapsed = now - previous;
		previous = now;
		return elapsed.count();
	}

private:
	std::chrono::steady_clock::time_point previous = std::chrono::steady_clock::now();
};
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PSTR lpCmdLine, int nCmdShow)
{
	const bool animated = AnimationDraw::accepts(lpCmdLine);
	const bool basic = std::strcmp(lpCmdLine, "basic") == 0;
	const bool pulse = std::strcmp(lpCmdLine, "pulse") == 0;
	const bool geometry =
		std::strcmp(lpCmdLine, "geometry") == 0
		|| std::strcmp(lpCmdLine, "plane") == 0
		|| std::strcmp(lpCmdLine, "cube") == 0
		|| std::strcmp(lpCmdLine, "sphere") == 0
		|| std::strcmp(lpCmdLine, "gem") == 0
		|| std::strcmp(lpCmdLine, "bezier") == 0
		|| std::strcmp(lpCmdLine, "normals") == 0;

	const auto imagingMode = ImagingDraw::modeFor(lpCmdLine);
	const bool imaging = imagingMode != ImagingDraw::Mode::None;
	
	const bool mygame = std::strcmp(lpCmdLine, "mygame") == 0;

	constexpr int WIDTH = 1024;
	constexpr int HEIGHT = 1024;
	Window window;
	window.create(WIDTH, HEIGHT, mygame ? "MyGame | Find the beacon" : "My Window");

	Core core;
	core.init(window.hwnd, window.width, window.height);
	core.createRootSignature(!basic, imaging || mygame);

	ShaderManager shaders;
	TriangleDraw triangle;
	GeometryDraw geometryDraw;
	ImagingDraw imagingDraw;
	AnimationDraw animationDraw;
	MyGame myGame;

	if (mygame)
		myGame.init(&core, shaders);
	else if (animated)
		animationDraw.init(&core, shaders, lpCmdLine);
	else if (imaging)
		imagingDraw.init(&core, shaders, imagingMode);
	else if (geometry)
		geometryDraw.init(&core, shaders, lpCmdLine);
	else
	{
		auto triangleMode = TriangleDraw::Mode::Lights;
		if (basic)
			triangleMode = TriangleDraw::Mode::Basic;
		else if (pulse)
			triangleMode = TriangleDraw::Mode::Pulse;
		triangle.init(&core, shaders, triangleMode);
	}

	Timer timer;
	float geometryTime = 0.0f;

	while (true)
	{
		if (!window.processMessages() || window.keys[VK_ESCAPE])
			break;

		core.beginFrame();

		const float dt = timer.dt();

		if (mygame)
		{
			myGame.update(window, dt);
			myGame.draw(&core,  static_cast<float>(WIDTH) / HEIGHT);
		}
		else if (animated)
		{
			animationDraw.draw(&core, dt, static_cast<float>(WIDTH) / HEIGHT);
		}
		else if (imaging)
		{
			imagingDraw.draw(&core, static_cast<float>(WIDTH) / HEIGHT);
		}
		else if (geometry)
		{
			geometryTime += dt;
			geometryDraw.draw(&core, geometryTime, static_cast<float>(WIDTH) / HEIGHT);
		}
		else
		{
			triangle.draw(&core, dt, WIDTH, HEIGHT);
		}
		core.finishFrame();
	}
	core.flushGraphicsQueue();

	if (mygame)
		myGame.release();
	else if (animated)
		animationDraw.release();
	else if (imaging)
		imagingDraw.release();
	else if (geometry)
		geometryDraw.release();
	else
		triangle.release();
	shaders.release();
	core.release();
	DestroyWindow(window.hwnd);
	return 0;
}
