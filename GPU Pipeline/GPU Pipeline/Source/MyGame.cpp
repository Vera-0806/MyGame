#define NOMINMAX
#include "MyGame.h"
#include "RenderSupport.h"
#include "Window.h"

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <string>

namespace
{
    constexpr float PlayerHalfWidth = 0.25f;
    constexpr float EyeY = 0.65f;
    constexpr float MoveSpeed = 2.5f;
    constexpr float MouseSensitivity = 0.0025f;
    constexpr float MaxPitch = 1.45f;
    constexpr float PatrolSpeed = 0.95f;
    constexpr float PatrolPause = 0.65f;
    constexpr float AlertResetMargin = 0.35f;
    constexpr float TrexScale = 0.003f;
    constexpr float TrexTurnRadius = 2.4f;

    bool clipSegmentAxis(float start, float end, float min, float max, float& enter, float& leave)
    {
        const float direction = end - start;
        if (direction == 0.0f)
            return start >= min && start <= max;
        float nearTime = (min - start) / direction;
        float farTime = (max - start) / direction;
        if (nearTime > farTime)
            std::swap(nearTime, farTime);
        enter = std::max(enter, nearTime);
        leave = std::min(leave, farTime);
        return enter <= leave;
    }

    std::filesystem::path readAssetPath(std::istream& input)
    {
        std::string value;
        if (!(input >> std::quoted(value)) || value.empty())
            throw std::runtime_error("MyGame.level: missing asset path.");
        const std::filesystem::path path(std::u8string(value.begin(), value.end()));
        if (path.has_root_path() || std::find(path.begin(), path.end(), "..") != path.end())
            throw std::runtime_error("MyGame.level: asset path must be relative to the executable: " + value);
        return path;
    }
}

