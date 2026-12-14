#pragma once
#include "Geometry.h"
#include "Animation.h"
#include <vector>

class Window;

class MyGame
{
public:
	void init(Core* core, ShaderManager& shaders);
	void update(const Window& window, float deltaTime);
	void draw(Core* core, float aspect);
	void release();

private:
	struct Obstacle
	{
		Vec3 center;
		Vec3 halfSize;
	};

	struct Level
	{
		struct Model
		{
			std::filesystem::path mesh;
			std::filesystem::path albedo;
		};

		GeometryDraw::BeaconMesh beaconMesh = GeometryDraw::BeaconMesh::Box;
		bool grassEnabled = true;
		Model treeModel{"Models/acacia_003.gem", "Models/Textures/Textures1_alb.png"};
		Model trexModel{"Models/TRex.gem", "Models/Textures/T-rex_Base_Color_alb.png"};
		Vec3 spawn;
		Vec3 groundHalfSize{4.0f, 1.0f, 4.0f};
		std::vector<Obstacle> obstacles;
		std::vector<Vec3> grassPatches;
		std::vector<Vec4> trees;
		Vec3 beaconPosition;
		float beaconReach = 0.0f;
		Vec3 trexPosition;
		float trexAlertRadius = 0.0f;
		std::vector<Vec3> patrolPoints;
	};

	static Level loadLevel();
	bool overlapsObstacle(float x, float z) const;

	Level level;
	std::vector<Matrix> obstacleTransforms;
	GeometryDraw scene;
	float playerX = 0.0f;
	float playerZ = -3.5f;
	float yaw = 0.0f;
	float pitch = 0.0f;
	float windTime = 0.0f;
	bool lookingWithMouse = false;

	enum class BeaconPrompt{Search,Interact,Complete };
	bool beaconActive = false;
	bool eWasDown = false;
	BeaconPrompt beaconPrompt = BeaconPrompt::Search;
	float sampleSeconds = 0.0f;
	unsigned int sampleFrames = 0;
	float framesPerSecond = 0.0f;
	void updateBeacon(const Window& window);
	void updateWindowTitle(const Window& window) const;

	enum class NpcState { Idle, Walking, Roaring };

	AnimationDraw trex;
	NpcState npcState = NpcState::Idle;
	Vec3 npcPosition;
	float npcYaw = 0.0f;
	float npcPause = 0.0f;
	std::size_t nextPatrolPoint = 0;
	bool npcCanRoar = true;

	void faceNpc(float dx, float dz);
	void updateNpc(float deltaTime);
};
