#include "world.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>

BoundingBox WorldBlock::GetBounds() const {
    Vector3 half = Vector3Scale(size, 0.5f);
    return BoundingBox{
        Vector3Subtract(center, half),
        Vector3Add(center, half)
    };
}

namespace {

uint32_t HashCoords(int x, int z, int salt = 0) {
    uint32_t h = static_cast<uint32_t>(x * 374761393 + z * 668265263 + salt * 1442695041);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

float HashFloat01(int x, int z, int salt = 0) {
    return static_cast<float>(HashCoords(x, z, salt) & 0xFFFFu) / 65535.0f;
}

void AddCollider(World& w, Vector3 center, Vector3 size, BlockKind kind = BlockKind::Solid) {
    w.blocks.push_back(WorldBlock{ center, size, WHITE, kind });
}

// Gera automaticamente colisores AABB 3D justos (rotacionados por yawDeg e escalados por scale)
// baseados nas medidas reais dos arquivos .gltf de cada modelo!
void AddAutoPropCollider(World& w, SceneryModelId id, Vector3 pos, float yawDeg, Vector3 scale) {
    const float sx = std::fabs(scale.x);
    const float sy = std::fabs(scale.y);
    const float sz = std::fabs(scale.z);
    const float rad = yawDeg * DEG2RAD;
    const float ca = std::fabs(std::cos(rad));
    const float sa = std::fabs(std::sin(rad));

    auto addOrientedBox = [&](float localW, float localH, float localD, float yOffset = 0.0f) {
        float worldW = localW * sx * ca + localD * sz * sa;
        float worldD = localW * sx * sa + localD * sz * ca;
        float worldH = localH * sy;
        AddCollider(w, { pos.x, pos.y + yOffset * sy + worldH * 0.5f, pos.z }, { worldW, worldH, worldD }, BlockKind::Solid);
    };

    // Arcos e Portais Vazados: 2 pilares laterais + 1 verga superior (deixa o vão central 100% livre!)
    if (id == SceneryModelId::WallArch || id == SceneryModelId::WallDoorRound) {
        Vector3 right{ std::cos(rad), 0.0f, -std::sin(rad) };
        float postOffset = 0.78f * sx;
        float postW = 0.42f * sx, postD = 0.36f * sz, totalH = 3.05f * sy;
        float rotPostW = postW * ca + postD * sa;
        float rotPostD = postW * sa + postD * ca;
        Vector3 pL = Vector3Add(pos, Vector3Scale(right, -postOffset));
        Vector3 pR = Vector3Add(pos, Vector3Scale(right,  postOffset));
        AddCollider(w, { pL.x, pos.y + totalH * 0.5f, pL.z }, { rotPostW, totalH, rotPostD }, BlockKind::Solid);
        AddCollider(w, { pR.x, pos.y + totalH * 0.5f, pR.z }, { rotPostW, totalH, rotPostD }, BlockKind::Solid);
        // Verga superior acima de 2.15m * sy
        float lintelW = 2.0f * sx * ca + postD * sa;
        float lintelD = 2.0f * sx * sa + postD * ca;
        float lintelH = 0.85f * sy;
        AddCollider(w, { pos.x, pos.y + 2.18f * sy + lintelH * 0.5f, pos.z }, { lintelW, lintelH, lintelD }, BlockKind::Solid);
        return;
    }

    switch (id) {
        // Troncos das árvores (permite caminhar livremente sob a copa colidindo firme com o tronco)
        case SceneryModelId::TreePine1:
        case SceneryModelId::TreePine3:
        case SceneryModelId::TreeCommon1:
        case SceneryModelId::TreeCommon3:
        case SceneryModelId::TreeTwisted1:
        case SceneryModelId::TreeDead1:
            addOrientedBox(0.54f, 3.40f, 0.54f); break;

        // Arquitetura, muros, cercas, colunas e pilares
        case SceneryModelId::WallStone:     addOrientedBox(2.00f, 3.12f, 0.38f); break;
        case SceneryModelId::CornerBrick:   addOrientedBox(0.52f, 3.02f, 0.56f); break;
        case SceneryModelId::Chimney:
        case SceneryModelId::Chimney2:      addOrientedBox(0.94f, 3.15f, 0.98f); break;
        case SceneryModelId::FenceWood:     addOrientedBox(2.04f, 0.82f, 0.16f); break;
        case SceneryModelId::FenceMetal:    addOrientedBox(2.00f, 1.05f, 0.16f); break;
        case SceneryModelId::BorderStone:   addOrientedBox(2.00f, 0.20f, 0.48f); break;
        case SceneryModelId::PillarDungeon: addOrientedBox(1.55f, 4.00f, 1.45f); break;
        case SceneryModelId::ColumnDungeon: addOrientedBox(0.68f, 1.40f, 0.68f); break;

        // Props físicos do Hub e Contratos (medidas exatas do glTF)
        case SceneryModelId::ChestWood:     addOrientedBox(1.26f, 0.72f, 0.76f); break;
        case SceneryModelId::ChestGold:     addOrientedBox(1.52f, 1.02f, 1.16f); break;
        case SceneryModelId::Anvil:
        case SceneryModelId::AnvilLog:      addOrientedBox(0.90f, 1.06f, 0.80f); break;
        case SceneryModelId::WeaponStand:   addOrientedBox(1.34f, 1.10f, 0.92f); break;
        case SceneryModelId::TableLarge:    addOrientedBox(2.76f, 0.82f, 1.06f); break;
        case SceneryModelId::Stool:         addOrientedBox(0.46f, 0.50f, 0.46f); break;
        case SceneryModelId::Cauldron:      addOrientedBox(0.94f, 0.82f, 0.92f); break;
        case SceneryModelId::Barrel:        addOrientedBox(0.68f, 0.90f, 0.68f); break;
        case SceneryModelId::CrateWood:     addOrientedBox(1.06f, 1.14f, 1.12f); break;
        case SceneryModelId::Dummy:         addOrientedBox(0.74f, 1.86f, 0.54f); break;
        case SceneryModelId::ShieldWood:    addOrientedBox(0.62f, 0.74f, 0.24f); break;
        case SceneryModelId::BookStand:     addOrientedBox(0.50f, 1.44f, 0.50f); break;
        default: break;
    }
}

void AddProp(World& w, SceneryModelId id, Vector3 pos, float yawDeg = 0.0f,
             Vector3 scale = { 1.0f, 1.0f, 1.0f }, Color tint = WHITE,
             Vector3 axis = { 0.0f, 1.0f, 0.0f }, float cullRad = 6.0f,
             bool generateCollider = true) {
    float maxSc = std::max({ std::fabs(scale.x), std::fabs(scale.y), std::fabs(scale.z) });
    w.scenery.push_back(SceneryInstance{ id, pos, axis, yawDeg, scale, tint, cullRad * maxSc });
    if (generateCollider) {
        AddAutoPropCollider(w, id, pos, yawDeg, scale);
    }
}

// Constrói uma ilha flutuante ou terraço elevado 100% em modelos 3D:
// - Se isElevatedTerrace == true: usa muros de contenção de pedra (WallStone) nas laterais, SEM rochas gigantes!
// - Se isElevatedTerrace == false: gera falésia rochosa estritamente ABAIXO do piso (maxWorldY <= topCenter.y - 0.08m).
void BuildFloatingIsland3D(World& w, Vector3 topCenter, int tilesX, int tilesZ,
                           SceneryModelId mainTile, Color mainTint,
                           Color grassBorderTint, Color cliffTint,
                           bool hasGrassRim, bool addVines,
                           bool isElevatedTerrace = false, float terraceHeight = 1.8f) {
    const float sizeX = tilesX * 2.0f;
    const float sizeZ = tilesZ * 2.0f;

    AddCollider(w, { topCenter.x, topCenter.y - 0.5f, topCenter.z }, { sizeX, 1.0f, sizeZ }, BlockKind::Floor);

    // Em ilhas grandes (>= 16 tiles), usa tiles 4x4m (escala 2x) para reduzir draw calls em 4x e manter 300+ FPS!
    const bool largeGrid = (tilesX >= 16 && tilesZ >= 16);
    const int step = largeGrid ? 2 : 1;
    const float tileWorld = 2.0f * step;
    const int countX = tilesX / step;
    const int countZ = tilesZ / step;
    const float startX = topCenter.x - (countX * tileWorld) * 0.5f + tileWorld * 0.5f;
    const float startZ = topCenter.z - (countZ * tileWorld) * 0.5f + tileWorld * 0.5f;

    for (int iz = 0; iz < countZ; ++iz) {
        for (int ix = 0; ix < countX; ++ix) {
            float tx = startX + ix * tileWorld;
            float tz = startZ + iz * tileWorld;
            bool isRim = (ix == 0 || ix == countX - 1 || iz == 0 || iz == countZ - 1);
            float rot = static_cast<float>((HashCoords(ix, iz, 1) % 4) * 90);
            float scXZ = static_cast<float>(step) * 1.02f;

            if (hasGrassRim && isRim) {
                AddProp(w, SceneryModelId::RockSlabSquare, { tx, topCenter.y - 0.14f, tz }, rot, { scXZ, 1.0f, scXZ }, grassBorderTint, { 0, 1, 0 }, 4.0f);
                uint32_t h = HashCoords(ix, iz, 2);
                if ((h % 3) == 0) {
                    AddProp(w, SceneryModelId::GrassShort, { tx + (HashFloat01(ix, iz, 3) - 0.5f) * 1.1f, topCenter.y, tz + (HashFloat01(ix, iz, 4) - 0.5f) * 1.1f },
                            HashFloat01(ix, iz, 5) * 360.0f, { 1.1f, 1.1f, 1.1f }, WHITE, { 0, 1, 0 }, 2.2f);
                } else if ((h % 7) == 0) {
                    AddProp(w, SceneryModelId::FlowerGroup, { tx, topCenter.y, tz },
                            HashFloat01(ix, iz, 6) * 360.0f, { 1.0f, 1.0f, 1.0f }, WHITE, { 0, 1, 0 }, 2.2f);
                }
            } else {
                AddProp(w, mainTile, { tx, topCenter.y, tz }, rot, { scXZ, 1.0f, scXZ }, mainTint, { 0, 1, 0 }, 4.0f);
            }
        }
    }

    if (isElevatedTerrace) {
        // Muros de contenção 3D limpos ao redor do terraço elevado (sem nenhuma rocha invadindo o piso!)
        float wallScaleY = std::max(0.35f, terraceHeight / 3.12f);
        float wallY = topCenter.y - terraceHeight;
        int segX = std::max(1, tilesX / 2);
        int segZ = std::max(1, tilesZ / 2);
        for (int i = 0; i < segX; ++i) {
            float wx = topCenter.x - sizeX * 0.5f + 2.0f + i * 4.0f;
            if (wx > topCenter.x + sizeX * 0.5f - 1.0f) break;
            AddProp(w, SceneryModelId::WallStone, { wx, wallY, topCenter.z - sizeZ * 0.5f }, 0.0f,   { 2.0f, wallScaleY, 1.2f }, mainTint, { 0, 1, 0 }, 8.0f);
            AddProp(w, SceneryModelId::WallStone, { wx, wallY, topCenter.z + sizeZ * 0.5f }, 180.0f, { 2.0f, wallScaleY, 1.2f }, mainTint, { 0, 1, 0 }, 8.0f);
        }
        for (int i = 0; i < segZ; ++i) {
            float wz = topCenter.z - sizeZ * 0.5f + 2.0f + i * 4.0f;
            if (wz > topCenter.z + sizeZ * 0.5f - 1.0f) break;
            AddProp(w, SceneryModelId::WallStone, { topCenter.x - sizeX * 0.5f, wallY, wz }, 90.0f,  { 2.0f, wallScaleY, 1.2f }, mainTint, { 0, 1, 0 }, 8.0f);
            AddProp(w, SceneryModelId::WallStone, { topCenter.x + sizeX * 0.5f, wallY, wz }, -90.0f, { 2.0f, wallScaleY, 1.2f }, mainTint, { 0, 1, 0 }, 8.0f);
        }
        return;
    }

    // Falésia rochosa inferior: Rock_Medium_1/2/3 tem max.y local = +2.00m.
    // Posicionando em pos.y = topCenter.y - 2.06f * scaleY - drop, o topo da rocha fica SEMPRE abaixo de topCenter.y!
    const float rx = sizeX * 0.44f;
    const float rz = sizeZ * 0.44f;
    const float avgR = (rx + rz) * 0.5f;

    // Anel superior da borda inferior (10 a 14 rochas bem espaçadas)
    const int ring0Count = std::clamp(static_cast<int>(avgR * 0.75f), 8, 14);
    const float scXZ0 = std::clamp(avgR * 0.16f, 0.9f, 3.2f);
    const float scY0  = std::clamp(avgR * 0.11f, 0.8f, 2.0f);
    const float y0    = topCenter.y - 2.08f * scY0;

    for (int i = 0; i < ring0Count; ++i) {
        float ang = (static_cast<float>(i) / static_cast<float>(ring0Count)) * 6.2831853f;
        float bx = topCenter.x + std::cos(ang) * rx;
        float bz = topCenter.z + std::sin(ang) * rz;
        SceneryModelId rockId = (i % 3 == 0) ? SceneryModelId::Rock1
                              : ((i % 3 == 1) ? SceneryModelId::Rock2 : SceneryModelId::Rock3);
        float yaw = ang * RAD2DEG + 90.0f;
        AddProp(w, rockId, { bx, y0, bz }, yaw, { scXZ0, scY0, scXZ0 }, cliffTint, { 0.0f, 1.0f, 0.0f }, 16.0f);

        if (addVines && (i % 3 == 0)) {
            AddProp(w, SceneryModelId::Vine1, { topCenter.x + std::cos(ang) * (rx * 1.08f), topCenter.y - 1.1f, topCenter.z + std::sin(ang) * (rz * 1.08f) },
                    yaw, { 1.2f, 1.5f, 1.2f }, WHITE, { 0, 1, 0 }, 5.0f);
        }
    }

    // Anel intermediário afunilado (6 rochas estritamente mais baixas)
    const int ring1Count = 6;
    const float scXZ1 = scXZ0 * 0.85f;
    const float scY1  = scY0 * 1.05f;
    const float y1    = y0 - 1.65f * scY1;
    for (int i = 0; i < ring1Count; ++i) {
        float ang = (static_cast<float>(i) / static_cast<float>(ring1Count)) * 6.2831853f + 0.5f;
        float bx = topCenter.x + std::cos(ang) * (rx * 0.52f);
        float bz = topCenter.z + std::sin(ang) * (rz * 0.52f);
        AddProp(w, (i % 2 == 0) ? SceneryModelId::Rock2 : SceneryModelId::Rock3,
                { bx, y1, bz }, ang * RAD2DEG, { scXZ1, scY1, scXZ1 }, cliffTint, { 0.0f, 1.0f, 0.0f }, 16.0f);
    }

    // Ponta inferior central (invertida 180° em X para apontar para baixo, bem abaixo da ilha!)
    const float tipSc = std::clamp(avgR * 0.16f, 0.9f, 2.6f);
    AddProp(w, SceneryModelId::Rock3,
            { topCenter.x, y1 - 0.4f, topCenter.z },
            180.0f, { tipSc, tipSc * 1.35f, tipSc }, cliffTint, { 1.0f, 0.0f, 0.0f }, 18.0f);
}

void BuildBridge3D(World& w, Vector3 from, Vector3 to, bool wooden, Color deckTint, Color cliffTint, bool addTorches) {
    Vector3 diff = Vector3Subtract(to, from);
    float horizLen = std::sqrt(diff.x * diff.x + diff.z * diff.z);
    int steps = std::max(2, static_cast<int>(std::ceil(horizLen / 2.0f)));
    float yawDeg = std::atan2(diff.x, diff.z) * RAD2DEG;
    Vector3 perp{ -diff.z / std::max(0.01f, horizLen), 0.0f, diff.x / std::max(0.01f, horizLen) };

    for (int i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps);
        Vector3 p = Vector3Lerp(from, to, t);

        AddCollider(w, { p.x, p.y - 0.35f, p.z }, { 4.2f, 0.7f, 4.2f }, BlockKind::Platform);

        SceneryModelId deckTile = wooden ? SceneryModelId::FloorWood : SceneryModelId::FloorStone;
        Vector3 leftTile = Vector3Add(p, Vector3Scale(perp, -0.95f));
        Vector3 rightTile = Vector3Add(p, Vector3Scale(perp, 0.95f));
        AddProp(w, deckTile, leftTile, yawDeg, { 1.02f, 1.0f, 1.05f }, deckTint, { 0, 1, 0 }, 5.0f);
        AddProp(w, deckTile, rightTile, yawDeg, { 1.02f, 1.0f, 1.05f }, deckTint, { 0, 1, 0 }, 5.0f);

        Vector3 railL = Vector3Add(p, Vector3Scale(perp, -1.95f));
        Vector3 railR = Vector3Add(p, Vector3Scale(perp,  1.95f));
        if (wooden) {
            AddProp(w, SceneryModelId::FenceWood, railL, yawDeg + 90.0f, { 1.0f, 0.9f, 1.0f }, WHITE, { 0, 1, 0 }, 4.5f);
            AddProp(w, SceneryModelId::FenceWood, railR, yawDeg + 90.0f, { 1.0f, 0.9f, 1.0f }, WHITE, { 0, 1, 0 }, 4.5f);
        } else {
            AddProp(w, SceneryModelId::BorderStone, railL, yawDeg + 90.0f, { 1.0f, 1.1f, 1.2f }, deckTint, { 0, 1, 0 }, 4.5f);
            AddProp(w, SceneryModelId::BorderStone, railR, yawDeg + 90.0f, { 1.0f, 1.1f, 1.2f }, deckTint, { 0, 1, 0 }, 4.5f);
        }

        if (!wooden && (i % 4 == 2)) {
            // Suporte rochoso estritamente abaixo da ponte (max.y local = 1.85 -> p.y - 2.15f fica 0.30m abaixo do piso!)
            AddProp(w, SceneryModelId::Rock2, { p.x, p.y - 2.15f, p.z }, yawDeg, { 0.95f, 0.95f, 0.95f }, cliffTint, { 0, 1, 0 }, 8.0f);
            if (addTorches) {
                AddProp(w, SceneryModelId::TorchLit, { railL.x, p.y + 0.35f, railL.z }, yawDeg, { 0.9f, 0.9f, 0.9f }, WHITE, { 0, 1, 0 }, 5.0f);
                AddProp(w, SceneryModelId::TorchLit, { railR.x, p.y + 0.35f, railR.z }, yawDeg, { 0.9f, 0.9f, 0.9f }, WHITE, { 0, 1, 0 }, 5.0f);
            }
        }
    }
}

void BuildStaircase3D(World& w, Vector3 bottomPos, Vector3 topPos, float widthTiles, Color tint) {
    Vector3 diff = Vector3Subtract(topPos, bottomPos);
    float yawDeg = std::atan2(diff.x, diff.z) * RAD2DEG;
    int physSteps = 6;
    for (int s = 0; s <= physSteps; ++s) {
        float t = static_cast<float>(s) / static_cast<float>(physSteps);
        Vector3 sp = Vector3Lerp(bottomPos, topPos, t);
        AddCollider(w, { sp.x, sp.y - 0.25f, sp.z }, { widthTiles * 2.0f, 0.5f, 1.6f }, BlockKind::Platform);
    }

    float horizLen = std::sqrt(diff.x * diff.x + diff.z * diff.z);
    float scaleZ = std::max(0.8f, horizLen / 2.0f);
    float scaleY = std::max(0.5f, diff.y / 1.0f);
    Vector3 mid{ (bottomPos.x + topPos.x) * 0.5f, bottomPos.y, (bottomPos.z + topPos.z) * 0.5f };
    AddProp(w, SceneryModelId::StairsStone, mid, yawDeg + 180.0f, { widthTiles, scaleY, scaleZ }, tint, { 0, 1, 0 }, 7.0f);
}

void BuildPortalShrine3D(World& w, Vector3 pos, float yawDeg, Color stoneTint, bool withBanners = true) {
    AddCollider(w, { pos.x, pos.y + 0.1f, pos.z }, { 4.4f, 0.2f, 4.4f }, BlockKind::Portal);

    AddProp(w, SceneryModelId::RockSlabRound, { pos.x, pos.y + 0.02f, pos.z }, yawDeg, { 2.2f, 1.2f, 2.2f }, stoneTint, { 0, 1, 0 }, 8.0f);
    AddProp(w, SceneryModelId::RockSlabRound, { pos.x, pos.y + 0.14f, pos.z }, yawDeg + 45.0f, { 1.55f, 1.2f, 1.55f }, Color{ 165, 228, 255, 255 }, { 0, 1, 0 }, 7.0f);

    float rad = yawDeg * DEG2RAD;
    Vector3 right{ std::cos(rad), 0.0f, -std::sin(rad) };
    Vector3 fwd{ std::sin(rad), 0.0f, std::cos(rad) };

    Vector3 colL = Vector3Add(pos, Vector3Scale(right, -1.85f));
    Vector3 colR = Vector3Add(pos, Vector3Scale(right,  1.85f));
    AddProp(w, SceneryModelId::ColumnDungeon, colL, yawDeg, { 1.0f, 2.25f, 1.0f }, stoneTint, { 0, 1, 0 }, 9.0f);
    AddProp(w, SceneryModelId::ColumnDungeon, colR, yawDeg, { 1.0f, 2.25f, 1.0f }, stoneTint, { 0, 1, 0 }, 9.0f);
    AddProp(w, SceneryModelId::WallArch, pos, yawDeg, { 1.85f, 1.35f, 3.2f }, stoneTint, { 0, 1, 0 }, 10.0f);

    Vector3 torchL = Vector3Add(colL, Vector3Add(Vector3Scale(fwd, 0.9f), { 0.0f, 1.15f, 0.0f }));
    Vector3 torchR = Vector3Add(colR, Vector3Add(Vector3Scale(fwd, 0.9f), { 0.0f, 1.15f, 0.0f }));
    AddProp(w, SceneryModelId::TorchLit, torchL, yawDeg, { 1.15f, 1.15f, 1.15f }, WHITE, { 0, 1, 0 }, 6.0f);
    AddProp(w, SceneryModelId::TorchLit, torchR, yawDeg, { 1.15f, 1.15f, 1.15f }, WHITE, { 0, 1, 0 }, 6.0f);

    if (withBanners) {
        Vector3 banL = Vector3Add(pos, Vector3Scale(right, -3.5f));
        Vector3 banR = Vector3Add(pos, Vector3Scale(right,  3.5f));
        AddProp(w, SceneryModelId::Banner1, banL, yawDeg, { 1.15f, 1.15f, 1.15f }, WHITE, { 0, 1, 0 }, 7.0f);
        AddProp(w, SceneryModelId::Banner1, banR, yawDeg, { 1.15f, 1.15f, 1.15f }, WHITE, { 0, 1, 0 }, 7.0f);
    }
}

// Aglomerado compacto de cristais decorativos nas bordas (com colisor físico ajustado!)
void BuildCrystalCluster3D(World& w, Vector3 pos, float scale, Color crystalTint) {
    float s = scale * 0.65f;
    AddCollider(w, { pos.x, pos.y + 0.9f * s, pos.z }, { 0.85f * s, 1.8f * s, 0.85f * s }, BlockKind::Solid);
    AddProp(w, SceneryModelId::Rock3, pos, 15.0f, { 0.24f * s, 0.95f * s, 0.24f * s }, crystalTint, { 0.0f, 1.0f, 0.0f }, 7.0f, false);
    AddProp(w, SceneryModelId::Rock3, { pos.x + 0.42f * s, pos.y - 0.1f, pos.z + 0.28f * s }, 125.0f,
            { 0.18f * s, 0.70f * s, 0.18f * s }, crystalTint, { 0.0f, 1.0f, 0.0f }, 6.0f, false);
    AddProp(w, SceneryModelId::Rock3, { pos.x - 0.38f * s, pos.y - 0.12f, pos.z - 0.24f * s }, 240.0f,
            { 0.16f * s, 0.60f * s, 0.16f * s }, crystalTint, { 0.0f, 1.0f, 0.0f }, 6.0f, false);
}

void BuildColonnade3D(World& w, Vector3 center, float yawDeg, Color stoneTint, bool withRoof) {
    float rad = yawDeg * DEG2RAD;
    Vector3 right{ std::cos(rad), 0.0f, -std::sin(rad) };
    Vector3 fwd{ std::sin(rad), 0.0f, std::cos(rad) };
    for (int ix = -1; ix <= 1; ix += 2) {
        for (int iz = -1; iz <= 1; ++iz) {
            Vector3 cp = Vector3Add(center, Vector3Add(Vector3Scale(right, ix * 2.4f), Vector3Scale(fwd, iz * 2.4f)));
            // column.gltf tem 1.40m nativo -> scale.y = 2.54f faz encostar exatamente no teto em y + 3.55m!
            AddProp(w, SceneryModelId::ColumnDungeon, cp, yawDeg, { 0.95f, 2.54f, 0.95f }, stoneTint, { 0, 1, 0 }, 8.0f);
        }
    }
    if (withRoof) {
        AddProp(w, SceneryModelId::RoofTiles4x4, { center.x, center.y + 3.55f, center.z }, yawDeg, { 0.95f, 0.45f, 0.95f }, stoneTint, { 0, 1, 0 }, 10.0f);
    }
}

} // namespace

