#include "game.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>

static bool OverlapsXZ(const BoundingBox& a, const BoundingBox& b) {
    return (a.min.x < b.max.x && a.max.x > b.min.x) &&
           (a.min.z < b.max.z && a.max.z > b.min.z);
}

static bool OverlapsY(const BoundingBox& a, const BoundingBox& b) {
    return (a.min.y < b.max.y && a.max.y > b.min.y);
}

static bool HasLineOfSight(const World& world, const Vector3& from, const Vector3& to) {
    Vector3 diff = Vector3Subtract(to, from);
    float dist = Vector3Length(diff);
    if (dist <= 0.05f) return true;
    Ray ray{ from, Vector3Scale(diff, 1.0f / dist) };
    for (const auto& block : world.blocks) {
        if (block.kind == BlockKind::Portal || block.kind == BlockKind::Floor) continue;
        RayCollision hit = GetRayCollisionBox(ray, block.GetBounds());
        if (hit.hit && hit.distance >= 0.0f && hit.distance < dist - 0.35f) {
            return false;
        }
    }
    return true;
}

static bool HasGroundAt(const World& world, float x, float z, float footY) {
    for (const auto& block : world.blocks) {
        if (block.kind == BlockKind::Portal) continue;
        BoundingBox bb = block.GetBounds();
        if (x >= bb.min.x - 0.15f && x <= bb.max.x + 0.15f &&
            z >= bb.min.z - 0.15f && z <= bb.max.z + 0.15f &&
            bb.max.y >= footY - 1.4f && bb.max.y <= footY + 0.6f) {
            return true;
        }
    }
    return false;
}

static const char* GetEnemyKindName(EnemyKind kind) {
    if (kind == EnemyKind::Scout) return "Batedor";
    if (kind == EnemyKind::Brute) return "Colosso";
    if (kind == EnemyKind::Boss)  return "Guardiao da Reliquia";
    return "Sentinela";
}

const char* ExtractionState::GetContractName(ContractId id) {
    if (id == ContractId::SolarTower) return "Torre Solar";
    if (id == ContractId::ArcaneAbyss) return "Abismo Arcano";
    return "Ruinas do Vento";
}

const char* ExtractionState::GetModifierName(RunModifier mod) {
    switch (mod) {
        case RunModifier::LowGravity:      return "Gravidade Baixa";
        case RunModifier::ArcaneStorm:     return "Tempestade Arcana (+Ouro)";
        case RunModifier::ColossusAssault: return "Invasao de Colossos";
        case RunModifier::GoldenVaults:    return "Cofres Dourados";
        default:                           return "Padrao";
    }
}

void ExtractionState::AddKillFeed(const char* msg, Color color) {
    KillFeedEntry entry{};
    std::snprintf(entry.text, sizeof(entry.text), "%s", msg);
    entry.color = color;
    entry.lifetime = 4.5f;
    entry.maxLifetime = 4.5f;
    killFeed.insert(killFeed.begin(), entry);
    if (killFeed.size() > 5) {
        killFeed.pop_back();
    }
}

static bool MoveEnemyWithCollision(Enemy& e, const World& world, float dx, float dz, bool avoidLedge) {
    if (avoidLedge && e.grounded) {
        if (!HasGroundAt(world, e.position.x + dx, e.position.z + dz, e.position.y)) {
            return true; // evita andar cegamente para fora da borda
        }
    }

    bool blocked = false;
    e.position.x += dx;
    BoundingBox eb = e.GetBounds();
    for (const auto& block : world.blocks) {
        if (block.kind == BlockKind::Portal || block.kind == BlockKind::Floor) continue;
        BoundingBox bb = block.GetBounds();
        if (OverlapsXZ(eb, bb) && OverlapsY(eb, bb)) {
            e.position.x = (dx > 0.0f) ? (bb.min.x - e.radius) : (bb.max.x + e.radius);
            blocked = true;
            eb = e.GetBounds();
        }
    }

    e.position.z += dz;
    eb = e.GetBounds();
    for (const auto& block : world.blocks) {
        if (block.kind == BlockKind::Portal || block.kind == BlockKind::Floor) continue;
        BoundingBox bb = block.GetBounds();
        if (OverlapsXZ(eb, bb) && OverlapsY(eb, bb)) {
            e.position.z = (dz > 0.0f) ? (bb.min.z - e.radius) : (bb.max.z + e.radius);
            blocked = true;
            eb = e.GetBounds();
        }
    }

    return blocked;
}

BoundingBox Enemy::GetBounds() const {
    return BoundingBox{
        { position.x - radius, position.y,          position.z - radius },
        { position.x + radius, position.y + height, position.z + radius }
    };
}

void ExtractionState::ShowMessage(const char* msg, float duration) {
    statusMessage = msg;
    statusTimer = duration;
}

