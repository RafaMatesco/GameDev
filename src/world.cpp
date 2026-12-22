#include "world.h"
#include "raymath.h"

BoundingBox WorldBlock::GetBounds() const {
    Vector3 half = Vector3Scale(size, 0.5f);
    return BoundingBox{
        Vector3Subtract(center, half),
        Vector3Add(center, half)
    };
}

static void AddArchipelagoExpansion(World& world, Color floorA, Color floorB, Color bridgeC, Color pillarC, Color wallC) {
    world.arenaHalfExtent = 180.0f;

    auto addBridge = [&](Vector3 from, Vector3 to, int steps, float width) {
        for (int i = 1; i < steps; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(steps);
            Vector3 p = Vector3Lerp(from, to, t);
            world.blocks.push_back({ { p.x, p.y - 0.35f, p.z }, { width, 0.7f, width }, bridgeC, BlockKind::Platform });
        }
    };

    // === ILHA NORTE: Santuário do Guardião (Mini-Boss) ===
    addBridge({ 0.0f, 0.0f, -24.0f }, { 0.0f, 1.5f, -82.0f }, 8, 5.2f);
    world.blocks.push_back({ { 0.0f, 1.0f, -108.0f }, { 48.0f, 1.0f, 44.0f }, floorA, BlockKind::Floor });
    world.blocks.push_back({ { -18.0f, 4.0f, -122.0f }, { 2.4f, 6.0f, 2.4f }, pillarC, BlockKind::Solid });
    world.blocks.push_back({ {  18.0f, 4.0f, -122.0f }, { 2.4f, 6.0f, 2.4f }, pillarC, BlockKind::Solid });
    world.blocks.push_back({ { -18.0f, 4.0f,  -94.0f }, { 2.4f, 6.0f, 2.4f }, pillarC, BlockKind::Solid });
    world.blocks.push_back({ {  18.0f, 4.0f,  -94.0f }, { 2.4f, 6.0f, 2.4f }, pillarC, BlockKind::Solid });
    world.blocks.push_back({ {   0.0f, 3.0f, -128.0f }, { 22.0f, 4.0f, 1.6f }, wallC, BlockKind::Solid });

    // === ILHA OESTE DISTANTE: Bosque das Ruínas ===
    addBridge({ -48.0f, 0.2f, -4.0f }, { -84.0f, 0.5f, -20.0f }, 5, 4.6f);
    world.blocks.push_back({ { -108.0f, 0.0f, -24.0f }, { 44.0f, 1.0f, 48.0f }, floorB, BlockKind::Floor });
    world.blocks.push_back({ { -122.0f, 3.0f, -38.0f }, { 2.2f, 5.0f, 2.2f }, pillarC, BlockKind::Solid });
    world.blocks.push_back({ {  -96.0f, 3.0f, -10.0f }, { 2.2f, 5.0f, 2.2f }, pillarC, BlockKind::Solid });
    world.blocks.push_back({ { -112.0f, 1.8f, -24.0f }, { 1.4f, 2.8f, 12.0f }, wallC, BlockKind::Solid });
    // Portal de Emergência (Oeste)
    world.blocks.push_back({ { -122.0f, 0.6f, -6.0f }, { 4.2f, 0.2f, 4.2f }, { 235, 138, 62, 255 }, BlockKind::Portal });

    // === ILHA LESTE DISTANTE: Pátio das Colunas ===
    addBridge({ 48.0f, 0.4f, -4.0f }, { 84.0f, 0.8f, -20.0f }, 5, 4.6f);
    world.blocks.push_back({ { 108.0f, 0.3f, -24.0f }, { 44.0f, 1.0f, 48.0f }, floorA, BlockKind::Floor });
    world.blocks.push_back({ {  96.0f, 3.3f, -38.0f }, { 2.2f, 5.0f, 2.2f }, pillarC, BlockKind::Solid });
    world.blocks.push_back({ { 122.0f, 3.3f, -10.0f }, { 2.2f, 5.0f, 2.2f }, pillarC, BlockKind::Solid });
    world.blocks.push_back({ { 112.0f, 2.1f, -24.0f }, { 1.4f, 2.8f, 12.0f }, wallC, BlockKind::Solid });
    // Portal Relâmpago (Leste)
    world.blocks.push_back({ { 122.0f, 0.9f, -6.0f }, { 4.2f, 0.2f, 4.2f }, { 248, 205, 68, 255 }, BlockKind::Portal });

    // === ILHAS SUL-OESTE & SUL-LESTE (Postos Avançados) ===
    addBridge({ -18.0f, 0.0f, 22.0f }, { -66.0f, 0.0f, 68.0f }, 7, 4.5f);
    world.blocks.push_back({ { -84.0f, -0.5f, 84.0f }, { 36.0f, 1.0f, 36.0f }, floorB, BlockKind::Floor });
    world.blocks.push_back({ { -94.0f, 2.2f, 94.0f }, { 2.2f, 4.8f, 2.2f }, pillarC, BlockKind::Solid });

    addBridge({ 18.0f, 0.0f, 22.0f }, { 66.0f, 0.5f, 68.0f }, 7, 4.5f);
    world.blocks.push_back({ { 84.0f, 0.0f, 84.0f }, { 36.0f, 1.0f, 36.0f }, floorA, BlockKind::Floor });
    world.blocks.push_back({ { 94.0f, 2.7f, 94.0f }, { 2.2f, 4.8f, 2.2f }, pillarC, BlockKind::Solid });

    // === 2 ILHAS DO TESOURO ISOLADAS (NW e NE — sem ponte fixa!) ===
    world.blocks.push_back({ { -105.0f, 2.5f, -108.0f }, { 24.0f, 1.0f, 24.0f }, floorB, BlockKind::Floor });
    world.blocks.push_back({ {  105.0f, 2.5f, -108.0f }, { 24.0f, 1.0f, 24.0f }, floorA, BlockKind::Floor });
}