MyGame::Level MyGame::loadLevel()
{
    std::ifstream input(ShaderManager::getShaderPath(L"Levels/MyGame.level"));
    if (!input)
        throw std::runtime_error("Unable to open Levels/MyGame.level next to the executable.");

    Level loaded;
    std::string entry;
    while (input >> entry)
    {
        if (entry == "spawn")
        {
            input >> loaded.spawn.x >> loaded.spawn.z;
        }
        else if (entry == "beacon")
        {
            auto& beacon = loaded.beaconPosition;
            input >> beacon.x >> beacon.y >> beacon.z >> loaded.beaconReach;
        }
        else if (entry == "trex")
        {
            auto& trex = loaded.trexPosition;
            input >> trex.x >> trex.y >> trex.z >> loaded.trexAlertRadius;
        }
        else if (entry == "mesh")
        {
            std::string role, type;
            input >> role >> type;
            if (role == "tree" && type == "static-gem")
                loaded.treeModel = {readAssetPath(input), readAssetPath(input)};
            else if (role == "trex" && type == "animated-gem")
                loaded.trexModel = {readAssetPath(input), readAssetPath(input)};
            else if (role == "beacon" && (type == "box" || type == "sphere"))
                loaded.beaconMesh = type == "sphere" ? GeometryDraw::BeaconMesh::Sphere : GeometryDraw::BeaconMesh::Box;
            else if (role == "grass" && (type == "crossed-cards" || type == "none"))
                loaded.grassEnabled = type == "crossed-cards";
            else if (!(role == "ground" && type == "plane") && !(role == "wall" && type == "box"))
                throw std::runtime_error("MyGame.level: unsupported mesh type " + type + " for " + role);
        }
        else if (entry == "ground")
        {
            input >> loaded.groundHalfSize.x >> loaded.groundHalfSize.z;
        }
        else if (entry == "obstacle" && loaded.obstacles.size() < 128)
        {
            Obstacle wall{{0, 0, 0}, {0, 1, 0}};
            input >> wall.center.x >> wall.center.z >> wall.halfSize.x >> wall.halfSize.z;
            loaded.obstacles.push_back(wall);
        }
        else if (entry == "grass")
        {
            Vec3 patch(0, -1, 0);
            input >> patch.x >> patch.z;
            loaded.grassPatches.push_back(patch);
        }
        else if (entry == "patrol")
        {
            Vec3 point;
            input >> point.x >> point.z;
            loaded.patrolPoints.push_back(point);
        }
        else if (entry == "tree")
        {
            Vec4 tree(0, -1, 0, 0);
            input >> tree.x >> tree.z >> tree.w;
            if (tree.w <= 0.0f)
                throw std::runtime_error("MyGame.level: tree scale must be positive.");
            loaded.trees.push_back(tree);
        }
        else
        {
            throw std::runtime_error("MyGame.level: unknown entry or too many walls: " + entry);
        }
        if (!input)
            throw std::runtime_error("MyGame.level: invalid " + entry + " entry.");
    }
    if (input.bad() || !input.eof())
        throw std::runtime_error("MyGame.level: unable to read level data.");
    if (loaded.groundHalfSize.x <= PlayerHalfWidth || loaded.groundHalfSize.z <= PlayerHalfWidth ||
        loaded.beaconReach <= 0 || loaded.trexAlertRadius <= 0)
        throw std::runtime_error("MyGame.level: invalid ground dimensions or interaction radii.");
    for (const Obstacle& wall : loaded.obstacles)
    {
        if (wall.halfSize.x <= 0 || wall.halfSize.z <= 0)
            throw std::runtime_error("MyGame.level: obstacle sizes must be positive.");
    }
    if (!loaded.patrolPoints.empty())
    {
        for (Vec3& point : loaded.patrolPoints)
            point.y = loaded.trexPosition.y;
        const auto validateSegment = [&](const Vec3& from, const Vec3& to)
        {
            const auto onGround = [&](const Vec3& point)
            {
                return std::abs(point.x) + TrexTurnRadius <= loaded.groundHalfSize.x &&
                    std::abs(point.z) + TrexTurnRadius <= loaded.groundHalfSize.z;
            };
            if (!onGround(from) || !onGround(to))
                throw std::runtime_error("MyGame.level: T-rex patrol needs more clearance from the ground edge.");

            for (const Obstacle& wall : loaded.obstacles)
            {
                const float halfX = wall.halfSize.x + TrexTurnRadius;
                const float halfZ = wall.halfSize.z + TrexTurnRadius;
                float enter = 0.0f;
                float leave = 1.0f;
                if (clipSegmentAxis(from.x, to.x, wall.center.x - halfX, wall.center.x + halfX, enter, leave) &&
                    clipSegmentAxis(from.z, to.z, wall.center.z - halfZ, wall.center.z + halfZ, enter, leave))
                    throw std::runtime_error("MyGame.level: T-rex patrol needs at least 2.4 units of wall clearance.");
            }
        };
        validateSegment(loaded.trexPosition, loaded.patrolPoints.front());
        const Vec3* previous = &loaded.patrolPoints.back();
        for (const Vec3& point : loaded.patrolPoints)
        {
            validateSegment(*previous, point);
            previous = &point;
        }
    }
    if (loaded.grassPatches.empty())
        loaded.grassPatches.emplace_back(2.05f, -1.0f, 0.09f);
    return loaded;
}

bool MyGame::overlapsObstacle(float x, float z) const
{
    return std::any_of(level.obstacles.begin(), level.obstacles.end(), [x, z](const Obstacle& wall)
    {
        return std::abs(x - wall.center.x) < wall.halfSize.x + PlayerHalfWidth &&
            std::abs(z - wall.center.z) < wall.halfSize.z + PlayerHalfWidth;
    });
}

void MyGame::init(Core* core, ShaderManager& shaders)
{
    level = loadLevel();
    playerX = level.spawn.x;
    playerZ = level.spawn.z;
    if (std::abs(playerX) > level.groundHalfSize.x - PlayerHalfWidth ||
        std::abs(playerZ) > level.groundHalfSize.z - PlayerHalfWidth ||
        overlapsObstacle(playerX, playerZ))
        throw std::runtime_error("MyGame.level: spawn must be on the ground and clear of obstacles.");
    yaw = 0.0f;
    pitch = 0.0f;
    windTime = 0.0f;
    lookingWithMouse = false;

    beaconActive = false;
    eWasDown = (GetAsyncKeyState('E') & 0x8000) != 0;
    beaconPrompt = BeaconPrompt::Search;
    sampleSeconds = 0.0f;
    sampleFrames = 0;
    framesPerSecond = 0.0f;

    scene.init(core, shaders, "mygame", level.beaconMesh);
    if (level.grassEnabled)
        scene.initGrassPatches(core, level.grassPatches);
    scene.initTrees(core, shaders, level.trees, ShaderManager::getShaderPath(level.treeModel.mesh.c_str()),
        ShaderManager::getShaderPath(level.treeModel.albedo.c_str()));
    obstacleTransforms.clear();
    obstacleTransforms.reserve(level.obstacles.size());
    for (const Obstacle& wall : level.obstacles)
        obstacleTransforms.push_back(Matrix::translation(wall.center) * Matrix::scaling(wall.halfSize));

    npcState = NpcState::Idle;
    npcPosition = level.trexPosition;
    npcYaw = 0.0f;
    npcPause = PatrolPause;
    nextPatrolPoint = 0;
    npcCanRoar = true;
    trex.init(core, shaders, "animation idle", ShaderManager::getShaderPath(level.trexModel.mesh.c_str()),
        ShaderManager::getShaderPath(level.trexModel.albedo.c_str()));
    trex.updatePose(0.0f);
}