void ExtractionState::TriggerHitFeedback(const Vector3& pos, float damage, Color color, bool killed) {
    DamageNumber dn{};
    dn.position = pos;
    dn.amount = damage;
    dn.color = killed ? Color{ 255, 110, 95, 255 } : color;
    dn.lifetime = 0.85f;
    dn.maxLifetime = 0.85f;
    damageNumbers.push_back(dn);
    hitmarkerTimer = killed ? 0.24f : 0.14f;
    hitmarkerKill = killed;
    hitSoundPending = true;
    if (killed) {
        AddScreenShake(0.14f, 0.16f);
    }
}

void ExtractionState::AddScreenShake(float intensity, float duration) {
    if (intensity > screenShakeIntensity || screenShakeTimer <= 0.0f) {
        screenShakeIntensity = intensity;
    }
    screenShakeTimer = std::max(screenShakeTimer, duration);
}

void ExtractionState::SpawnEnemy(EnemyKind kind, const Vector3& a, const Vector3& b) {
    Enemy e{};
    e.kind = kind;
    e.position = a;
    e.patrolA = a;
    e.patrolB = b;
    e.goingToB = true;
    e.velocityY = 0.0f;
    e.grounded = true;
    e.strafeSign = ((enemies.size() % 2) == 0) ? 1.0f : -1.0f;

    switch (kind) {
        case EnemyKind::Sentry:
            e.hp = e.maxHp = 65.0f;
            e.radius = 0.55f;
            e.height = 1.85f;
            e.baseSpeed = 2.3f;
            e.preferredDist = 6.5f;
            e.rewardGold = 45;
            break;
        case EnemyKind::Scout:
            e.hp = e.maxHp = 40.0f;
            e.radius = 0.42f;
            e.height = 1.45f;
            e.baseSpeed = 3.8f;
            e.preferredDist = 8.0f;
            e.rewardGold = 60;
            break;
        case EnemyKind::Brute:
            e.hp = e.maxHp = 135.0f;
            e.radius = 0.85f;
            e.height = 2.65f;
            e.baseSpeed = 1.55f;
            e.preferredDist = 5.5f;
            e.rewardGold = 110;
            break;
        case EnemyKind::Boss:
            e.hp = e.maxHp = 420.0f;
            e.radius = 1.15f;
            e.height = 3.4f;
            e.baseSpeed = 1.85f;
            e.preferredDist = 7.0f;
            e.rewardGold = 500;
            break;
    }

    e.hp *= enemyHpScale;
    e.maxHp = e.hp;
    e.rewardGold = static_cast<int>(e.rewardGold * enemyGoldScale);
    enemies.push_back(e);
}

