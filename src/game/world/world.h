#pragma once

#include "../data/game_types.h"
#include "raylib.h"
#include <vector>

enum class BlockKind {
    Floor,
    Solid,
    Platform,
    Vault,
    Portal
};

struct WorldBlock {
    Vector3 center{};
    Vector3 size{};
    Color color{ WHITE };
    BlockKind kind = BlockKind::Solid;

    BoundingBox GetBounds() const;
};

struct SceneryInstance {
    SceneryModelId model = SceneryModelId::FloorStone;
    Vector3 position{ 0.0f, 0.0f, 0.0f };
    Vector3 rotationAxis{ 0.0f, 1.0f, 0.0f };
    float rotationDeg = 0.0f;
    Vector3 scale{ 1.0f, 1.0f, 1.0f };
    Color tint{ 255, 255, 255, 255 };
    float cullRadius = 4.0f;
};

struct World {
    // Colisores físicos invisíveis e gatilhos de portal
    std::vector<WorldBlock> blocks;
    // Instâncias 3D modulares que compõem 100% do visual do cenário
    std::vector<SceneryInstance> scenery;
    float arenaHalfExtent = 20.0f;

    static World CreateTestArena();
    static World CreateHubIsland();
    static World CreateSolarTower();
    static World CreateArcaneAbyss();

    Vector3 ResolveCameraCollision(const Vector3& pivot, const Vector3& desiredPos, float padding = 0.25f) const;
};