// ============================================================================
// 1. ESCONDERIJO (HUB) — Fiel à Arte Conceitual 1
// ============================================================================
World World::CreateHubIsland() {
    World world;
    world.arenaHalfExtent = 26.0f;
    world.blocks.reserve(48);
    world.scenery.reserve(420);

    const Color stoneCobble{ 230, 228, 222, 255 };
    const Color grassMoss{ 132, 188, 104, 255 };
    const Color cliffBrown{ 156, 142, 128, 255 };
    const Color forgeViolet{ 188, 158, 225, 255 };
    const Color goldStone{ 245, 214, 152, 255 };

    // Ilha principal flutuante (24m x 22m)
    BuildFloatingIsland3D(world, { 0.0f, 0.0f, 0.0f }, 12, 11,
                          SceneryModelId::RockSlabSquare, grassMoss, grassMoss, cliffBrown, true, true, false);

    // Praça central e caminhos em cruz de pedra
    for (int iz = -4; iz <= 3; ++iz) {
        for (int ix = -1; ix <= 1; ++ix) {
            AddProp(world, SceneryModelId::FloorStone, { ix * 2.0f, 0.06f, iz * 2.0f }, 0.0f, { 1.02f, 1.0f, 1.02f }, stoneCobble);
        }
    }
    for (int ix = -4; ix <= 4; ++ix) {
        AddProp(world, SceneryModelId::FloorStone, { ix * 2.0f, 0.06f, -3.0f }, 90.0f, { 1.02f, 1.0f, 1.02f }, stoneCobble);
        AddProp(world, SceneryModelId::FloorStone, { ix * 2.0f, 0.06f, -1.0f }, 90.0f, { 1.02f, 1.0f, 1.02f }, stoneCobble);
    }

    // Terraço Norte Elevado do Portal (isElevatedTerrace = true -> muros limpos, zero pedras no caminho!)
    BuildFloatingIsland3D(world, { 0.0f, 1.25f, -10.5f }, 7, 4,
                          SceneryModelId::FloorStone, stoneCobble, grassMoss, cliffBrown, false, false, true, 1.25f);
    BuildStaircase3D(world, { 0.0f, 0.05f, -5.2f }, { 0.0f, 1.25f, -7.2f }, 1.6f, stoneCobble);
    BuildPortalShrine3D(world, { 0.0f, 1.26f, -10.2f }, 0.0f, stoneCobble, true);
    AddProp(world, SceneryModelId::FenceWood, { -4.8f, 1.26f, -8.2f }, 0.0f);
    AddProp(world, SceneryModelId::FenceWood, {  4.8f, 1.26f, -8.2f }, 0.0f);

    // Estação Oeste: Cofre do Tesouro
    AddCollider(world, { -6.0f, 0.65f, -3.0f }, { 2.2f, 1.3f, 1.6f }, BlockKind::Vault);
    for (int ix = -4; ix <= -3; ++ix) {
        for (int iz = -2; iz <= -1; ++iz) {
            AddProp(world, SceneryModelId::FloorBrick, { ix * 2.0f - 1.0f, 0.08f, iz * 2.0f }, 0.0f, { 1.02f, 1.0f, 1.02f }, goldStone);
        }
    }
    AddProp(world, SceneryModelId::WallArch,  { -7.6f, 0.08f, -3.0f }, 90.0f, { 1.35f, 1.05f, 2.4f }, goldStone, { 0, 1, 0 }, 9.0f);
    AddProp(world, SceneryModelId::ChestGold, { -6.0f, 0.08f, -3.0f }, 65.0f, { 1.18f, 1.18f, 1.18f }, WHITE, { 0, 1, 0 }, 6.0f);
    AddProp(world, SceneryModelId::ChestWood, { -7.4f, 0.08f, -1.0f }, 35.0f, { 1.0f, 1.0f, 1.0f }, goldStone, { 0, 1, 0 }, 6.0f);
    AddProp(world, SceneryModelId::CoinPile,  { -5.4f, 0.09f, -2.0f }, 0.0f,  { 2.6f, 2.6f, 2.6f }, GOLD, { 0, 1, 0 }, 4.0f);
    AddProp(world, SceneryModelId::Chalice,   { -6.5f, 0.09f, -1.6f }, 20.0f, { 1.5f, 1.5f, 1.5f }, GOLD, { 0, 1, 0 }, 4.0f);
    AddProp(world, SceneryModelId::Bag,       { -8.2f, 0.09f, -1.2f }, 15.0f, { 1.3f, 1.3f, 1.3f }, WHITE, { 0, 1, 0 }, 4.0f);
    AddProp(world, SceneryModelId::CrateWood, { -8.8f, 0.08f, -4.4f }, 12.0f, { 1.15f, 1.15f, 1.15f }, WHITE, { 0, 1, 0 }, 5.0f);
    AddProp(world, SceneryModelId::CrateWood, { -8.7f, 1.05f, -4.5f }, 42.0f, { 0.95f, 0.95f, 0.95f }, WHITE, { 0, 1, 0 }, 5.0f);
    AddProp(world, SceneryModelId::Barrel,    { -7.5f, 0.08f, -5.0f }, 20.0f, { 1.1f, 1.1f, 1.1f }, WHITE, { 0, 1, 0 }, 5.0f);

    // Estação Leste: Forja Arcana Roxa (colisores gerados automaticamente pelas malhas 3D de AnvilLog, Chimney, WeaponStand, Barrel!)
    for (int ix = 2; ix <= 4; ++ix) {
        for (int iz = -2; iz <= -1; ++iz) {
            AddProp(world, SceneryModelId::RockSlabSquare, { ix * 2.0f + 0.5f, 0.10f, iz * 2.0f }, 0.0f, { 1.04f, 1.25f, 1.04f }, forgeViolet);
        }
    }
    AddProp(world, SceneryModelId::Chimney,     { 8.2f, 0.16f, -3.2f }, -90.0f, { 1.55f, 1.25f, 1.55f }, forgeViolet, { 0, 1, 0 }, 9.0f);
    AddProp(world, SceneryModelId::AnvilLog,    { 6.0f, 0.16f, -3.0f }, 180.0f, { 1.25f, 1.25f, 1.25f }, forgeViolet, { 0, 1, 0 }, 6.0f);
    AddProp(world, SceneryModelId::WeaponStand, { 6.4f, 0.16f, -5.0f }, -25.0f, { 1.2f, 1.2f, 1.2f }, WHITE, { 0, 1, 0 }, 6.0f);
    AddProp(world, SceneryModelId::Barrel,      { 8.4f, 0.16f, -1.4f }, 10.0f,  { 1.05f, 1.05f, 1.05f }, WHITE, { 0, 1, 0 }, 5.0f);
    BuildCrystalCluster3D(world, { 9.8f, 0.15f, -1.2f }, 1.0f, Color{ 215, 95, 255, 255 });

    // Estação Sul-Oeste: Tenda de Alquimia (colisores exatos em TableLarge, Cauldron, Stool!)
    AddProp(world, SceneryModelId::StallTent,  { -6.0f, 0.04f, 4.5f }, 155.0f, { 1.25f, 1.15f, 1.25f }, WHITE, { 0, 1, 0 }, 8.0f);
    AddProp(world, SceneryModelId::TableLarge, { -6.0f, 0.04f, 4.5f }, 155.0f, { 0.85f, 0.95f, 0.85f }, WHITE, { 0, 1, 0 }, 6.0f);
    AddProp(world, SceneryModelId::Potion1,    { -5.7f, 0.82f, 4.4f }, 0.0f,   { 1.6f, 1.6f, 1.6f }, Color{ 110, 255, 145, 255 }, { 0, 1, 0 }, 4.0f);
    AddProp(world, SceneryModelId::Potion2,    { -6.2f, 0.82f, 4.6f }, 40.0f,  { 1.6f, 1.6f, 1.6f }, Color{ 110, 225, 255, 255 }, { 0, 1, 0 }, 4.0f);
    AddProp(world, SceneryModelId::Cauldron,   { -4.3f, 0.04f, 5.2f }, 0.0f,   { 1.05f, 1.05f, 1.05f }, WHITE, { 0, 1, 0 }, 5.0f);
    AddProp(world, SceneryModelId::Stool,      { -5.4f, 0.04f, 5.6f }, 25.0f,  { 1.1f, 1.1f, 1.1f }, WHITE, { 0, 1, 0 }, 4.0f);

    // Estação Sul-Leste: Pátio de Treino (colisores exatos em Dummy, ShieldWood, BookStand!)
    AddProp(world, SceneryModelId::Dummy,      { 6.0f, 0.04f, 4.5f }, -135.0f, { 1.2f, 1.2f, 1.2f }, WHITE, { 0, 1, 0 }, 6.0f);
    AddProp(world, SceneryModelId::ShieldWood, { 7.6f, 0.55f, 5.4f }, -120.0f, { 1.35f, 1.35f, 1.35f }, WHITE, { 0, 1, 0 }, 5.0f);
    AddProp(world, SceneryModelId::BookStand,  { 3.8f, 0.04f, 4.8f }, -90.0f,  { 1.1f, 1.1f, 1.1f }, WHITE, { 0, 1, 0 }, 5.0f);

    // Cercas, pinheiros e arbustos floridos nas bordas
    AddProp(world, SceneryModelId::FenceWood,   { -8.5f, 0.04f,  8.5f }, 25.0f);
    AddProp(world, SceneryModelId::FenceWood,   {  8.5f, 0.04f,  8.5f }, -25.0f);
    AddProp(world, SceneryModelId::TreePine1,   { -10.2f, 0.0f, -7.2f }, 20.0f,  { 0.85f, 0.85f, 0.85f }, WHITE, { 0, 1, 0 }, 14.0f);
    AddProp(world, SceneryModelId::TreePine3,   { -10.8f, 0.0f, -4.2f }, 75.0f,  { 0.78f, 0.78f, 0.78f }, WHITE, { 0, 1, 0 }, 14.0f);
    AddProp(world, SceneryModelId::TreeCommon1, {  -7.8f, 0.0f, -8.4f }, 40.0f,  { 0.75f, 0.75f, 0.75f }, WHITE, { 0, 1, 0 }, 14.0f);
    AddProp(world, SceneryModelId::TreePine1,   {  10.2f, 0.0f, -7.6f }, 110.0f, { 0.88f, 0.88f, 0.88f }, WHITE, { 0, 1, 0 }, 14.0f);
    AddProp(world, SceneryModelId::BushFlowers, {  -3.2f, 0.04f, -6.2f }, 0.0f,  { 1.15f, 1.15f, 1.15f });
    AddProp(world, SceneryModelId::BushFlowers, {   3.2f, 0.04f, -6.2f }, 60.0f, { 1.15f, 1.15f, 1.15f });

    // 2 Ilhotas Satélites (SW e SE)
    BuildBridge3D(world, { -10.5f, 0.0f, 7.8f }, { -15.0f, -0.35f, 10.5f }, true, WHITE, cliffBrown, false);
    BuildFloatingIsland3D(world, { -17.8f, -0.35f, 12.0f }, 3, 3,
                          SceneryModelId::RockSlabSquare, grassMoss, grassMoss, cliffBrown, true, false, false);
    AddProp(world, SceneryModelId::TreePine1, { -18.4f, -0.35f, 12.6f }, 35.0f, { 0.78f, 0.78f, 0.78f }, WHITE, { 0, 1, 0 }, 14.0f);

    BuildBridge3D(world, { 10.5f, 0.0f, 7.8f }, { 15.0f, -0.35f, 10.5f }, true, WHITE, cliffBrown, false);
    BuildFloatingIsland3D(world, { 17.8f, -0.35f, 12.0f }, 3, 3,
                          SceneryModelId::RockSlabSquare, grassMoss, grassMoss, cliffBrown, true, false, false);
    AddProp(world, SceneryModelId::TreePine1, { 18.4f, -0.35f, 12.6f }, -40.0f, { 0.78f, 0.78f, 0.78f }, WHITE, { 0, 1, 0 }, 14.0f);

    return world;
}