void ExtractionState::ResetRun(bool goToPlaying, ContractId contract, float worldPower, int playerCount) {
    activeContract = contract;
    phase = goToPlaying ? RunPhase::Playing : RunPhase::Hub;

    // Escalonamento dinâmico baseado no Power Score (Solo + Multiplayer)
    float localPower = static_cast<float>(save.damageLevel) * 1.0f
                     + static_cast<float>(save.hpLevel) * 0.5f
                     + static_cast<float>(save.manaLevel) * 0.4f
                     + (save.equippedGrimoireId >= 0 ? 2.0f : 0.0f);
    activeWorldPower = (worldPower >= 0.0f) ? worldPower : localPower;
    int safePlayers = (playerCount < 1) ? 1 : playerCount;
    float contractMult = (contract == ContractId::ArcaneAbyss) ? 1.75f
                       : (contract == ContractId::SolarTower ? 1.35f : 1.0f);
    float playerCountMult = 1.0f + static_cast<float>(safePlayers - 1) * 0.25f;
    enemyHpScale   = contractMult * playerCountMult * (1.0f + std::pow(activeWorldPower, 0.78f) * 0.14f);
    enemyDmgScale  = contractMult * (1.0f + std::pow(activeWorldPower, 0.55f) * 0.08f);
    enemyGoldScale = (1.0f + activeWorldPower * 0.06f) * (1.0f + static_cast<float>(safePlayers - 1) * 0.15f);
    vaults.clear();
    enemies.clear();
    enemyProjectiles.clear();
    killFeed.clear();

    bagGold = 0;
    enemiesDefeated = 0;
    alarmLevel = 0;
    runElapsedTime = 0.0f;
    totalDamageDealt = 0.0f;
    dynamicEventTimer = 75.0f;
    eclipseTimer = 0.0f;
    damageIndicatorTimer = 0.0f;
    collapseTimer = (contract == ContractId::ArcaneAbyss) ? 1500.0f : (contract == ContractId::SolarTower ? 1200.0f : 900.0f);
    maxCollapseTimer = collapseTimer;
    extractProgress = 0.0f;
    playerInPortal = false;
    nearClosedVault = false;
    nearOpenedVault = false;
    activeVaultProgress = 0.0f;
    openVaultIndex = -1;
    inventoryOpen = false;
    backpack.Clear();
    backpack.cols = 6;
    backpack.rows = 6;
    backpack.maxSlots = save.GetBackpackMaxSlots();
    statusMessage = "";
    statusTimer = 0.0f;

    auto makeVault = [](Vector3 pos, int gold, float dur, bool isMain, bool isOuter) {
        Vault v{};
        // Variação procedural sutil na posição de cofres secundários a cada run
        if (!isMain) {
            float jx = ((static_cast<float>(std::rand() % 100) / 100.0f) - 0.5f) * 1.4f;
            float jz = ((static_cast<float>(std::rand() % 100) / 100.0f) - 0.5f) * 1.4f;
            pos.x += jx;
            pos.z += jz;
        }
        v.position = pos;
        v.rewardGold = gold;
        v.openDuration = dur;
        v.isMain = isMain;
        v.isOuterIsland = isOuter;
        v.grid.cols = 6;
        v.grid.rows = 6;
        v.grid.maxSlots = 36;
        v.grid.items = RollVaultLoot(isMain, isOuter);
        v.grid.EnsureSpatialLayout();
        return v;
    };

    if (contract == ContractId::WindRuins) {
        portalCenter = Vector3{ 0.0f, 0.1f, 14.0f };
        vaults.push_back(makeVault({ 0.0f, 0.9f, -3.5f }, 300, 2.0f, true, false));
        vaults.push_back(makeVault({ -13.5f, 4.1f, -5.5f }, 150, 1.4f, false, false));
        vaults.push_back(makeVault({  13.5f, 3.3f, -3.5f }, 150, 1.4f, false, false));
        vaults.push_back(makeVault({ -36.5f, 2.1f,  0.0f }, 220, 1.7f, false, true));
        vaults.push_back(makeVault({  38.0f, 2.4f, -1.0f }, 220, 1.7f, false, true));

        SpawnEnemy(EnemyKind::Sentry, { -4.5f, 0.0f, -9.5f }, {  4.5f, 0.0f, -9.5f });
        SpawnEnemy(EnemyKind::Scout,  { -8.5f, 0.0f,  5.5f }, { -8.5f, 0.0f, -3.5f });
        SpawnEnemy(EnemyKind::Scout,  {  8.5f, 0.0f, -3.5f }, {  8.5f, 0.0f,  5.5f });
        SpawnEnemy(EnemyKind::Brute,  { -35.0f, 0.5f, -4.5f }, { -35.0f, 0.5f, 4.5f });
        SpawnEnemy(EnemyKind::Scout,  { -40.0f, 0.5f,  4.0f }, { -40.0f, 0.5f, -4.0f });
        SpawnEnemy(EnemyKind::Brute,  { 36.0f, 0.75f,  4.0f }, { 36.0f, 0.75f, -5.0f });
        SpawnEnemy(EnemyKind::Sentry, { 40.5f, 0.75f, -4.0f }, { 40.5f, 0.75f,  2.5f });
    } else if (contract == ContractId::SolarTower) {
        portalCenter = Vector3{ 0.0f, 0.1f, 11.0f };
        vaults.push_back(makeVault({ 0.0f, 0.9f, -2.5f }, 360, 2.0f, true, true));
        vaults.push_back(makeVault({ 0.0f, 7.6f,  0.0f }, 420, 2.1f, true, true));
        vaults.push_back(makeVault({ -9.0f, 2.0f,  4.0f }, 180, 1.5f, false, true));

        SpawnEnemy(EnemyKind::Sentry, { -5.0f, 0.0f, -8.0f }, {  5.0f, 0.0f, -8.0f });
        SpawnEnemy(EnemyKind::Scout,  {  7.0f, 0.0f,  3.0f }, {  7.0f, 0.0f, -5.0f });
        SpawnEnemy(EnemyKind::Brute,  {  0.0f, 6.9f,  0.0f }, {  1.5f, 6.9f,  0.0f });
    } else {
        portalCenter = Vector3{ 0.0f, 0.1f, 14.0f };
        vaults.push_back(makeVault({   0.0f, 1.2f,  -4.0f }, 450, 2.0f, true, true));
        vaults.push_back(makeVault({ -20.0f, 2.2f,  -5.0f }, 320, 1.7f, false, true));
        vaults.push_back(makeVault({  20.0f, 2.2f,  -5.0f }, 320, 1.7f, false, true));
        vaults.push_back(makeVault({   0.0f, 3.4f, -24.0f }, 520, 2.2f, true, true));

        SpawnEnemy(EnemyKind::Scout,  {  -2.5f, 0.5f,  -6.5f }, {  2.5f, 0.5f,  -6.5f });
        SpawnEnemy(EnemyKind::Brute,  { -20.0f, 1.5f,  -3.5f }, {-20.0f, 1.5f,  -6.5f });
        SpawnEnemy(EnemyKind::Brute,  {  20.0f, 1.5f,  -3.5f }, { 20.0f, 1.5f,  -6.5f });
        SpawnEnemy(EnemyKind::Sentry, {   0.0f, 2.7f, -22.0f }, {  0.0f, 2.7f, -26.0f });
    }

    // Cofres e esquadrões extras do Arquipélago Expandido (runs de 15-25 min)
    vaults.push_back(makeVault({    0.0f, 2.0f, -112.0f }, 420, 2.2f, true,  true)); // Santuário Norte
    vaults.push_back(makeVault({  -14.0f, 2.0f, -104.0f }, 220, 1.6f, false, true));
    vaults.push_back(makeVault({   14.0f, 2.0f, -104.0f }, 220, 1.6f, false, true));
    vaults.push_back(makeVault({ -108.0f, 1.0f,  -28.0f }, 200, 1.5f, false, true)); // Ilha Oeste
    vaults.push_back(makeVault({ -102.0f, 1.0f,  -12.0f }, 180, 1.5f, false, false));
    vaults.push_back(makeVault({  108.0f, 1.3f,  -28.0f }, 200, 1.5f, false, true)); // Ilha Leste
    vaults.push_back(makeVault({  102.0f, 1.3f,  -12.0f }, 180, 1.5f, false, false));
    vaults.push_back(makeVault({  -84.0f, 0.5f,   84.0f }, 190, 1.5f, false, false)); // Sul-Oeste
    vaults.push_back(makeVault({   84.0f, 1.0f,   84.0f }, 190, 1.5f, false, false)); // Sul-Leste
    vaults.push_back(makeVault({ -105.0f, 3.5f, -108.0f }, 360, 1.9f, true,  true)); // Ilha Tesouro NW
    vaults.push_back(makeVault({  105.0f, 3.5f, -108.0f }, 360, 1.9f, true,  true)); // Ilha Tesouro NE

    // Guardiões do Arquipélago (com Distance Culling na IA) + Mini-Boss no Santuário Norte
    SpawnEnemy(EnemyKind::Boss,   {    0.0f, 1.5f, -108.0f }, {   10.0f, 1.5f, -108.0f });
    SpawnEnemy(EnemyKind::Sentry, {  -10.0f, 1.5f,  -98.0f }, {  -10.0f, 1.5f, -114.0f });
    SpawnEnemy(EnemyKind::Sentry, {   10.0f, 1.5f, -114.0f }, {   10.0f, 1.5f,  -98.0f });
    SpawnEnemy(EnemyKind::Scout,  { -104.0f, 0.5f,  -30.0f }, { -104.0f, 0.5f,  -14.0f });
    SpawnEnemy(EnemyKind::Brute,  { -114.0f, 0.5f,  -18.0f }, { -102.0f, 0.5f,  -18.0f });
    SpawnEnemy(EnemyKind::Sentry, {  104.0f, 0.8f,  -30.0f }, {  104.0f, 0.8f,  -14.0f });
    SpawnEnemy(EnemyKind::Brute,  {  114.0f, 0.8f,  -18.0f }, {  102.0f, 0.8f,  -18.0f });
    SpawnEnemy(EnemyKind::Scout,  {  -80.0f, 0.0f,   80.0f }, {  -88.0f, 0.0f,   88.0f });
    SpawnEnemy(EnemyKind::Sentry, {   80.0f, 0.5f,   80.0f }, {   88.0f, 0.5f,   88.0f });
    SpawnEnemy(EnemyKind::Brute,  { -105.0f, 3.0f, -102.0f }, { -105.0f, 3.0f, -112.0f });
    SpawnEnemy(EnemyKind::Brute,  {  105.0f, 3.0f, -102.0f }, {  105.0f, 3.0f, -112.0f });

    if (goToPlaying) {
        activeModifier = static_cast<RunModifier>(std::rand() % 5);
        if (activeModifier == RunModifier::ArcaneStorm) {
            collapseTimer *= 0.80f;
            maxCollapseTimer = collapseTimer;
            for (auto& v : vaults) v.rewardGold = static_cast<int>(v.rewardGold * 1.4f);
        } else if (activeModifier == RunModifier::GoldenVaults) {
            for (auto& v : vaults) v.rewardGold = static_cast<int>(v.rewardGold * 1.5f);
        } else if (activeModifier == RunModifier::ColossusAssault) {
            SpawnEnemy(EnemyKind::Brute, { -5.0f, 0.0f, 4.0f }, { 5.0f, 0.0f, 4.0f });
        }
        save.totalRuns++;
        save.Save();
        ShowMessage(TextFormat("%s  |  Evento: %s", GetContractName(contract), GetModifierName(activeModifier)), 4.0f);
    } else {
        activeModifier = RunModifier::None;
    }
}

