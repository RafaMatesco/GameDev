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
    world.arenaHalfExtent = 180.0f;
    world.blocks.reserve(96);

    const Color grassWind{ 126, 174, 102, 255 };
    const Color stonePale{ 214, 210, 198, 255 };
    const Color stoneWall{ 184, 180, 168, 255 };
    const Color bridgeStone{ 196, 192, 180, 255 };
    const Color pillarColor{ 168, 166, 158, 255 };

    auto addSolidBridge = [&](Vector3 from, Vector3 to, int segs, float width) {
        // Ponte contínua 100% caminhável (sem vãos impossíveis)
        for (int i = 0; i <= segs; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(segs);
            Vector3 p = Vector3Lerp(from, to, t);
            world.blocks.push_back({ { p.x, p.y - 0.35f, p.z }, { width, 0.7f, width }, bridgeStone, BlockKind::Platform });
        }
    };

    // === 1) ILHA CENTRAL: FORTALEZA EM RUÍNAS (Spawn no pátio sul + 2 níveis com escada alcançável) ===
    world.blocks.push_back({ { 0.0f, -0.5f, 0.0f }, { 44.0f, 1.0f, 44.0f }, grassWind, BlockKind::Floor });
    world.blocks.push_back({ { 0.0f, 0.04f, -2.0f }, { 34.0f, 0.12f, 34.0f }, stonePale, BlockKind::Floor });
    // Portal Padrão (Sul da Fortaleza)
    world.blocks.push_back({ { 0.0f, 0.12f, 14.0f }, { 4.4f, 0.2f, 4.4f }, { 82, 200, 230, 255 }, BlockKind::Portal });
    // Muralhas da Fortaleza + Pilares nos cantos
    world.blocks.push_back({ { -15.0f, 2.5f, -15.0f }, { 2.4f, 5.0f, 2.4f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ {  15.0f, 2.5f, -15.0f }, { 2.4f, 5.0f, 2.4f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { -15.0f, 2.5f,  15.0f }, { 2.4f, 5.0f, 2.4f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ {  15.0f, 2.5f,  15.0f }, { 2.4f, 5.0f, 2.4f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ {  -7.0f, 1.4f,   3.0f }, { 1.2f, 2.8f, 6.5f }, stoneWall, BlockKind::Solid });
    world.blocks.push_back({ {   7.0f, 1.4f,   3.0f }, { 1.2f, 2.8f, 6.5f }, stoneWall, BlockKind::Solid });
    // Escadaria alcançável para o Terraço Superior da Fortaleza (degraus de 0.65m)
    world.blocks.push_back({ { -10.5f, 0.35f,  0.5f }, { 3.6f, 0.7f, 2.4f }, stonePale, BlockKind::Platform });
    world.blocks.push_back({ { -10.5f, 0.95f, -1.8f }, { 3.6f, 1.9f, 2.4f }, stonePale, BlockKind::Platform });
    world.blocks.push_back({ { -10.5f, 1.55f, -4.2f }, { 3.6f, 3.1f, 2.4f }, stonePale, BlockKind::Platform });
    world.blocks.push_back({ { -12.5f, 1.85f, -7.2f }, { 6.0f, 3.7f, 5.2f }, stonePale, BlockKind::Platform });
    // Escadaria leste alcançável
    world.blocks.push_back({ {  10.5f, 0.35f,  0.5f }, { 3.6f, 0.7f, 2.4f }, stonePale, BlockKind::Platform });
    world.blocks.push_back({ {  10.5f, 0.95f, -1.8f }, { 3.6f, 1.9f, 2.4f }, stonePale, BlockKind::Platform });
    world.blocks.push_back({ {  12.5f, 1.45f, -4.8f }, { 6.0f, 2.9f, 5.2f }, stonePale, BlockKind::Platform });

    // === 2) ILHA OESTE (Bosque das Ruínas) + Ponte Contínua ===
    addSolidBridge({ -22.0f, 0.0f, 0.0f }, { -32.0f, 0.25f, 0.0f }, 4, 4.6f);
    world.blocks.push_back({ { -42.0f, 0.0f, 0.0f }, { 22.0f, 1.0f, 24.0f }, grassWind, BlockKind::Floor });
    world.blocks.push_back({ { -42.0f, 0.54f, 0.0f }, { 14.0f, 0.12f, 14.0f }, stonePale, BlockKind::Floor });
    world.blocks.push_back({ { -42.0f, 2.5f, -8.5f }, { 2.2f, 4.2f, 2.2f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { -42.0f, 2.5f,  8.5f }, { 2.2f, 4.2f, 2.2f }, pillarColor, BlockKind::Solid });

    // === 3) ILHA LESTE (Pátio das Colunas) + Ponte Contínua ===
    addSolidBridge({ 22.0f, 0.0f, -1.0f }, { 32.0f, 0.35f, -1.0f }, 4, 4.6f);
    world.blocks.push_back({ { 42.0f, 0.25f, -1.0f }, { 22.0f, 1.0f, 24.0f }, grassWind, BlockKind::Floor });
    world.blocks.push_back({ { 42.0f, 0.79f, -1.0f }, { 16.0f, 0.12f, 16.0f }, stonePale, BlockKind::Floor });
    // Colunata do Pátio Leste (como na arte conceitual)
    world.blocks.push_back({ { 36.0f, 2.6f, -7.5f }, { 2.0f, 4.2f, 2.0f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { 48.0f, 2.6f, -7.5f }, { 2.0f, 4.2f, 2.0f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { 36.0f, 2.6f,  5.5f }, { 2.0f, 4.2f, 2.0f }, pillarColor, BlockKind::Solid });
    world.blocks.push_back({ { 48.0f, 2.6f,  5.5f }, { 2.0f, 4.2f, 2.0f }, pillarColor, BlockKind::Solid });

    // === 4) EXPANSÃO DO ARQUIPÉLAGO (Santuário Norte Circular, Ilhas Distantes & 2 Ilhas do Tesouro) ===
    AddArchipelagoExpansion(world, stonePale, grassWind, bridgeStone, pillarColor, stoneWall);
    return world;
}

World World::CreateHubIsland() {
    World world;
    world.arenaHalfExtent = 22.0f;
    world.blocks.reserve(32);

    const Color grassHub{ 118, 168, 98, 255 };
    const Color stonePath{ 178, 184, 192, 255 };
    const Color stoneDark{ 126, 134, 146, 255 };
    const Color forgeStone{ 142, 128, 162, 255 };
    const Color woodBridge{ 148, 102, 64, 255 };

    // Ilha principal gramada (base central)
    world.blocks.push_back({ { 0.0f, -0.5f, 0.0f }, { 24.0f, 1.0f, 22.0f }, grassHub, BlockKind::Floor });

    // Calçamento de pedra central (cruzamento ligando Portal, Baú, Forja e Pátio Sul)
    world.blocks.push_back({ { 0.0f, 0.02f, -1.5f }, { 5.0f, 0.08f, 12.0f }, stonePath, BlockKind::Floor });
    world.blocks.push_back({ { 0.0f, 0.02f, -2.5f }, { 14.0f, 0.08f, 3.6f }, stonePath, BlockKind::Floor });

    // Escadaria de pedra para o Terraço Norte do Portal (degraus 100% alcançáveis)
    world.blocks.push_back({ { 0.0f, 0.20f, -5.8f }, { 4.8f, 0.40f, 1.2f }, stonePath, BlockKind::Platform });
    world.blocks.push_back({ { 0.0f, 0.50f, -6.8f }, { 4.8f, 0.60f, 1.2f }, stonePath, BlockKind::Platform });
    world.blocks.push_back({ { 0.0f, 0.85f, -7.8f }, { 4.8f, 0.70f, 1.2f }, stonePath, BlockKind::Platform });

    // Terraço Norte elevado do Portal
    world.blocks.push_back({ { 0.0f, 0.60f, -10.4f }, { 12.0f, 1.20f, 5.4f }, stoneDark, BlockKind::Platform });
    world.blocks.push_back({ { 0.0f, 1.25f, -9.6f }, { 4.4f, 0.2f, 4.4f }, { 82, 200, 230, 255 }, BlockKind::Portal });

    // Piso da Estação Oeste (Baú Permanente)
    world.blocks.push_back({ { -7.2f, 0.05f, -3.0f }, { 5.4f, 0.14f, 5.4f }, stonePath, BlockKind::Floor });
    world.blocks.push_back({ { -6.0f, 0.65f, -3.0f }, { 2.2f, 1.3f, 1.6f }, { 232, 178, 72, 255 }, BlockKind::Vault });

    // Piso da Estação Leste (Forja Arcana Roxa)
    world.blocks.push_back({ { 7.2f, 0.08f, -3.0f }, { 5.8f, 0.18f, 5.8f }, forgeStone, BlockKind::Floor });
    world.blocks.push_back({ { 6.0f, 0.85f, -3.0f }, { 2.2f, 1.7f, 2.2f }, { 138, 92, 208, 255 }, BlockKind::Solid });

    // Estação Sul-Oeste: Alquimia
    world.blocks.push_back({ { -6.0f, 0.65f, 4.5f }, { 2.0f, 1.3f, 2.0f }, { 82, 188, 128, 255 }, BlockKind::Solid });

    // Estação Sul-Leste: Boneco de Treino
    world.blocks.push_back({ { 6.0f, 0.95f, 4.5f }, { 1.0f, 1.9f, 1.0f }, { 210, 145, 95, 255 }, BlockKind::Solid });

    // Pontes de madeira e 2 Ilhotas Satélites (SW e SE, conforme arte conceitual!)
    world.blocks.push_back({ { -12.6f, -0.15f, 8.8f }, { 3.4f, 0.3f, 2.2f }, woodBridge, BlockKind::Platform });
    world.blocks.push_back({ { -16.2f, -0.45f, 10.2f }, { 5.2f, 0.9f, 5.2f }, grassHub, BlockKind::Floor });

    world.blocks.push_back({ { 12.6f, -0.15f, 8.8f }, { 3.4f, 0.3f, 2.2f }, woodBridge, BlockKind::Platform });
    world.blocks.push_back({ { 16.2f, -0.45f, 10.2f }, { 5.2f, 0.9f, 5.2f }, grassHub, BlockKind::Floor });

    return world;
}

World World::CreateSolarTower() {
    World world;
    world.arenaHalfExtent = 180.0f;
    world.blocks.reserve(96);

    const Color stoneSand{ 234, 214, 178, 255 };
    const Color goldStep{ 238, 192, 92, 255 };
    const Color sunGold{ 252, 212, 104, 255 };
    const Color pillar{ 178, 152, 122, 255 };
    const Color grassWarm{ 158, 174, 92, 255 };

    // === 1) BASE DO TEMPLO SOLAR (Ilha Central Monumental) ===
    world.blocks.push_back({ { 0.0f, -0.5f, 0.0f }, { 38.0f, 1.0f, 38.0f }, grassWarm, BlockKind::Floor });
    world.blocks.push_back({ { 0.0f, 0.05f, 0.0f }, { 30.0f, 0.14f, 30.0f }, stoneSand, BlockKind::Floor });
    world.blocks.push_back({ { 0.0f, 0.14f, 14.0f }, { 4.4f, 0.2f, 4.4f }, { 82, 200, 230, 255 }, BlockKind::Portal });

    // Núcleo da Torre Solar + Escadaria em Espiral 100% alcançável (subidas suaves de 0.85m)
    world.blocks.push_back({ { -10.5f, 0.45f,  6.0f }, { 5.0f, 0.9f, 5.0f }, goldStep, BlockKind::Platform });
    world.blocks.push_back({ { -11.0f, 1.25f,  0.5f }, { 5.0f, 0.9f, 5.0f }, goldStep, BlockKind::Platform });
    world.blocks.push_back({ {  -9.5f, 2.05f, -5.5f }, { 5.5f, 0.9f, 5.5f }, goldStep, BlockKind::Platform });
    world.blocks.push_back({ {  -3.5f, 2.85f, -10.5f }, { 6.0f, 0.9f, 5.5f }, goldStep, BlockKind::Platform });
    world.blocks.push_back({ {   3.5f, 3.65f, -10.5f }, { 6.0f, 0.9f, 5.5f }, goldStep, BlockKind::Platform });
    world.blocks.push_back({ {   9.5f, 4.45f, -5.5f }, { 5.5f, 0.9f, 5.5f }, goldStep, BlockKind::Platform });
    world.blocks.push_back({ {   9.5f, 5.25f,  0.5f }, { 5.5f, 0.9f, 5.5f }, goldStep, BlockKind::Platform });
    world.blocks.push_back({ {   5.5f, 6.05f,  4.5f }, { 5.5f, 0.9f, 5.5f }, goldStep, BlockKind::Platform });
    // Cume Dourado do Templo Solar
    world.blocks.push_back({ {   0.0f, 6.55f,  0.0f }, { 8.5f, 1.0f, 8.5f }, sunGold, BlockKind::Platform });

    // Pilares solares nos 4 cantos da base
    world.blocks.push_back({ { -13.5f, 2.5f, -13.5f }, { 2.2f, 5.0f, 2.2f }, pillar, BlockKind::Solid });
    world.blocks.push_back({ {  13.5f, 2.5f, -13.5f }, { 2.2f, 5.0f, 2.2f }, pillar, BlockKind::Solid });
    world.blocks.push_back({ { -13.5f, 2.5f,  13.5f }, { 2.2f, 5.0f, 2.2f }, pillar, BlockKind::Solid });
    world.blocks.push_back({ {  13.5f, 2.5f,  13.5f }, { 2.2f, 5.0f, 2.2f }, pillar, BlockKind::Solid });

    // === 2) ILHAS SATÉLITES OESTE & LESTE COM PONTES SOLARES CONTÍNUAS ===
    for (int i = 0; i <= 4; ++i) {
        float t = static_cast<float>(i) / 4.0f;
        world.blocks.push_back({ { -19.0f - t * 14.0f, -0.25f, 0.0f }, { 4.5f, 0.7f, 4.5f }, goldStep, BlockKind::Platform });
        world.blocks.push_back({ {  19.0f + t * 14.0f, -0.25f, 0.0f }, { 4.5f, 0.7f, 4.5f }, goldStep, BlockKind::Platform });
    }
    world.blocks.push_back({ { -42.0f, 0.0f, 0.0f }, { 22.0f, 1.0f, 22.0f }, stoneSand, BlockKind::Floor });
    world.blocks.push_back({ {  42.0f, 0.0f, 0.0f }, { 22.0f, 1.0f, 22.0f }, stoneSand, BlockKind::Floor });

    // === 3) EXPANSÃO DO ARQUIPÉLAGO SOLAR ===
    AddArchipelagoExpansion(world, stoneSand, grassWarm, goldStep, pillar, stoneSand);
    return world;
}

World World::CreateArcaneAbyss() {
    World world;
    world.arenaHalfExtent = 180.0f;
    world.blocks.reserve(96);

    const Color obsidian{ 68, 64, 88, 255 };
    const Color slateDark{ 86, 82, 112, 255 };
    const Color runeStone{ 118, 92, 178, 255 };
    const Color bridgeObs{ 98, 94, 126, 255 };

    // === 1) ILHA INICIAL OBSIDIANA (Portal Sul + Ponte Contínua para o Centro) ===
    world.blocks.push_back({ { 0.0f, -0.5f, 12.0f }, { 18.0f, 1.0f, 16.0f }, obsidian, BlockKind::Floor });
    world.blocks.push_back({ { 0.0f, 0.1f, 14.0f }, { 4.4f, 0.2f, 4.4f }, { 82, 200, 230, 255 }, BlockKind::Portal });
    // Ponte de pedra ligando Ilha Sul -> Ilha Central (100% alcançável!)
    world.blocks.push_back({ { 0.0f, -0.25f,  2.5f }, { 4.4f, 0.7f, 4.8f }, bridgeObs, BlockKind::Platform });

    // === 2) ILHA CENTRAL OBSIDIANA + ILHAS CRISTALINAS OESTE/LESTE COM PEDRAS FLUTUANTES ALCANÇÁVEIS ===
    world.blocks.push_back({ { 0.0f, 0.0f, -6.0f }, { 18.0f, 1.0f, 16.0f }, slateDark, BlockKind::Floor });

    // Pedras flutuantes alcançáveis (Oeste e Leste)
    world.blocks.push_back({ { -12.0f, 0.35f, -5.0f }, { 3.6f, 0.7f, 3.6f }, bridgeObs, BlockKind::Platform });
    world.blocks.push_back({ {  12.0f, 0.35f, -5.0f }, { 3.6f, 0.7f, 3.6f }, bridgeObs, BlockKind::Platform });
    world.blocks.push_back({ { -22.0f, 0.75f, -5.0f }, { 16.0f, 1.0f, 16.0f }, obsidian, BlockKind::Floor });
    world.blocks.push_back({ {  22.0f, 0.75f, -5.0f }, { 16.0f, 1.0f, 16.0f }, obsidian, BlockKind::Floor });

    // Ponte Norte para a Ilha de Runas Intermediária
    world.blocks.push_back({ { 0.0f, 0.65f, -16.0f }, { 4.4f, 0.7f, 4.8f }, bridgeObs, BlockKind::Platform });
    world.blocks.push_back({ { 0.0f, 1.2f, -25.0f }, { 16.0f, 1.0f, 14.0f }, runeStone, BlockKind::Floor });

    // === 3) EXPANSÃO DO ARQUIPÉLAGO ABISMAL (Santuário Norte Obsidiana + Ilhas de Cristal NW/NE) ===
    AddArchipelagoExpansion(world, obsidian, slateDark, bridgeObs, obsidian, slateDark);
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