static void BuildArchipelagoOuterZones3D(World& world, SceneryModelId mainTile,
                                         Color stoneTint, Color grassTint, Color cliffTint,
                                         SceneryModelId treeKind, Color treeTint,
                                         bool addBridgeTorches, bool addAbyssCrystals, Color crystalA, Color crystalB) {
    world.arenaHalfExtent = 180.0f;

    // 1) Santuário Norte do Guardião (Mini-Boss) em z = -108
    BuildBridge3D(world, { 0.0f, 0.0f, -22.0f }, { 0.0f, 1.5f, -86.0f }, false, stoneTint, cliffTint, addBridgeTorches);
    BuildFloatingIsland3D(world, { 0.0f, 1.5f, -108.0f }, 24, 22,
                          mainTile, stoneTint, grassTint, cliffTint, !addAbyssCrystals, !addAbyssCrystals, false);
    for (int i = 0; i < 10; ++i) {
        float ang = (static_cast<float>(i) / 10.0f) * 6.2831853f;
        float px = std::cos(ang) * 18.5f;
        float pz = -108.0f + std::sin(ang) * 17.5f;
        AddProp(world, SceneryModelId::PillarDungeon, { px, 1.5f, pz }, ang * RAD2DEG,
                { 1.15f, addAbyssCrystals ? 1.55f : 1.35f, 1.15f }, addAbyssCrystals ? cliffTint : stoneTint, { 0, 1, 0 }, 12.0f);
        if (!addAbyssCrystals && i % 2 == 0) {
            AddProp(world, SceneryModelId::Banner1, { px * 0.92f, 1.5f, -108.0f + (pz + 108.0f) * 0.92f }, ang * RAD2DEG + 90.0f, { 1.2f, 1.2f, 1.2f }, WHITE, { 0, 1, 0 }, 8.0f);
        }
    }
    if (addAbyssCrystals) {
        BuildCrystalCluster3D(world, { -15.0f, 1.5f, -118.0f }, 1.6f, crystalA);
        BuildCrystalCluster3D(world, {  15.0f, 1.5f, -118.0f }, 1.6f, crystalB);
    }

    // 2) Ilha Oeste Distante + Terraço Elevado de Ruínas (isElevatedTerrace = true!)
    BuildBridge3D(world, { -52.0f, 0.25f, -2.0f }, { -86.0f, 0.5f, -20.0f }, false, stoneTint, cliffTint, addBridgeTorches);
    BuildFloatingIsland3D(world, { -108.0f, 0.5f, -24.0f }, 22, 24,
                          mainTile, stoneTint, grassTint, cliffTint, true, true, false);
    BuildStaircase3D(world, { -102.0f, 0.5f, -24.0f }, { -108.0f, 1.7f, -24.0f }, 1.5f, stoneTint);
    BuildFloatingIsland3D(world, { -113.0f, 1.7f, -24.0f }, 6, 8, mainTile, stoneTint, grassTint, cliffTint, false, false, true, 1.2f);
    AddProp(world, SceneryModelId::WallArch, { -115.0f, 1.7f, -27.0f }, 90.0f, { 1.4f, 1.2f, 2.0f }, stoneTint, { 0, 1, 0 }, 10.0f);
    AddProp(world, SceneryModelId::WallArch, { -115.0f, 1.7f, -21.0f }, 90.0f, { 1.4f, 1.2f, 2.0f }, stoneTint, { 0, 1, 0 }, 10.0f);
    AddProp(world, treeKind, { -118.0f, 0.5f, -38.0f }, 25.0f, { 0.95f, 0.95f, 0.95f }, treeTint, { 0, 1, 0 }, 16.0f);
    AddProp(world, treeKind, {  -96.0f, 0.5f, -38.0f }, 140.0f, { 0.88f, 0.88f, 0.88f }, treeTint, { 0, 1, 0 }, 16.0f);
    BuildPortalShrine3D(world, { -122.0f, 0.52f, -6.0f }, 90.0f, Color{ 245, 165, 95, 255 }, false);

    // 3) Ilha Leste Distante + Colunatas & Portal Relâmpago
    BuildBridge3D(world, { 52.0f, 0.25f, -2.0f }, { 86.0f, 0.8f, -20.0f }, false, stoneTint, cliffTint, addBridgeTorches);
    BuildFloatingIsland3D(world, { 108.0f, 0.8f, -24.0f }, 22, 24,
                          mainTile, stoneTint, grassTint, cliffTint, true, true, false);
    BuildColonnade3D(world, { 102.0f, 0.8f, -32.0f }, 0.0f, stoneTint, true);
    BuildColonnade3D(world, { 114.0f, 0.8f, -32.0f }, 0.0f, stoneTint, true);
    AddProp(world, treeKind, { 118.0f, 0.8f, -40.0f }, -50.0f, { 0.95f, 0.95f, 0.95f }, treeTint, { 0, 1, 0 }, 16.0f);
    BuildPortalShrine3D(world, { 122.0f, 0.82f, -6.0f }, -90.0f, GOLD, false);

    // 4) Postos Avançados Sul-Oeste & Sul-Leste
    BuildBridge3D(world, { -18.0f, 0.0f, 22.0f }, { -68.0f, 0.0f, 68.0f }, false, stoneTint, cliffTint, addBridgeTorches);
    BuildFloatingIsland3D(world, { -84.0f, 0.0f, 84.0f }, 18, 18,
                          mainTile, stoneTint, grassTint, cliffTint, true, false, false);
    AddProp(world, SceneryModelId::WallArch, { -84.0f, 0.0f, 84.0f }, 45.0f, { 1.5f, 1.2f, 2.0f }, stoneTint, { 0, 1, 0 }, 10.0f);
    AddProp(world, treeKind, { -94.0f, 0.0f, 92.0f }, 30.0f, { 0.9f, 0.9f, 0.9f }, treeTint, { 0, 1, 0 }, 16.0f);

    BuildBridge3D(world, { 18.0f, 0.0f, 22.0f }, { 68.0f, 0.5f, 68.0f }, false, stoneTint, cliffTint, addBridgeTorches);
    BuildFloatingIsland3D(world, { 84.0f, 0.5f, 84.0f }, 18, 18,
                          mainTile, stoneTint, grassTint, cliffTint, true, false, false);
    BuildColonnade3D(world, { 84.0f, 0.5f, 84.0f }, 45.0f, stoneTint, true);
    AddProp(world, treeKind, { 94.0f, 0.5f, 92.0f }, -60.0f, { 0.9f, 0.9f, 0.9f }, treeTint, { 0, 1, 0 }, 16.0f);

    // 5) 2 Ilhas do Tesouro Isoladas (NW e NE)
    BuildFloatingIsland3D(world, { -105.0f, 3.0f, -108.0f }, 12, 12,
                          mainTile, stoneTint, grassTint, cliffTint, true, false, false);
    AddProp(world, SceneryModelId::WallArch, { -105.0f, 3.0f, -112.0f }, 0.0f, { 1.5f, 1.25f, 2.2f }, stoneTint, { 0, 1, 0 }, 10.0f);
    AddProp(world, treeKind, { -111.0f, 3.0f, -113.0f }, 20.0f, { 0.9f, 0.9f, 0.9f }, treeTint, { 0, 1, 0 }, 16.0f);
    if (addAbyssCrystals) BuildCrystalCluster3D(world, { -111.0f, 3.0f, -103.0f }, 1.5f, crystalA);

    BuildFloatingIsland3D(world, { 105.0f, 3.0f, -108.0f }, 12, 12,
                          mainTile, stoneTint, grassTint, cliffTint, true, false, false);
    AddProp(world, SceneryModelId::WallArch, { 105.0f, 3.0f, -112.0f }, 0.0f, { 1.5f, 1.25f, 2.2f }, stoneTint, { 0, 1, 0 }, 10.0f);
    AddProp(world, treeKind, { 111.0f, 3.0f, -113.0f }, -45.0f, { 0.9f, 0.9f, 0.9f }, treeTint, { 0, 1, 0 }, 16.0f);
    if (addAbyssCrystals) BuildCrystalCluster3D(world, { 111.0f, 3.0f, -103.0f }, 1.5f, crystalB);
}