World World::CreateTestArena() {
    World world;
    world.arenaHalfExtent = 48.0f;
    world.blocks.reserve(40);

    const Color floorMain{ 216, 224, 232, 255 };
    const Color floorWest{ 204, 222, 212, 255 };
    const Color floorEast{ 226, 216, 206, 255 };
    const Color bridgeColor{ 188, 198, 212, 255 };
    const Color pillarColor{ 148, 166, 188, 255 };
    const Color wallColor{ 176, 188, 202, 255 };
    const Color platColor{ 132, 178, 152, 255 };

    // === ILHA CENTRAL ===
    world.blocks.push_back({ { 0.0f, -0.5f, 0.0f }, { 40.0f, 1.0f, 40.0f }, floorMain, BlockKind::Floor });

    // Cofre central (placeholder)
    world.blocks.push_back({ { 0.0f, 1.5f, -6.0f }, { 3.6f, 3.0f, 3.6f }, { 232, 178, 72, 255 }, BlockKind::Vault });

    // Portal de extração (placeholder)
    world.blocks.push_back({ { 0.0f, 0.1f, 14.0f }, { 4.4f, 0.2f, 4.4f }, { 82, 200, 230, 255 }, BlockKind::Portal });

    // Pilares principais
    world.blocks.push_back({ { -10.0f, 2.5f, -10.0f }, { 2.2f, 5.0f, 2.2f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ {  10.0f, 2.5f, -10.0f }, { 2.2f, 5.0f, 2.2f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { -10.0f, 2.5f,  10.0f }, { 2.2f, 5.0f, 2.2f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ {  10.0f, 2.5f,  10.0f }, { 2.2f, 5.0f, 2.2f }, pillarColor, BlockKind::Solid });

    // Muros baixos para cobertura e teste de câmera 3P
    world.blocks.push_back({ { -6.5f, 1.4f, 2.0f }, { 1.0f, 2.8f, 6.0f }, wallColor, BlockKind::Solid });
    world.blocks.push_back({ {  6.5f, 1.4f, 2.0f }, { 1.0f, 2.8f, 6.0f }, wallColor, BlockKind::Solid });
    world.blocks.push_back({ {  0.0f, 1.8f, -14.0f }, { 10.0f, 3.6f, 1.2f }, wallColor, BlockKind::Solid });

    // Degraus e plataformas elevadas da ilha central
    world.blocks.push_back({ { -13.5f, 0.5f, 2.0f }, { 3.0f, 1.0f, 3.0f }, platColor, BlockKind::Platform });
    world.blocks.push_back({ { -13.5f, 1.1f, -1.5f }, { 3.0f, 2.2f, 3.0f }, platColor, BlockKind::Platform });
    world.blocks.push_back({ { -13.5f, 1.7f, -5.5f }, { 4.2f, 3.4f, 4.2f }, platColor, BlockKind::Platform });

    world.blocks.push_back({ { 13.5f, 0.6f, 1.0f }, { 3.2f, 1.2f, 4.0f }, platColor, BlockKind::Platform });
    world.blocks.push_back({ { 13.5f, 1.3f, -3.5f }, { 3.8f, 2.6f, 4.0f }, platColor, BlockKind::Platform });

    // === PONTE OESTE (com pequeno vão no meio para usar pulo ou Ponte de Luz) ===
    world.blocks.push_back({ { -22.5f, -0.35f, 0.0f }, { 5.0f, 0.7f, 4.2f }, bridgeColor, BlockKind::Platform });
    world.blocks.push_back({ { -28.0f,  0.15f, 0.0f }, { 3.6f, 0.7f, 3.6f }, bridgeColor, BlockKind::Platform });

    // === ILHA OESTE (Jardim Flutuante) ===
    world.blocks.push_back({ { -38.0f, 0.0f, 0.0f }, { 16.0f, 1.0f, 20.0f }, floorWest, BlockKind::Floor });
    world.blocks.push_back({ { -38.0f, 2.2f, -6.5f }, { 2.0f, 3.4f, 2.0f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { -38.0f, 2.2f,  6.5f }, { 2.0f, 3.4f, 2.0f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { -42.5f, 1.6f,  0.0f }, { 1.4f, 2.2f, 8.0f }, wallColor, BlockKind::Solid });
    world.blocks.push_back({ { -36.5f, 1.0f,  0.0f }, { 3.4f, 1.0f, 3.4f }, platColor, BlockKind::Platform });

    // === PONTE LESTE ===
    world.blocks.push_back({ { 22.5f, -0.35f, -1.0f }, { 5.0f, 0.7f, 4.2f }, bridgeColor, BlockKind::Platform });
    world.blocks.push_back({ { 28.0f,  0.25f, -1.0f }, { 3.6f, 0.7f, 3.6f }, bridgeColor, BlockKind::Platform });

    // === ILHA LESTE (Torre / Forja Flutuante) ===
    world.blocks.push_back({ { 38.0f, 0.25f, -1.0f }, { 16.0f, 1.0f, 20.0f }, floorEast, BlockKind::Floor });
    world.blocks.push_back({ { 35.0f, 2.4f, -6.5f }, { 2.2f, 3.8f, 2.2f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { 41.0f, 2.4f,  4.5f }, { 2.2f, 3.8f, 2.2f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { 42.5f, 1.9f, -4.5f }, { 1.4f, 2.4f, 7.0f }, wallColor, BlockKind::Solid });
    world.blocks.push_back({ { 38.0f, 1.25f, -1.0f }, { 4.2f, 1.0f, 4.2f }, platColor, BlockKind::Platform });

    AddArchipelagoExpansion(world, floorMain, floorWest, bridgeColor, pillarColor, wallColor);
    return world;
}

World World::CreateHubIsland() {
    World world;
    world.arenaHalfExtent = 16.0f;
    world.blocks.reserve(12);

    const Color floorHub{ 212, 224, 214, 255 };
    const Color pillarColor{ 148, 166, 188, 255 };
    const Color wallColor{ 176, 188, 202, 255 };

    // Ilha segura principal do Hub
    world.blocks.push_back({ { 0.0f, -0.5f, 0.0f }, { 24.0f, 1.0f, 24.0f }, floorHub, BlockKind::Floor });

    // Pilares decorativos nos cantos
    world.blocks.push_back({ { -9.5f, 2.2f, -9.5f }, { 1.8f, 4.4f, 1.8f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ {  9.5f, 2.2f, -9.5f }, { 1.8f, 4.4f, 1.8f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { -9.5f, 1.6f,  9.5f }, { 1.8f, 3.2f, 1.8f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ {  9.5f, 1.6f,  9.5f }, { 1.8f, 3.2f, 1.8f }, pillarColor, BlockKind::Solid });

    // Mureta de fundo
    world.blocks.push_back({ { 0.0f, 1.2f, -11.5f }, { 12.0f, 2.4f, 0.9f }, wallColor, BlockKind::Solid });

    // Estação: Baú Permanente (esquerda)
    world.blocks.push_back({ { -6.0f, 0.65f, -3.0f }, { 2.2f, 1.3f, 1.6f }, { 232, 178, 72, 255 }, BlockKind::Vault });

    // Estação: Alquimia (esquerda-frente)
    world.blocks.push_back({ { -6.0f, 0.65f,  4.5f }, { 2.0f, 1.3f, 2.0f }, { 82, 188, 128, 255 }, BlockKind::Solid });

    // Estação: Forja / Altar de Upgrades (direita)
    world.blocks.push_back({ { 6.0f, 0.85f, -3.0f }, { 2.2f, 1.7f, 2.2f }, { 138, 92, 208, 255 }, BlockKind::Solid });

    // Boneco de Treino (direita-frente)
    world.blocks.push_back({ { 6.0f, 0.95f,  4.5f }, { 1.0f, 1.9f, 1.0f }, { 210, 145, 95, 255 }, BlockKind::Solid });

    // Estação: Portal de Contrato (frente)
    world.blocks.push_back({ { 0.0f, 0.1f, -8.5f }, { 4.4f, 0.2f, 4.4f }, { 82, 200, 230, 255 }, BlockKind::Portal });

    return world;
}

World World::CreateSolarTower() {
    World world;
    world.arenaHalfExtent = 36.0f;
    world.blocks.reserve(18);

    const Color stone{ 230, 218, 198, 255 };
    const Color goldStep{ 232, 188, 92, 255 };
    const Color pillar{ 165, 148, 132, 255 };

    // Base da Torre Solar
    world.blocks.push_back({ { 0.0f, -0.5f, 0.0f }, { 28.0f, 1.0f, 28.0f }, stone, BlockKind::Floor });
    world.blocks.push_back({ { 0.0f, 0.1f, 11.0f }, { 4.4f, 0.2f, 4.4f }, { 82, 200, 230, 255 }, BlockKind::Portal });
    world.blocks.push_back({ { 0.0f, 1.5f, -5.0f }, { 3.6f, 3.0f, 3.6f }, { 232, 178, 72, 255 }, BlockKind::Vault });

    // Degraus em espiral para o topo
    world.blocks.push_back({ { -9.0f, 1.0f,  4.0f }, { 4.5f, 0.8f, 4.5f }, goldStep, BlockKind::Platform });
    world.blocks.push_back({ { -9.0f, 2.4f, -4.0f }, { 4.5f, 0.8f, 4.5f }, goldStep, BlockKind::Platform });
    world.blocks.push_back({ {  0.0f, 3.8f, -11.0f }, { 8.0f, 0.8f, 5.0f }, goldStep, BlockKind::Platform });
    world.blocks.push_back({ {  9.0f, 5.2f, -4.0f }, { 5.0f, 0.8f, 5.0f }, goldStep, BlockKind::Platform });
    world.blocks.push_back({ {  0.0f, 6.4f,  0.0f }, { 7.0f, 1.0f, 7.0f }, { 246, 204, 102, 255 }, BlockKind::Platform });

    world.blocks.push_back({ { -11.0f, 2.5f, -11.0f }, { 2.0f, 5.0f, 2.0f }, pillar, BlockKind::Solid });
    world.blocks.push_back({ {  11.0f, 2.5f, -11.0f }, { 2.0f, 5.0f, 2.0f }, pillar, BlockKind::Solid });

    AddArchipelagoExpansion(world, stone, goldStep, goldStep, pillar, stone);
    return world;
}

World World::CreateArcaneAbyss() {
    World world;
    world.arenaHalfExtent = 46.0f;
    world.blocks.reserve(16);

    const Color obsidian{ 128, 122, 152, 255 };
    const Color crystal{ 148, 118, 215, 255 };

    // Ilha inicial (portal)
    world.blocks.push_back({ { 0.0f, -0.5f, 10.0f }, { 14.0f, 1.0f, 14.0f }, obsidian, BlockKind::Floor });
    world.blocks.push_back({ { 0.0f, 0.1f, 14.0f }, { 4.4f, 0.2f, 4.4f }, { 82, 200, 230, 255 }, BlockKind::Portal });

    // Ilhas separadas por vãos maiores (incentiva Ponte de Luz e Salto Gravitacional)
    world.blocks.push_back({ { 0.0f, 0.0f, -5.0f }, { 12.0f, 1.0f, 12.0f }, obsidian, BlockKind::Floor });
    world.blocks.push_back({ { 0.0f, 1.5f, -6.0f }, { 3.6f, 3.0f, 3.6f }, { 232, 178, 72, 255 }, BlockKind::Vault });

    world.blocks.push_back({ { -20.0f, 1.0f, -5.0f }, { 11.0f, 1.0f, 11.0f }, crystal, BlockKind::Floor });
    world.blocks.push_back({ {  20.0f, 1.0f, -5.0f }, { 11.0f, 1.0f, 11.0f }, crystal, BlockKind::Floor });
    world.blocks.push_back({ {   0.0f, 2.2f, -24.0f }, { 12.0f, 1.0f, 12.0f }, crystal, BlockKind::Floor });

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