void MyGame::update(const Window& window, float deltaTime)
{
    sampleSeconds += deltaTime;
    ++sampleFrames;
    if (sampleSeconds >= 1.0f)
    {
        framesPerSecond = sampleFrames / sampleSeconds;
        sampleSeconds = 0.0f;
        sampleFrames = 0;
        updateWindowTitle(window);
    }

    if (GetForegroundWindow() != window.hwnd)
    {
        lookingWithMouse = false;
        eWasDown = (GetAsyncKeyState('E') & 0x8000) != 0;
        return;
    }

    windTime = std::fmod(windTime + deltaTime, 6.283185307f / 2.3f);

    RECT client{};
    POINT cursor{};
    if ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0 &&
        GetClientRect(window.hwnd, &client) &&
        GetCursorPos(&cursor))
    {
        POINT centre{
            (client.left + client.right) / 2,
            (client.top + client.bottom) / 2
        };

        if (ClientToScreen(window.hwnd, &centre) &&
            SetCursorPos(centre.x, centre.y))
        {
            if (lookingWithMouse)
            {
                yaw = std::remainder(
                    yaw + (cursor.x - centre.x) * MouseSensitivity,
                    6.283185307f);
                pitch = std::clamp(
                    pitch - (cursor.y - centre.y) * MouseSensitivity,
                    -MaxPitch, MaxPitch);
            }
            lookingWithMouse = true;
        }
        else
        {
            lookingWithMouse = false;
        }
    }
    else
    {
        lookingWithMouse = false;
    }

    const auto held = [](int key)
        {
            return (GetAsyncKeyState(key) & 0x8000) != 0 ? 1.0f : 0.0f;
        };

    const float forward = held('W') - held('S');
    const float sideways = held('D') - held('A');
    const float inputLength = std::sqrt(forward * forward + sideways * sideways);
    if (inputLength == 0.0f)
    {
        updateBeacon(window);
        updateNpc(deltaTime);
        return;
    }

    const float distance =
        MoveSpeed * std::clamp(deltaTime, 0.0f, 0.05f) / inputLength;
    const float sinYaw = std::sin(yaw);
    const float cosYaw = std::cos(yaw);

    const float dx = (forward * sinYaw + sideways * cosYaw) * distance;
    const float dz = (forward * cosYaw - sideways * sinYaw) * distance;

    const float limitX = level.groundHalfSize.x - PlayerHalfWidth;
    const float limitZ = level.groundHalfSize.z - PlayerHalfWidth;
    const float nextX = std::clamp(playerX + dx, -limitX, limitX);
    if (!overlapsObstacle(nextX, playerZ))
        playerX = nextX;

    const float nextZ = std::clamp(playerZ + dz, -limitZ, limitZ);
    if (!overlapsObstacle(playerX, nextZ))
        playerZ = nextZ;

    updateBeacon(window);
    updateNpc(deltaTime);
}

void MyGame::draw(Core* core, float aspect)
{
    const Vec3 eye(playerX, EyeY, playerZ);
    const float cosPitch = std::cos(pitch);
    const Vec3 direction(
        std::sin(yaw) * cosPitch,
        std::sin(pitch),
        std::cos(yaw) * cosPitch);

    const Matrix view = Matrix::lookAt(eye, eye + direction, Vec3(0, 1, 0));
    const Matrix projection = Matrix::perspective(1.047197551f, aspect, 0.05f, 100.0f);

    const Matrix viewProjection = projection * view;
    const Matrix skyView = Matrix::lookAt(Vec3(0, 0, 0), direction, Vec3(0, 1, 0));
    const Matrix skyClipToWorld = (projection * skyView).invert();
    scene.drawGame(core, viewProjection, level.groundHalfSize, obstacleTransforms, skyClipToWorld);
    scene.drawGrass(core, viewProjection, windTime);

    const Matrix beaconWorld =
        Matrix::translation(level.beaconPosition) *
        Matrix::scaling(Vec3(0.17f, 0.55f, 0.17f));

    scene.drawBeacon(core, beaconWorld, viewProjection, beaconActive);

    Matrix trexRotation;
    trexRotation.rotationY(npcYaw);
    const Matrix trexWorld = Matrix::translation(npcPosition) * trexRotation *
        Matrix::scaling(Vec3(TrexScale, TrexScale, TrexScale));

    trex.drawModel(core, trexWorld, viewProjection);
}