// ============================================================================
// 2. CONTRATO 1: RUÍNAS DO VENTO — Fiel à Arte Conceitual 2
// ============================================================================
World World::CreateTestArena() {
    World world;
    world.blocks.reserve(240);
    world.scenery.reserve(1400);

    const Color stonePale{ 232, 226, 212, 255 };
    const Color grassFresh{ 132, 188, 102, 255 };
    const Color cliffEarth{ 152, 138, 122, 255 };

    BuildFloatingIsland3D(world, { 0.0f, 0.0f, 0.0f }, 22, 22,
                          SceneryModelId::FloorStone, stonePale, grassFresh, cliffEarth, true, true, false);
    BuildPortalShrine3D(world, { 0.0f, 0.02f, 14.0f }, 180.0f, stonePale, true);

    for (int i = -3; i <= 3; ++i) {
        if (i == 0) continue;
        AddProp(world, SceneryModelId::WallStone, { i * 4.0f, 0.0f, -16.0f }, 0.0f, { 1.8f, 1.0f, 1.5f }, stonePale, { 0, 1, 0 }, 9.0f);
    }
    AddProp(world, SceneryModelId::WallDoorRound, { -18.0f, 0.0f, 0.0f }, 90.0f, { 1.6f, 1.15f, 1.8f }, stonePale, { 0, 1, 0 }, 10.0f);
    AddProp(world, SceneryModelId::WallDoorRound, {  18.0f, 0.0f, 0.0f }, 90.0f, { 1.6f, 1.15f, 1.8f }, stonePale, { 0, 1, 0 }, 10.0f);

    // Terraços Superiores da Fortaleza (isElevatedTerrace = true -> muros de pedra limpos!)
    BuildFloatingIsland3D(world, { -12.0f, 1.8f, -6.5f }, 4, 4, SceneryModelId::FloorStone, stonePale, grassFresh, cliffEarth, false, false, true, 1.8f);
    BuildStaircase3D(world, { -12.0f, 0.0f, -0.5f }, { -12.0f, 1.8f, -3.0f }, 1.4f, stonePale);

    BuildFloatingIsland3D(world, { 12.0f, 1.5f, -5.5f }, 4, 4, SceneryModelId::FloorStone, stonePale, grassFresh, cliffEarth, false, false, true, 1.5f);
    BuildStaircase3D(world, { 12.0f, 0.0f, 0.5f }, { 12.0f, 1.5f, -2.0f }, 1.4f, stonePale);

    // Ilhas Laterais Próximas
    BuildBridge3D(world, { -22.0f, 0.0f, 0.0f }, { -31.0f, 0.25f, 0.0f }, false, stonePale, cliffEarth, false);
    BuildFloatingIsland3D(world, { -42.0f, 0.25f, 0.0f }, 12, 12,
                          SceneryModelId::FloorStone, stonePale, grassFresh, cliffEarth, true, true, false);
    AddProp(world, SceneryModelId::WallArch, { -42.0f, 0.25f, -6.0f }, 0.0f, { 1.5f, 1.2f, 2.0f }, stonePale, { 0, 1, 0 }, 10.0f);
    AddProp(world, SceneryModelId::TreeCommon1, { -48.0f, 0.25f, -7.5f }, 30.0f, { 0.85f, 0.85f, 0.85f }, WHITE, { 0, 1, 0 }, 15.0f);
    AddProp(world, SceneryModelId::TreeCommon3, { -47.0f, 0.25f,  7.5f }, 110.0f, { 0.85f, 0.85f, 0.85f }, WHITE, { 0, 1, 0 }, 15.0f);

    BuildBridge3D(world, { 22.0f, 0.0f, -1.0f }, { 31.0f, 0.25f, -1.0f }, false, stonePale, cliffEarth, false);
    BuildFloatingIsland3D(world, { 42.0f, 0.25f, -1.0f }, 12, 12,
                          SceneryModelId::FloorStone, stonePale, grassFresh, cliffEarth, true, true, false);
    BuildColonnade3D(world, { 42.0f, 0.25f, -5.5f }, 0.0f, stonePale, true);
    BuildColonnade3D(world, { 42.0f, 0.25f,  3.5f }, 0.0f, stonePale, true);

    BuildArchipelagoOuterZones3D(world, SceneryModelId::FloorStone, stonePale, grassFresh, cliffEarth,
                                 SceneryModelId::TreeCommon1, WHITE, false, false, WHITE, WHITE);
    return world;
}

