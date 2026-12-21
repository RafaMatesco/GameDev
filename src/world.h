#pragma once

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

struct World {
    std::vector<WorldBlock> blocks;
    float arenaHalfExtent = 20.0f;

    static World CreateTestArena();
    static World CreateHubIsland();
    static World CreateSolarTower();
    static World CreateArcaneAbyss();

    // Retorna a posição ajustada da câmera para não atravessar blocos sólidos.
    Vector3 ResolveCameraCollision(const Vector3& pivot, const Vector3& desiredPos, float padding = 0.25f) const;
};
