#include "world.h"
#include "raymath.h"

BoundingBox WorldBlock::GetBounds() const {
    Vector3 half = Vector3Scale(size, 0.5f);
    return BoundingBox{
        Vector3Subtract(center, half),
        Vector3Add(center, half)
    };
}

World World::CreateTestArena() {
    World world;
    world.arenaHalfExtent = 20.0f;
    world.blocks.reserve(16);

    // Chão principal da ilha flutuante
    world.blocks.push_back({ { 0.0f, -0.5f, 0.0f }, { 40.0f, 1.0f, 40.0f }, { 216, 224, 232, 255 }, BlockKind::Floor });

    // Cofre central (placeholder)
    world.blocks.push_back({ { 0.0f, 1.5f, -6.0f }, { 3.6f, 3.0f, 3.6f }, { 232, 178, 72, 255 }, BlockKind::Vault });

    // Portal de extração (placeholder)
    world.blocks.push_back({ { 0.0f, 0.1f, 14.0f }, { 4.4f, 0.2f, 4.4f }, { 82, 200, 230, 255 }, BlockKind::Portal });

    // Pilares principais
    const Color pillarColor{ 148, 166, 188, 255 };
    world.blocks.push_back({ { -10.0f, 2.5f, -10.0f }, { 2.2f, 5.0f, 2.2f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ {  10.0f, 2.5f, -10.0f }, { 2.2f, 5.0f, 2.2f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { -10.0f, 2.5f,  10.0f }, { 2.2f, 5.0f, 2.2f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ {  10.0f, 2.5f,  10.0f }, { 2.2f, 5.0f, 2.2f }, pillarColor, BlockKind::Solid });

    // Muros baixos para cobertura e teste de câmera 3P
    const Color wallColor{ 176, 188, 202, 255 };
    world.blocks.push_back({ { -6.5f, 1.4f, 2.0f }, { 1.0f, 2.8f, 6.0f }, wallColor, BlockKind::Solid });
    world.blocks.push_back({ {  6.5f, 1.4f, 2.0f }, { 1.0f, 2.8f, 6.0f }, wallColor, BlockKind::Solid });
    world.blocks.push_back({ {  0.0f, 1.8f, -14.0f }, { 10.0f, 3.6f, 1.2f }, wallColor, BlockKind::Solid });

    // Degraus e plataforma elevada para testar pulo + colisão vertical
    const Color platColor{ 132, 178, 152, 255 };
    world.blocks.push_back({ { -13.5f, 0.5f, 2.0f }, { 3.0f, 1.0f, 3.0f }, platColor, BlockKind::Platform });
    world.blocks.push_back({ { -13.5f, 1.1f, -1.5f }, { 3.0f, 2.2f, 3.0f }, platColor, BlockKind::Platform });
    world.blocks.push_back({ { -13.5f, 1.7f, -5.5f }, { 4.2f, 3.4f, 4.2f }, platColor, BlockKind::Platform });

    // Segunda plataforma do lado direito
    world.blocks.push_back({ { 13.5f, 0.6f, 1.0f }, { 3.2f, 1.2f, 4.0f }, platColor, BlockKind::Platform });
    world.blocks.push_back({ { 13.5f, 1.3f, -3.5f }, { 3.8f, 2.6f, 4.0f }, platColor, BlockKind::Platform });

    return world;
}

Vector3 World::ResolveCameraCollision(const Vector3& pivot, const Vector3& desiredPos, float padding) const {
    Vector3 dir = Vector3Subtract(desiredPos, pivot);
    float maxDist = Vector3Length(dir);
    if (maxDist <= 0.001f) {
        return desiredPos;
    }

    Vector3 dirNorm = Vector3Scale(dir, 1.0f / maxDist);
    Ray ray{ pivot, dirNorm };
    float closestHit = maxDist;

    for (const auto& block : blocks) {
        if (block.kind == BlockKind::Portal) {
            continue;
        }
        RayCollision hit = GetRayCollisionBox(ray, block.GetBounds());
        if (hit.hit && hit.distance >= 0.0f && hit.distance < closestHit) {
            closestHit = hit.distance;
        }
    }

    float finalDist = (closestHit < maxDist) ? (closestHit - padding) : maxDist;
    if (finalDist < 0.4f) {
        finalDist = 0.4f;
    }

    Vector3 resolved = Vector3Add(pivot, Vector3Scale(dirNorm, finalDist));
    if (resolved.y < 0.35f) {
        resolved.y = 0.35f;
    }
    return resolved;
}