void MyGame::release()
{
    scene.release();
    trex.release();
}

void MyGame::updateBeacon(const Window& window)
{
    const bool eDown = (GetAsyncKeyState('E') & 0x8000) != 0;
    const bool ePressed = eDown && !eWasDown;
    eWasDown = eDown;

    const float dx = playerX - level.beaconPosition.x;
    const float dz = playerZ - level.beaconPosition.z;
    const bool inRange = dx * dx + dz * dz <= level.beaconReach * level.beaconReach;

    if (inRange && ePressed)
        beaconActive = true;

    const BeaconPrompt next = beaconActive ? BeaconPrompt::Complete
        : inRange ? BeaconPrompt::Interact
        : BeaconPrompt::Search;

    if (next != beaconPrompt)
    {
        beaconPrompt = next;
        updateWindowTitle(window);
    }
}

void MyGame::updateWindowTitle(const Window& window) const
{
    const wchar_t* prompt = L"Find the beacon";
    switch (beaconPrompt)
    {
    case BeaconPrompt::Search:
        break;
    case BeaconPrompt::Interact:
        prompt = L"Press E to activate";
        break;
    case BeaconPrompt::Complete:
        prompt = L"Mission complete";
        break;
    }

    wchar_t title[128];
    if (framesPerSecond > 0.0f)
        std::swprintf(title, 128, L"MyGame | %ls | %.1f FPS | %.2f ms/frame",
            prompt, framesPerSecond, 1000.0f / framesPerSecond);
    else
        std::swprintf(title, 128, L"MyGame | %ls", prompt);
    SetWindowTextW(window.hwnd, title);
}

void MyGame::faceNpc(float dx, float dz)
{
    if (std::hypot(dx, dz) > 0.001f)
        npcYaw = std::atan2(-dx, -dz);
}

void MyGame::updateNpc(float deltaTime)
{
    const float dx = playerX - npcPosition.x;
    const float dz = playerZ - npcPosition.z;
    const float playerDistance = std::hypot(dx, dz);

    if (npcState == NpcState::Roaring)
    {
        faceNpc(dx, dz);
        trex.updatePose(deltaTime);
        if (trex.clipFinished())
        {
            npcState = NpcState::Idle;
            npcPause = 0.0f;
            if (level.patrolPoints.empty())
                trex.playClip("idle", true);
        }
        return;
    }

    if (playerDistance > level.trexAlertRadius + AlertResetMargin)
        npcCanRoar = true;
    if (npcCanRoar && playerDistance <= level.trexAlertRadius)
    {
        npcCanRoar = false;
        npcState = NpcState::Roaring;
        faceNpc(dx, dz);
        trex.playClip("roar", false);
    }
    else if (!level.patrolPoints.empty())
    {
        npcPause = std::max(0.0f, npcPause - deltaTime);
        if (npcPause == 0.0f)
        {
            const Vec3& target = level.patrolPoints[nextPatrolPoint];
            const float toX = target.x - npcPosition.x;
            const float toZ = target.z - npcPosition.z;
            const float remaining = std::hypot(toX, toZ);
            const float step = PatrolSpeed * std::clamp(deltaTime, 0.0f, 0.05f);
            faceNpc(toX, toZ);
            if (remaining <= step)
            {
                npcPosition = target;
                nextPatrolPoint = (nextPatrolPoint + 1) % level.patrolPoints.size();
                npcPause = PatrolPause;
                npcState = NpcState::Idle;
                trex.playClip("idle", true);
            }
            else
            {
                if (npcState != NpcState::Walking)
                {
                    npcState = NpcState::Walking;
                    trex.playClip("walk", true);
                }
                npcPosition.x += toX * (step / remaining);
                npcPosition.z += toZ * (step / remaining);
            }
        }
    }

    trex.updatePose(deltaTime);
}