// ============================================================================
// 3. CONTRATO 2: TORRE SOLAR — Fiel à Arte Conceitual 3
// ============================================================================
World World::CreateSolarTower() {
    World world;
    world.blocks.reserve(260);
    world.scenery.reserve(1500);

    const Color sandGold{ 246, 214, 158, 255 };
    const Color warmGrass{ 186, 188, 96, 255 };
    const Color cliffAmber{ 178, 134, 96, 255 };
    const Color autumnTree{ 248, 186, 108, 255 };

    // Base Monumental do Templo Solar (40m x 40m)
    BuildFloatingIsland3D(world, { 0.0f, 0.0f, 0.0f }, 20, 20,
                          SceneryModelId::FloorBrick, sandGold, warmGrass, cliffAmber, true, false, false);
    BuildPortalShrine3D(world, { 0.0f, 0.02f, 14.0f }, 180.0f, sandGold, true);

    // Patamares do Zigurate Solar (TODOS com isElevatedTerrace = true -> muros solares limpos, zero pedras invadindo o térreo!)
    BuildFloatingIsland3D(world, { 0.0f, 2.0f, -4.0f }, 10, 10, SceneryModelId::FloorBrick, sandGold, warmGrass, cliffAmber, false, false, true, 2.0f);
    BuildStaircase3D(world, { -8.0f, 0.0f, 4.5f }, { -8.0f, 2.0f, 0.5f }, 1.5f, sandGold);

    BuildFloatingIsland3D(world, { 0.0f, 4.2f, -4.0f }, 6, 6, SceneryModelId::FloorBrick, sandGold, warmGrass, cliffAmber, false, false, true, 2.2f);
    BuildStaircase3D(world, { 5.0f, 2.0f, -9.5f }, { 3.5f, 4.2f, -6.5f }, 1.3f, sandGold);

    BuildFloatingIsland3D(world, { 0.0f, 6.4f, -4.0f }, 4, 4, SceneryModelId::FloorBrick, GOLD, warmGrass, cliffAmber, false, false, true, 2.2f);
    BuildStaircase3D(world, { 0.0f, 4.2f, 0.5f }, { 0.0f, 6.4f, -1.5f }, 1.2f, GOLD);

    // Cúpula Solar elevada sobre colunas no cume
    BuildColonnade3D(world, { 0.0f, 6.4f, -4.0f }, 0.0f, GOLD, false);
    AddProp(world, SceneryModelId::RoofTower, { 0.0f, 10.2f, -4.0f }, 0.0f, { 1.05f, 0.75f, 1.05f }, GOLD, { 0, 1, 0 }, 24.0f);

    // Ilhas Satélites Oeste & Leste
    BuildBridge3D(world, { -20.0f, 0.0f, 0.0f }, { -31.0f, 0.25f, 0.0f }, false, sandGold, cliffAmber, true);
    BuildFloatingIsland3D(world, { -42.0f, 0.25f, 0.0f }, 12, 12, SceneryModelId::FloorBrick, sandGold, warmGrass, cliffAmber, true, false, false);
    BuildColonnade3D(world, { -42.0f, 0.25f, 0.0f }, 0.0f, sandGold, true);

    BuildBridge3D(world, { 20.0f, 0.0f, 0.0f }, { 31.0f, 0.25f, 0.0f }, false, sandGold, cliffAmber, true);
    BuildFloatingIsland3D(world, { 42.0f, 0.25f, 0.0f }, 12, 12, SceneryModelId::FloorBrick, sandGold, warmGrass, cliffAmber, true, false, false);
    BuildColonnade3D(world, { 42.0f, 0.25f, 0.0f }, 0.0f, sandGold, true);

    BuildArchipelagoOuterZones3D(world, SceneryModelId::FloorBrick, sandGold, warmGrass, cliffAmber,
                                 SceneryModelId::TreeCommon3, autumnTree, true, false, GOLD, GOLD);
    return world;
}