void ExtractionState::Update(Player& player, const World& world, MagicSystem& magic, float dt) {
    if (statusTimer > 0.0f) {
        statusTimer = std::max(0.0f, statusTimer - dt);
    }
    if (hitmarkerTimer > 0.0f) {
        hitmarkerTimer = std::max(0.0f, hitmarkerTimer - dt);
    }
    if (screenShakeTimer > 0.0f) {
        screenShakeTimer = std::max(0.0f, screenShakeTimer - dt);
    }
    if (damageIndicatorTimer > 0.0f) {
        damageIndicatorTimer = std::max(0.0f, damageIndicatorTimer - dt);
    }
    if (phase == RunPhase::Playing) {
        runElapsedTime += dt;
        if (eclipseTimer > 0.0f) {
            eclipseTimer = std::max(0.0f, eclipseTimer - dt);
        } else {
            dynamicEventTimer -= dt;
            if (dynamicEventTimer <= 0.0f) {
                dynamicEventTimer = 95.0f;
                eclipseTimer = 22.0f;
                ShowMessage("EVENTO DINAMICO: ECLIPSE SOMBRIO! Visao reduzida por 22s!", 4.5f);
                AddKillFeed("Evento: Eclipse Sombrio iniciou!", Color{ 190, 120, 255, 255 });
            }
        }
    }
    for (auto it = damageNumbers.begin(); it != damageNumbers.end();) {
        it->position.y += 1.35f * dt;
        it->lifetime -= dt;
        if (it->lifetime <= 0.0f) {
            it = damageNumbers.erase(it);
        } else {
            ++it;
        }
    }

    for (auto it = killFeed.begin(); it != killFeed.end();) {
        it->lifetime -= dt;
        if (it->lifetime <= 0.0f) it = killFeed.erase(it);
        else ++it;
    }

    if (phase != RunPhase::Playing) {
        return;
    }

    // Cronômetro do Colapso Arcano
    collapseTimer -= dt;
    if (collapseTimer <= 0.0f) {
        collapseTimer = 0.0f;
        phase = RunPhase::Defeated;
        save.Save();
        ShowMessage("O Colapso Arcano te alcancou!", 5.0f);
        return;
    }

    // 1) Interação com cofres (segurar [F] para abrir; apertar [F] em cofre aberto abre/fecha UI)
    nearClosedVault = false;
    nearOpenedVault = false;
    activeVaultProgress = 0.0f;
    for (int i = 0; i < static_cast<int>(vaults.size()); ++i) {
        auto& v = vaults[i];
        // Colisão sólida XZ com o baú 3D para o jogador não atravessar
        float vHalf = v.isMain ? 0.85f : 0.62f;
        if (std::fabs(player.position.y - (v.position.y - 0.35f)) < 1.35f) {
            float dx = player.position.x - v.position.x;
            float dz = player.position.z - v.position.z;
            float minDist = vHalf + Player::kRadius;
            if (std::fabs(dx) < minDist && std::fabs(dz) < minDist) {
                float overlapX = minDist - std::fabs(dx);
                float overlapZ = minDist - std::fabs(dz);
                if (overlapX < overlapZ) {
                    player.position.x += (dx >= 0.0f ? overlapX : -overlapX);
                } else {
                    player.position.z += (dz >= 0.0f ? overlapZ : -overlapZ);
                }
            }
        }
        float dist = Vector3Distance(player.position, v.position);
        if (dist <= 3.6f) {
            if (v.opened) {
                nearOpenedVault = true;
                if (IsKeyPressed(KEY_F) && openVaultIndex == -1) {
                    openVaultIndex = i;
                    inventoryOpen = true;
                }
            } else {
                nearClosedVault = true;
                if (IsKeyDown(KEY_F) && openVaultIndex == -1) {
                    v.openProgress += dt / v.openDuration;
                    activeVaultProgress = v.openProgress;
                    if (v.openProgress >= 1.0f) {
                        v.openProgress = 1.0f;
                        v.opened = true;
                        bagGold += v.rewardGold;
                        alarmLevel = std::min(3, alarmLevel + 1);
                        openVaultIndex = i;
                        inventoryOpen = true;
                        magic.SpawnBurst(v.position, GOLD, 16, 5.2f);
                        ShowMessage(v.isMain ? "Cofre Principal aberto! Pegue os itens!" : "Cofre aberto! Pegue os itens!", 2.8f);

                        if (alarmLevel == 1) {
                            SpawnEnemy(EnemyKind::Scout, { -3.0f, 0.0f, 9.0f }, { 3.0f, 0.0f, 9.0f });
                        } else if (alarmLevel == 2) {
                            SpawnEnemy(EnemyKind::Brute, { -4.5f, 0.0f, -11.5f }, { 4.5f, 0.0f, -11.5f });
                        }
                    }
                } else {
                    v.openProgress = std::max(0.0f, v.openProgress - dt * 0.5f);
                    activeVaultProgress = v.openProgress;
                }
            }
            break;
        } else {
            v.openProgress = std::max(0.0f, v.openProgress - dt * 0.3f);
            if (openVaultIndex == i) {
                openVaultIndex = -1;
            }
        }
    }

    // 2) Colisão dos projéteis do jogador com inimigos (com multiplicador de upgrade de dano)
    const float dmgMult = save.GetDamageMultiplier();
    for (auto pit = magic.projectiles.begin(); pit != magic.projectiles.end();) {
        bool hitEnemy = false;
        for (auto& e : enemies) {
            if (!e.alive) continue;
            Vector3 enemyCenter = Vector3Add(e.position, Vector3{ 0.0f, e.height * 0.5f, 0.0f });
            float dist = Vector3Distance(pit->position, enemyCenter);
            if (dist <= e.radius + pit->radius + 0.25f) {
                float dealt = pit->damage * dmgMult;
                e.hp -= dealt;
                totalDamageDealt += dealt;
                e.hitFlashTimer = 0.12f;
                if (pit->knockback > 0.0f) {
                    Vector3 pushDir = Vector3Normalize(Vector3{ pit->velocity.x, 0.0f, pit->velocity.z });
                    float resist = (e.kind == EnemyKind::Brute) ? 0.35f : 1.0f;
                    MoveEnemyWithCollision(e, world, pushDir.x * pit->knockback * 0.22f * resist, pushDir.z * pit->knockback * 0.22f * resist, false);
                }
                if (pit->splashRadius > 0.0f) {
                    magic.shockwaves.push_back(Shockwave{ pit->position, 0.5f, pit->splashRadius, 0.28f, 0.28f, pit->color });
                }
                magic.SpawnBurst(pit->position, pit->color, pit->charged ? 14 : 7, pit->charged ? 5.2f : 4.0f);
                bool killed = false;
                if (e.hp <= 0.0f) {
                    e.alive = false;
                    killed = true;
                    enemiesDefeated++;
                    save.totalKills++;
                    bagGold += e.rewardGold;
                    magic.SpawnBurst(enemyCenter, Color{ 255, 195, 80, 255 }, 16, 5.5f);
                    AddKillFeed(TextFormat("Voce derrotou %s (+%dg)", GetEnemyKindName(e.kind), e.rewardGold), Color{ 255, 225, 130, 255 });
                }
                TriggerHitFeedback(Vector3Add(e.position, Vector3{ 0.0f, e.height + 0.25f, 0.0f }), dealt, pit->color, killed);
                hitEnemy = !pit->piercing;
                if (hitEnemy) break;
            }
        }
        if (hitEnemy) {
            pit = magic.projectiles.erase(pit);
        } else {
            ++pit;
        }
    }

    // 3) Empurrão de inimigos por ondas de choque gravitacionais (PERMITE derrubar da ilha!)
    for (const auto& wave : magic.shockwaves) {
        if (wave.lifetime > wave.maxLifetime - 0.08f) {
            for (auto& e : enemies) {
                if (!e.alive) continue;
                Vector3 diff = Vector3Subtract(e.position, wave.center);
                diff.y = 0.0f;
                float dist = Vector3Length(diff);
                if (dist > 0.01f && dist < wave.maxRadius) {
                    float resist = (e.kind == EnemyKind::Brute) ? 0.35f : 1.0f;
                    Vector3 push = Vector3Scale(diff, (5.5f * resist * dt * 10.0f) / dist);
                    MoveEnemyWithCollision(e, world, push.x, push.z, false);
                    e.hitFlashTimer = 0.12f;
                }
            }
        }
    }

    // 4) IA aprimorada + consciência de borda + gravidade real dos inimigos
    // Quando o jogador está canalizando a extração, o farol do portal atrai guardiões de muito mais longe!
    const float detectRange = (extractProgress > 0.0f ? 28.0f : 13.0f) + alarmLevel * 3.0f;
    for (auto& e : enemies) {
        if (!e.alive) continue;
        // Distance Culling de IA: economiza CPU em arquipélagos grandes
        if (Vector3Distance(e.position, player.position) > 95.0f) continue;
        e.hitFlashTimer = std::max(0.0f, e.hitFlashTimer - dt);
        e.attackCooldown = std::max(0.0f, e.attackCooldown - dt);
        e.strafeTimer -= dt;
        if (e.strafeTimer <= 0.0f) {
            e.strafeSign = -e.strafeSign;
            e.strafeTimer = (e.kind == EnemyKind::Scout) ? 1.4f : 2.6f;
        }

        // Gravidade real: se for jogado para fora da plataforma, cai no vazio!
        e.velocityY -= 20.0f * dt;
        e.position.y += e.velocityY * dt;
        e.grounded = false;
        BoundingBox eb = e.GetBounds();
        for (const auto& block : world.blocks) {
            if (block.kind == BlockKind::Portal) continue;
            BoundingBox bb = block.GetBounds();
            if (OverlapsXZ(eb, bb) && OverlapsY(eb, bb) && e.velocityY <= 0.0f && (eb.min.y >= bb.max.y - 1.2f)) {
                e.position.y = bb.max.y;
                e.velocityY = 0.0f;
                e.grounded = true;
                eb = e.GetBounds();
            }
        }
        if (e.position.y < -12.0f) {
            e.alive = false;
            enemiesDefeated++;
            save.totalKills++;
            int bonusGold = static_cast<int>(e.rewardGold * 1.5f);
            bagGold += bonusGold;
            AddKillFeed(TextFormat("Queda no Abismo! %s (+%dg)", GetEnemyKindName(e.kind), bonusGold), Color{ 120, 235, 255, 255 });
            continue;
        }

        Vector3 toPlayer = Vector3Subtract(player.position, e.position);
        float verticalDiff = std::fabs(toPlayer.y);
        toPlayer.y = 0.0f;
        float distToPlayer = Vector3Length(toPlayer);

        if (e.grounded && distToPlayer <= detectRange && verticalDiff < 5.0f) {
            Vector3 dir = (distToPlayer > 0.01f) ? Vector3Scale(toPlayer, 1.0f / distToPlayer) : Vector3{ 0.0f, 0.0f, 1.0f };
            Vector3 side{ -dir.z * e.strafeSign, 0.0f, dir.x * e.strafeSign };
            float speed = e.baseSpeed + alarmLevel * 0.25f;

            Vector3 moveVec{ 0.0f, 0.0f, 0.0f };
            if (distToPlayer > e.preferredDist + 1.0f) {
                moveVec = Vector3Add(moveVec, dir);
            } else if (distToPlayer < e.preferredDist - 2.0f && e.kind != EnemyKind::Brute) {
                moveVec = Vector3Subtract(moveVec, Vector3Scale(dir, 0.7f));
            }
            float strafeWeight = (e.kind == EnemyKind::Scout) ? 1.0f : 0.45f;
            moveVec = Vector3Add(moveVec, Vector3Scale(side, strafeWeight));

            if (Vector3LengthSqr(moveVec) > 0.0001f) {
                moveVec = Vector3Scale(Vector3Normalize(moveVec), speed * dt);
                if (MoveEnemyWithCollision(e, world, moveVec.x, moveVec.z, true)) {
                    MoveEnemyWithCollision(e, world, side.x * speed * dt, side.z * speed * dt, true);
                }
            }

            Vector3 spawnPos = Vector3Add(e.position, Vector3{ 0.0f, e.height * 0.68f, 0.0f });
            Vector3 targetPos = Vector3Add(player.position, Vector3{ 0.0f, 1.05f, 0.0f });
            if (e.attackCooldown <= 0.0f && HasLineOfSight(world, spawnPos, targetPos)) {
                Vector3 shotDir = Vector3Normalize(Vector3Subtract(targetPos, spawnPos));
                if (e.kind == EnemyKind::Scout) {
                    e.attackCooldown = std::max(0.7f, 1.25f - alarmLevel * 0.12f);
                    enemyProjectiles.push_back({ spawnPos, Vector3Scale(shotDir, 19.5f), 0.18f, 9.0f * enemyDmgScale, 2.8f, { 255, 165, 55, 255 } });
                } else if (e.kind == EnemyKind::Brute || e.kind == EnemyKind::Boss) {
                    const bool bossPhase2 = (e.kind == EnemyKind::Boss && e.hp < e.maxHp * 0.5f);
                    e.attackCooldown = bossPhase2 ? 1.35f : std::max(1.8f, 2.6f - alarmLevel * 0.2f);
                    const int shots = (e.kind == EnemyKind::Boss) ? (bossPhase2 ? 5 : 3) : 3;
                    for (int si = 0; si < shots; ++si) {
                        float a = (static_cast<float>(si) - (shots - 1) * 0.5f) * 0.16f;
                        float cs = std::cos(a);
                        float sn = std::sin(a);
                        Vector3 spread{ shotDir.x * cs - shotDir.z * sn, shotDir.y, shotDir.x * sn + shotDir.z * cs };
                        Color orbCol = (e.kind == EnemyKind::Boss) ? Color{ 255, 200, 65, 255 } : Color{ 215, 40, 120, 255 };
                        float baseD = (e.kind == EnemyKind::Boss) ? 18.0f : 16.0f;
                        enemyProjectiles.push_back({ spawnPos, Vector3Scale(spread, 14.5f), 0.30f, baseD * enemyDmgScale, 3.2f, orbCol });
                    }
                } else {
                    e.attackCooldown = std::max(1.1f, 1.9f - alarmLevel * 0.2f);
                    enemyProjectiles.push_back({ spawnPos, Vector3Scale(shotDir, 15.5f), 0.24f, (12.0f + alarmLevel * 2.0f) * enemyDmgScale, 3.2f, { 255, 58, 88, 255 } });
                }
            }
        } else if (e.grounded) {
            Vector3 target = e.goingToB ? e.patrolB : e.patrolA;
            Vector3 toTarget = Vector3Subtract(target, e.position);
            toTarget.y = 0.0f;
            float dist = Vector3Length(toTarget);
            if (dist < 0.45f) {
                e.goingToB = !e.goingToB;
            } else {
                Vector3 dir = Vector3Scale(toTarget, 1.0f / dist);
                if (MoveEnemyWithCollision(e, world, dir.x * (e.baseSpeed * 0.65f) * dt, dir.z * (e.baseSpeed * 0.65f) * dt, true)) {
                    e.goingToB = !e.goingToB;
                }
            }
        }
    }

    // 5) Projéteis inimigos (colidem com paredes e com o jogador)
    Vector3 playerCenter = Vector3Add(player.position, Vector3{ 0.0f, Player::kHeight * 0.5f, 0.0f });
    for (auto it = enemyProjectiles.begin(); it != enemyProjectiles.end();) {
        it->lifetime -= dt;
        Vector3 prevPos = it->position;
        it->position = Vector3Add(it->position, Vector3Scale(it->velocity, dt));

        bool remove = (it->lifetime <= 0.0f);
        if (!remove && !HasLineOfSight(world, prevPos, it->position)) {
            magic.SpawnBurst(it->position, it->color, 4, 2.5f);
            remove = true;
        }
        if (!remove && Vector3Distance(it->position, playerCenter) <= Player::kRadius + it->radius + 0.18f) {
            if (player.parryTimer > 0.0f) {
                // PARRY ARCANO: reflete o projétil inimigo de volta com 2x dano!
                Projectile reflected{};
                reflected.position = it->position;
                reflected.velocity = Vector3Scale(it->velocity, -1.6f);
                reflected.radius = it->radius * 1.35f;
                reflected.lifetime = 2.5f;
                reflected.damage = it->damage * 2.0f;
                reflected.knockback = 4.5f;
                reflected.charged = true;
                reflected.color = GOLD;
                reflected.ownerClass = player.activeClass;
                magic.projectiles.push_back(reflected);
                magic.SpawnBurst(it->position, GOLD, 14, 5.0f);
                AddScreenShake(0.10f, 0.12f);
                ShowMessage("PARRY ARCANO! Projetil refletido (2x dano)!", 1.8f);
                hitSoundPending = true;
                hitmarkerKill = true;
                remove = true;
            } else {
                float dmgTaken = (player.activeClass == ClassType::GravityWarrior) ? (it->damage * 0.85f) : it->damage;
                player.hp = std::max(0.0f, player.hp - dmgTaken);
                Vector3 fromDir = Vector3Subtract(it->position, player.position);
                float worldAngle = std::atan2(fromDir.x, -fromDir.z);
                damageIndicatorAngle = worldAngle - player.yaw;
                damageIndicatorTimer = 0.65f;
                AddScreenShake(0.18f, 0.22f);
                magic.SpawnBurst(it->position, it->color, 6, 3.5f);
                remove = true;
                if (player.hp <= 0.0f) {
                    phase = RunPhase::Defeated;
                    save.Save();
                    ShowMessage("Voce foi derrotado e perdeu o saque da run!", 5.0f);
                }
            }
        }

        if (remove) {
            it = enemyProjectiles.erase(it);
        } else {
            ++it;
        }
    }

    // 6) Portais de extração (Padrão, Relâmpago Leste -200g, Emergência Oeste sem mochila)
    playerInPortal = false;
    int portalType = 0; // 0 = padrão, 1 = relâmpago (x > 50), 2 = emergência (x < -50)
    for (const auto& block : world.blocks) {
        if (block.kind != BlockKind::Portal) continue;
        Vector3 toPortal = Vector3Subtract(player.position, block.center);
        toPortal.y = 0.0f;
        if (Vector3Length(toPortal) <= portalRadius && std::fabs(player.position.y - block.center.y) < 2.2f) {
            playerInPortal = true;
            portalCenter = block.center;
            if (block.center.x > 50.0f) portalType = 1;
            else if (block.center.x < -50.0f) portalType = 2;
            break;
        }
    }
    if (playerInPortal) {
        float dur = (portalType == 1) ? 1.5f : (portalType == 2 ? 2.0f : extractDuration);
        if (portalType == 1 && (save.bankGold + bagGold) < 200) {
            ShowMessage("Portal Relampago exige 200 ouro!", 1.5f);
            extractProgress = 0.0f;
        } else {
            extractProgress += dt / dur;
            if (extractProgress >= 1.0f) {
                extractProgress = 1.0f;
                if (portalType == 1) {
                    if (bagGold >= 200) bagGold -= 200;
                    else { int rem = 200 - bagGold; bagGold = 0; save.bankGold = std::max(0, save.bankGold - rem); }
                }
                if (portalType != 2) {
                    save.bankGold += bagGold;
                    for (const auto& item : backpack.items) {
                        save.AddToStash(item.id, item.quantity);
                    }
                    ShowMessage("Extracao concluida! Saque e itens salvos no bau.", 5.0f);
                } else {
                    ShowMessage("Extracao de Emergencia! Voce escapou vivo sem a mochila.", 5.0f);
                }
                save.totalExtractions++;
                save.Save();
                phase = RunPhase::Extracted;
                openVaultIndex = -1;
                inventoryOpen = false;
            }
        }
    } else {
        extractProgress = std::max(0.0f, extractProgress - dt * 0.6f);
    }
}