// ============================================================================
// 4. CONTRATO 3: ABISMO ARCANO — Fiel à Arte Conceitual 4
// ============================================================================
World World::CreateArcaneAbyss() {
    World world;
    world.blocks.reserve(240);
    world.scenery.reserve(1400);

    const Color obsidianSlate{ 96, 92, 124, 255 };
    const Color darkMoss{ 76, 98, 108, 255 };
    const Color cliffObsidian{ 64, 60, 86, 255 };
    const Color crystalCyan{ 85, 240, 255, 255 };
    const Color crystalViolet{ 205, 95, 255, 255 };

    BuildFloatingIsland3D(world, { 0.0f, 0.0f, 12.0f }, 10, 9,
                          SceneryModelId::FloorStone, obsidianSlate, darkMoss, cliffObsidian, true, false, false);
    BuildPortalShrine3D(world, { 0.0f, 0.02f, 14.0f }, 180.0f, obsidianSlate, false);
    BuildBridge3D(world, { 0.0f, 0.0f, 3.0f }, { 0.0f, 0.2f, -1.0f }, false, obsidianSlate, cliffObsidian, true);

    BuildFloatingIsland3D(world, { 0.0f, 0.2f, -8.0f }, 12, 10,
                          SceneryModelId::FloorStone, obsidianSlate, darkMoss, cliffObsidian, false, false, false);
    AddProp(world, SceneryModelId::RockSlabRound, { 0.0f, 0.25f, -8.0f }, 0.0f, { 2.4f, 1.0f, 2.4f }, crystalViolet, { 0, 1, 0 }, 9.0f);

    for (int side = -1; side <= 1; side += 2) {
        float sx = static_cast<float>(side);
        AddCollider(world, { sx * 14.5f, 0.1f, -6.0f }, { 4.2f, 0.7f, 4.2f }, BlockKind::Platform);
        AddProp(world, SceneryModelId::RockSlabRound, { sx * 14.5f, 0.45f, -6.0f }, 20.0f, { 1.85f, 1.5f, 1.85f }, obsidianSlate, { 0, 1, 0 }, 7.0f);
        AddProp(world, SceneryModelId::Rock2, { sx * 14.5f, -1.75f, -6.0f }, 0.0f, { 0.9f, 0.9f, 0.9f }, cliffObsidian, { 0, 1, 0 }, 7.0f);

        BuildFloatingIsland3D(world, { sx * 26.0f, 0.75f, -6.0f }, 10, 10,
                              SceneryModelId::FloorStone, obsidianSlate, darkMoss, cliffObsidian, true, false, false);
        BuildCrystalCluster3D(world, { sx * 31.0f, 0.75f, -11.0f }, 1.3f, side < 0 ? crystalCyan : crystalViolet);
        AddProp(world, SceneryModelId::ChainCoil, { sx * 20.0f, 0.78f, -6.0f }, 0.0f, { 1.6f, 1.6f, 1.6f }, WHITE, { 0, 1, 0 }, 5.0f);
    }

    BuildBridge3D(world, { 0.0f, 0.2f, -17.0f }, { 0.0f, 1.0f, -20.0f }, false, obsidianSlate, cliffObsidian, true);
    BuildFloatingIsland3D(world, { 0.0f, 1.0f, -25.0f }, 10, 8,
                          SceneryModelId::FloorStone, obsidianSlate, darkMoss, cliffObsidian, false, false, false);
    AddProp(world, SceneryModelId::RockSlabRound, { 0.0f, 1.05f, -25.0f }, 0.0f, { 2.0f, 1.0f, 2.0f }, crystalCyan, { 0, 1, 0 }, 8.0f);

    BuildArchipelagoOuterZones3D(world, SceneryModelId::FloorStone, obsidianSlate, darkMoss, cliffObsidian,
                                 SceneryModelId::TreePine1, WHITE, true, true, crystalCyan, crystalViolet);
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
        // Ignora props baixos ou postes finos na câmera 3P para evitar saltos bruscos de câmera
        if (block.size.y < 1.35f || (block.size.x < 0.75f && block.size.z < 0.75f)) {
            continue;
        }
        RayCollision hit = GetRayCollisionBox(ray, block.GetBounds());
        if (hit.hit && hit.distance >= 0.0f && hit.distance < closestHit) {
            closestHit = hit.distance;
        }
    }

    if (closestHit < maxDist) {
        float safeDist = closestHit - padding;
        if (safeDist < 0.35f) {
            safeDist = 0.35f;
        }
        return Vector3Add(pivot, Vector3Scale(dirNorm, safeDist));
    }
    return desiredPos;
}
