#include "extraction_state.h"
#include "../data/game_catalog.h"
#include "../events/game_events.h"
#include "engine/servers/physics_queries.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

bool HasLineOfSight(const World& world, const Vector3& from, const Vector3& to) {
    const Vector3 diff = Vector3Subtract(to, from);
    const float dist = Vector3Length(diff);
    if (dist <= 0.05f) return true;
    const Ray ray{ from, Vector3Scale(diff, 1.0f / dist) };
    for (const auto& block : world.blocks) {
        if (block.kind == BlockKind::Portal || block.kind == BlockKind::Floor) continue;
        const RayCollision hit = GetRayCollisionBox(ray, block.GetBounds());
        if (hit.hit && hit.distance >= 0.0f && hit.distance < dist - 0.35f) {
            return false;
        }
    }
    return true;
}

bool HasGroundAt(const World& world, float x, float z, float footY) {
    for (const auto& block : world.blocks) {
        if (block.kind == BlockKind::Portal) continue;
        const BoundingBox bb = block.GetBounds();
        if (x >= bb.min.x - 0.15f && x <= bb.max.x + 0.15f &&
            z >= bb.min.z - 0.15f && z <= bb.max.z + 0.15f &&
            bb.max.y >= footY - 1.4f && bb.max.y <= footY + 0.6f) {
            return true;
        }
    }
    return false;
}

bool MoveEnemyWithCollision(Enemy& e, const World& world, float dx, float dz, bool avoidLedge) {
    if (avoidLedge && e.grounded) {
        if (!HasGroundAt(world, e.position.x + dx, e.position.z + dz, e.position.y)) {
            return true;
        }
    }

    bool blocked = false;
    e.position.x += dx;
    BoundingBox eb = e.GetBounds();
    for (const auto& block : world.blocks) {
        if (block.kind == BlockKind::Portal || block.kind == BlockKind::Floor) continue;
        const BoundingBox bb = block.GetBounds();
        if (engine::physics::OverlapsAABB(eb, bb)) {
            e.position.x = (dx > 0.0f) ? (bb.min.x - e.radius) : (bb.max.x + e.radius);
            blocked = true;
            eb = e.GetBounds();
        }
    }

    e.position.z += dz;
    eb = e.GetBounds();
    for (const auto& block : world.blocks) {
        if (block.kind == BlockKind::Portal || block.kind == BlockKind::Floor) continue;
        const BoundingBox bb = block.GetBounds();
        if (engine::physics::OverlapsAABB(eb, bb)) {
            e.position.z = (dz > 0.0f) ? (bb.min.z - e.radius) : (bb.max.z + e.radius);
            blocked = true;
            eb = e.GetBounds();
        }
    }

    return blocked;
}

} // namespace

BoundingBox Vault::GetBounds() const {
    const float baseY = position.y - 0.35f;
    const float hx = isMain ? 0.88f : 0.66f;
    const float hz = isMain ? 0.66f : 0.40f;
    const float h  = isMain ? 1.16f : 0.74f;
    return BoundingBox{
        { position.x - hx, baseY,     position.z - hz },
        { position.x + hx, baseY + h, position.z + hz }
    };
}

BoundingBox Enemy::GetBounds() const {
    return engine::physics::MakeActorBounds(position, radius, height);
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
    damageNumbers.Push(dn);

    hitmarkerTimer = killed ? 0.24f : 0.14f;
    hitmarkerKill = killed;
    if (killed) {
        AddScreenShake(0.14f, 0.16f);
    }
    if (events_) {
        events_->Publish(EvDamageDealt{ pos, damage, dn.color, killed });
    }
}

void ExtractionState::AddScreenShake(float intensity, float duration) {
    if (intensity > screenShakeIntensity || screenShakeTimer <= 0.0f) {
        screenShakeIntensity = intensity;
    }
    screenShakeTimer = std::max(screenShakeTimer, duration);
}

void ExtractionState::SpawnEnemy(EnemyKind kind, const Vector3& a, const Vector3& b) {
    const EnemyArchetypeDef& arch = GetEnemyArchetype(kind);

    Enemy e{};
    e.kind          = kind;
    e.position      = a;
    e.patrolA       = a;
    e.patrolB       = b;
    e.goingToB      = true;
    e.velocityY     = 0.0f;
    e.grounded      = true;
    e.strafeSign    = ((enemies.size() % 2) == 0) ? 1.0f : -1.0f;
    e.strafeTimer   = arch.strafePeriod;
    e.hp            = arch.baseHp * enemyHpScale;
    e.maxHp         = e.hp;
    e.radius        = arch.radius;
    e.height        = arch.height;
    e.baseSpeed     = arch.baseSpeed;
    e.preferredDist = arch.preferredDist;
    e.rewardGold    = static_cast<int>(arch.rewardGold * enemyGoldScale);

    enemies.push_back(e);
}

void ExtractionState::ResetRun(bool goToPlaying, ContractId contract, float worldPower, int playerCount) {
    activeContract = contract;
    phase = goToPlaying ? RunPhase::Playing : RunPhase::Hub;

    const ContractDef& contractDef = GetContractDef(contract);
    const float localPower = static_cast<float>(save.damageLevel) * 1.0f
                           + static_cast<float>(save.hpLevel) * 0.5f
                           + static_cast<float>(save.manaLevel) * 0.4f
                           + (save.equippedGrimoireId >= 0 ? 2.0f : 0.0f);
    activeWorldPower = (worldPower >= 0.0f) ? worldPower : localPower;
    const int safePlayers = (playerCount < 1) ? 1 : playerCount;
    const float playerCountMult = 1.0f + static_cast<float>(safePlayers - 1) * 0.25f;

    enemyHpScale   = contractDef.difficultyMult * playerCountMult * (1.0f + std::pow(activeWorldPower, 0.78f) * 0.14f);
    enemyDmgScale  = contractDef.difficultyMult * (1.0f + std::pow(activeWorldPower, 0.55f) * 0.08f);
    enemyGoldScale = (1.0f + activeWorldPower * 0.06f) * (1.0f + static_cast<float>(safePlayers - 1) * 0.15f);

    vaults.clear();
    enemies.clear();
    enemyProjectiles.Clear();
    damageNumbers.Clear();
    killFeed.clear();

    bagGold = 0;
    enemiesDefeated = 0;
    alarmLevel = 0;
    runElapsedTime = 0.0f;
    totalDamageDealt = 0.0f;
    dynamicEventTimer = 75.0f;
    eclipseTimer = 0.0f;
    damageIndicatorTimer = 0.0f;
    collapseTimer = contractDef.collapseDurationSec;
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
        if (!isMain) {
            pos.x += ((static_cast<float>(std::rand() % 100) / 100.0f) - 0.5f) * 1.4f;
            pos.z += ((static_cast<float>(std::rand() % 100) / 100.0f) - 0.5f) * 1.4f;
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

    portalCenter = Vector3{ 0.0f, 0.1f, 14.0f };
    if (contract == ContractId::WindRuins) {
        vaults.push_back(makeVault({   0.0f, 0.35f, -5.0f }, 300, 2.0f, true, false));
        vaults.push_back(makeVault({ -12.0f, 2.15f, -6.5f }, 160, 1.4f, false, false));
        vaults.push_back(makeVault({  12.0f, 1.85f, -5.5f }, 160, 1.4f, false, false));
        vaults.push_back(makeVault({ -42.0f, 0.60f,  0.0f }, 220, 1.7f, false, true));
        vaults.push_back(makeVault({  42.0f, 0.60f, -1.0f }, 220, 1.7f, false, true));

        SpawnEnemy(EnemyKind::Sentry, {  -4.5f, 0.0f, -9.5f }, {   4.5f, 0.0f, -9.5f });
        SpawnEnemy(EnemyKind::Scout,  {  -8.5f, 0.0f,  5.5f }, {  -8.5f, 0.0f, -3.5f });
        SpawnEnemy(EnemyKind::Scout,  {   8.5f, 0.0f, -3.5f }, {   8.5f, 0.0f,  5.5f });
        SpawnEnemy(EnemyKind::Brute,  { -40.0f, 0.25f, -4.5f }, { -40.0f, 0.25f, 4.5f });
        SpawnEnemy(EnemyKind::Scout,  { -45.0f, 0.25f,  4.0f }, { -45.0f, 0.25f, -4.0f });
        SpawnEnemy(EnemyKind::Brute,  {  40.0f, 0.25f,  4.0f }, {  40.0f, 0.25f, -5.0f });
        SpawnEnemy(EnemyKind::Sentry, {  45.5f, 0.25f, -4.0f }, {  45.5f, 0.25f,  2.5f });
    } else if (contract == ContractId::SolarTower) {
        vaults.push_back(makeVault({   0.0f, 0.35f,  8.0f }, 360, 2.0f, true, true));
        vaults.push_back(makeVault({   4.0f, 2.35f,  1.5f }, 220, 1.6f, false, true));
        vaults.push_back(makeVault({   0.0f, 6.75f, -2.0f }, 480, 2.2f, true, true));
        vaults.push_back(makeVault({ -42.0f, 0.60f,  0.0f }, 240, 1.6f, false, true));
        vaults.push_back(makeVault({  42.0f, 0.60f,  0.0f }, 240, 1.6f, false, true));

        SpawnEnemy(EnemyKind::Sentry, { -6.0f, 0.0f, -8.0f }, {  6.0f, 0.0f, -8.0f });
        SpawnEnemy(EnemyKind::Scout,  {  8.0f, 0.0f,  4.0f }, {  8.0f, 0.0f, -5.0f });
        SpawnEnemy(EnemyKind::Brute,  {  0.0f, 6.4f, -2.0f }, {  1.5f, 6.4f, -2.0f });
        SpawnEnemy(EnemyKind::Sentry, { -42.0f, 0.25f, -4.0f }, { -42.0f, 0.25f, 4.0f });
        SpawnEnemy(EnemyKind::Sentry, {  42.0f, 0.25f, -4.0f }, {  42.0f, 0.25f, 4.0f });
    } else {
        vaults.push_back(makeVault({   0.0f, 0.55f,  -8.0f }, 450, 2.0f, true, true));
        vaults.push_back(makeVault({ -26.0f, 1.10f,  -6.0f }, 320, 1.7f, false, true));
        vaults.push_back(makeVault({  26.0f, 1.10f,  -6.0f }, 320, 1.7f, false, true));
        vaults.push_back(makeVault({   0.0f, 1.35f, -25.0f }, 520, 2.2f, true, true));

        SpawnEnemy(EnemyKind::Scout,  {  -3.5f, 0.2f,  -8.0f }, {   3.5f, 0.2f,  -8.0f });
        SpawnEnemy(EnemyKind::Brute,  { -26.0f, 0.75f, -3.5f }, { -26.0f, 0.75f, -8.5f });
        SpawnEnemy(EnemyKind::Brute,  {  26.0f, 0.75f, -3.5f }, {  26.0f, 0.75f, -8.5f });
        SpawnEnemy(EnemyKind::Sentry, {   0.0f, 1.0f, -23.0f }, {   0.0f, 1.0f, -27.0f });
    }

    // Arquipélago Expandido
    vaults.push_back(makeVault({    0.0f, 1.85f, -112.0f }, 420, 2.2f, true,  true));
    vaults.push_back(makeVault({  -12.0f, 1.85f, -104.0f }, 220, 1.6f, false, true));
    vaults.push_back(makeVault({   12.0f, 1.85f, -104.0f }, 220, 1.6f, false, true));
    vaults.push_back(makeVault({ -113.0f, 2.05f,  -24.0f }, 240, 1.6f, false, true));
    vaults.push_back(makeVault({ -102.0f, 0.85f,  -14.0f }, 180, 1.5f, false, false));
    vaults.push_back(makeVault({  108.0f, 1.15f,  -28.0f }, 220, 1.5f, false, true));
    vaults.push_back(makeVault({  102.0f, 1.15f,  -14.0f }, 180, 1.5f, false, false));
    vaults.push_back(makeVault({  -84.0f, 0.35f,   84.0f }, 190, 1.5f, false, false));
    vaults.push_back(makeVault({   84.0f, 0.85f,   84.0f }, 190, 1.5f, false, false));
    vaults.push_back(makeVault({ -105.0f, 3.35f, -108.0f }, 380, 1.9f, true,  true));
    vaults.push_back(makeVault({  105.0f, 3.35f, -108.0f }, 380, 1.9f, true,  true));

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
        activeModifier = static_cast<RunModifier>(std::rand() % static_cast<int>(RunModifier::Count));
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
        ShowMessage(TextFormat("%s  |  Evento: %s", contractDef.name, GetModifierName(activeModifier)), 4.0f);
    } else {
        activeModifier = RunModifier::None;
    }
}

void ExtractionState::UpdateVisuals(float dt) {
    if (statusTimer > 0.0f) statusTimer = std::max(0.0f, statusTimer - dt);
    if (hitmarkerTimer > 0.0f) hitmarkerTimer = std::max(0.0f, hitmarkerTimer - dt);
    if (screenShakeTimer > 0.0f) screenShakeTimer = std::max(0.0f, screenShakeTimer - dt);
    if (damageIndicatorTimer > 0.0f) damageIndicatorTimer = std::max(0.0f, damageIndicatorTimer - dt);

    for (size_t i = 0; i < damageNumbers.Size();) {
        DamageNumber& dn = damageNumbers[i];
        dn.position.y += 1.35f * dt;
        dn.lifetime -= dt;
        if (dn.lifetime <= 0.0f) {
            damageNumbers.EraseSwap(i);
        } else {
            ++i;
        }
    }

    for (auto it = killFeed.begin(); it != killFeed.end();) {
        it->lifetime -= dt;
        if (it->lifetime <= 0.0f) it = killFeed.erase(it);
        else ++it;
    }
}

void ExtractionState::FixedUpdate(Player& player, const World& world, MagicSystem& magic,
                                  const GameplayInputIntent& input, float dt) {
    if (phase != RunPhase::Playing) return;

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

    collapseTimer -= dt;
    if (collapseTimer <= 0.0f) {
        collapseTimer = 0.0f;
        phase = RunPhase::Defeated;
        save.Save();
        ShowMessage("O Colapso Arcano te alcancou!", 5.0f);
        if (events_) events_->Publish(EvRunEnded{ false, false });
        return;
    }

    // 1) Cofres (colisão AABB + destrancamento)
    nearClosedVault = false;
    nearOpenedVault = false;
    activeVaultProgress = 0.0f;
    for (int i = 0; i < static_cast<int>(vaults.size()); ++i) {
        auto& v = vaults[i];
        const BoundingBox vb = v.GetBounds();
        const BoundingBox pb = player.GetBounds();
        if (engine::physics::OverlapsAABB(pb, vb)) {
            const float overTop = vb.max.y - pb.min.y;
            if (overTop > 0.0f && overTop <= 0.38f && player.velocity.y <= 0.0f) {
                player.position.y = vb.max.y;
                player.velocity.y = 0.0f;
                player.grounded = true;
            } else {
                const float overlapLeft  = pb.max.x - vb.min.x;
                const float overlapRight = vb.max.x - pb.min.x;
                const float overlapFront = pb.max.z - vb.min.z;
                const float overlapBack  = vb.max.z - pb.min.z;
                if (std::min(overlapLeft, overlapRight) < std::min(overlapFront, overlapBack)) {
                    player.position.x += (overlapLeft < overlapRight) ? -overlapLeft : overlapRight;
                } else {
                    player.position.z += (overlapFront < overlapBack) ? -overlapFront : overlapBack;
                }
            }
        }

        if (Vector3Distance(player.position, v.position) <= 3.6f) {
            if (v.opened) {
                nearOpenedVault = true;
                if (input.interactPressed && openVaultIndex == -1) {
                    openVaultIndex = i;
                    inventoryOpen = true;
                }
            } else {
                nearClosedVault = true;
                if (input.interactDown && openVaultIndex == -1) {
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
                        if (events_) {
                            events_->Publish(EvVaultOpened{ i, v.position, v.isMain, v.rewardGold });
                        }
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

    // 2) Colisão de projéteis do jogador com baús e cilindros dos inimigos (swap-and-pop O(1))
    const float dmgMult = save.GetDamageMultiplier();
    for (size_t pi = 0; pi < magic.projectiles.Size();) {
        const Projectile proj = magic.projectiles[pi];
        bool hitVault = false;
        for (const auto& v : vaults) {
            if (CheckCollisionBoxSphere(v.GetBounds(), proj.position, proj.radius)) {
                magic.SpawnBurst(proj.position, proj.color, 6, 3.5f);
                hitVault = true;
                break;
            }
        }
        if (hitVault) {
            magic.projectiles.EraseSwap(pi);
            continue;
        }

        bool consumeProj = false;
        for (auto& e : enemies) {
            if (!e.alive) continue;
            if (engine::physics::OverlapsVerticalCylinderSphere(e.position, e.radius, e.height, proj.position, proj.radius)) {
                const EnemyArchetypeDef& arch = GetEnemyArchetype(e.kind);
                const float dealt = proj.damage * dmgMult;
                e.hp -= dealt;
                totalDamageDealt += dealt;
                e.hitFlashTimer = 0.12f;

                if (proj.knockback > 0.0f) {
                    const Vector3 pushDir = Vector3Normalize(Vector3{ proj.velocity.x, 0.0f, proj.velocity.z });
                    MoveEnemyWithCollision(e, world,
                                           pushDir.x * proj.knockback * 0.22f * arch.knockbackResist,
                                           pushDir.z * proj.knockback * 0.22f * arch.knockbackResist, false);
                }
                if (proj.splashRadius > 0.0f) {
                    magic.shockwaves.Push(Shockwave{ proj.position, 0.5f, proj.splashRadius, 0.28f, 0.28f, proj.color });
                }
                magic.SpawnBurst(proj.position, proj.color, proj.charged ? 14 : 7, proj.charged ? 5.2f : 4.0f);

                bool killed = false;
                if (e.hp <= 0.0f) {
                    e.alive = false;
                    killed = true;
                    enemiesDefeated++;
                    save.totalKills++;
                    bagGold += e.rewardGold;
                    const Vector3 enemyCenter = Vector3Add(e.position, Vector3{ 0.0f, e.height * 0.5f, 0.0f });
                    magic.SpawnBurst(enemyCenter, Color{ 255, 195, 80, 255 }, 16, 5.5f);
                    AddKillFeed(TextFormat("Voce derrotou %s (+%dg)", arch.displayName, e.rewardGold), Color{ 255, 225, 130, 255 });
                }
                TriggerHitFeedback(Vector3Add(e.position, Vector3{ 0.0f, e.height + 0.25f, 0.0f }), dealt, proj.color, killed);
                consumeProj = !proj.piercing;
                if (consumeProj) break;
            }
        }

        if (consumeProj) {
            magic.projectiles.EraseSwap(pi);
        } else {
            ++pi;
        }
    }

    // 3) Ondas de choque gravitacionais
    for (const auto& wave : magic.shockwaves) {
        if (wave.lifetime > wave.maxLifetime - 0.08f) {
            for (auto& e : enemies) {
                if (!e.alive) continue;
                Vector3 diff = Vector3Subtract(e.position, wave.center);
                diff.y = 0.0f;
                const float dist = Vector3Length(diff);
                if (dist > 0.01f && dist < wave.maxRadius) {
                    const float resist = GetEnemyArchetype(e.kind).knockbackResist;
                    const Vector3 push = Vector3Scale(diff, (5.5f * resist * dt * 10.0f) / dist);
                    MoveEnemyWithCollision(e, world, push.x, push.z, false);
                    e.hitFlashTimer = 0.12f;
                }
            }
        }
    }

    // 4) IA dos inimigos + gravidade real + ataque
    const float detectRange = (extractProgress > 0.0f ? 28.0f : 13.0f) + alarmLevel * 3.0f;
    for (auto& e : enemies) {
        if (!e.alive) continue;
        if (Vector3Distance(e.position, player.position) > 95.0f) continue;

        const EnemyArchetypeDef& arch = GetEnemyArchetype(e.kind);
        e.hitFlashTimer  = std::max(0.0f, e.hitFlashTimer - dt);
        e.attackCooldown = std::max(0.0f, e.attackCooldown - dt);
        e.strafeTimer -= dt;
        if (e.strafeTimer <= 0.0f) {
            e.strafeSign = -e.strafeSign;
            e.strafeTimer = arch.strafePeriod;
        }

        e.velocityY -= 20.0f * dt;
        e.position.y += e.velocityY * dt;
        e.grounded = false;
        BoundingBox eb = e.GetBounds();
        for (const auto& block : world.blocks) {
            if (block.kind == BlockKind::Portal) continue;
            const BoundingBox bb = block.GetBounds();
            if (engine::physics::OverlapsAABB(eb, bb) && e.velocityY <= 0.0f && (eb.min.y >= bb.max.y - 1.2f)) {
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
            const int bonusGold = static_cast<int>(e.rewardGold * 1.5f);
            bagGold += bonusGold;
            AddKillFeed(TextFormat("Queda no Abismo! %s (+%dg)", arch.displayName, bonusGold), Color{ 120, 235, 255, 255 });
            continue;
        }

        Vector3 toPlayer = Vector3Subtract(player.position, e.position);
        const float verticalDiff = std::fabs(toPlayer.y);
        toPlayer.y = 0.0f;
        const float distToPlayer = Vector3Length(toPlayer);

        if (e.grounded && distToPlayer <= detectRange && verticalDiff < 5.0f) {
            const Vector3 dir = (distToPlayer > 0.01f) ? Vector3Scale(toPlayer, 1.0f / distToPlayer) : Vector3{ 0.0f, 0.0f, 1.0f };
            const Vector3 side{ -dir.z * e.strafeSign, 0.0f, dir.x * e.strafeSign };
            const float speed = e.baseSpeed + alarmLevel * 0.25f;

            Vector3 moveVec{ 0.0f, 0.0f, 0.0f };
            if (distToPlayer > e.preferredDist + 1.0f) {
                moveVec = Vector3Add(moveVec, dir);
            } else if (distToPlayer < e.preferredDist - 2.0f && e.kind != EnemyKind::Brute) {
                moveVec = Vector3Subtract(moveVec, Vector3Scale(dir, 0.7f));
            }
            moveVec = Vector3Add(moveVec, Vector3Scale(side, arch.strafeWeight));

            if (Vector3LengthSqr(moveVec) > 0.0001f) {
                moveVec = Vector3Scale(Vector3Normalize(moveVec), speed * dt);
                if (MoveEnemyWithCollision(e, world, moveVec.x, moveVec.z, true)) {
                    MoveEnemyWithCollision(e, world, side.x * speed * dt, side.z * speed * dt, true);
                }
            }

            const Vector3 spawnPos  = Vector3Add(e.position, Vector3{ 0.0f, e.height * 0.68f, 0.0f });
            const Vector3 targetPos = Vector3Add(player.position, Vector3{ 0.0f, 1.05f, 0.0f });
            if (e.attackCooldown <= 0.0f && HasLineOfSight(world, spawnPos, targetPos)) {
                const Vector3 shotDir = Vector3Normalize(Vector3Subtract(targetPos, spawnPos));
                if (e.kind == EnemyKind::Scout) {
                    e.attackCooldown = std::max(0.7f, 1.25f - alarmLevel * 0.12f);
                    enemyProjectiles.Push({ spawnPos, Vector3Scale(shotDir, 19.5f), 0.18f, 9.0f * enemyDmgScale, 2.8f, { 255, 165, 55, 255 } });
                } else if (e.kind == EnemyKind::Brute || e.kind == EnemyKind::Boss) {
                    const bool bossPhase2 = (e.kind == EnemyKind::Boss && e.hp < e.maxHp * 0.5f);
                    e.attackCooldown = bossPhase2 ? 1.35f : std::max(1.8f, 2.6f - alarmLevel * 0.2f);
                    const int shots = (e.kind == EnemyKind::Boss) ? (bossPhase2 ? 5 : 3) : 3;
                    for (int si = 0; si < shots; ++si) {
                        const float a = (static_cast<float>(si) - (shots - 1) * 0.5f) * 0.16f;
                        const float cs = std::cos(a);
                        const float sn = std::sin(a);
                        const Vector3 spread{ shotDir.x * cs - shotDir.z * sn, shotDir.y, shotDir.x * sn + shotDir.z * cs };
                        const Color orbCol = (e.kind == EnemyKind::Boss) ? Color{ 255, 200, 65, 255 } : Color{ 215, 40, 120, 255 };
                        const float baseD = (e.kind == EnemyKind::Boss) ? 18.0f : 16.0f;
                        enemyProjectiles.Push({ spawnPos, Vector3Scale(spread, 14.5f), 0.30f, baseD * enemyDmgScale, 3.2f, orbCol });
                    }
                } else {
                    e.attackCooldown = std::max(1.1f, 1.9f - alarmLevel * 0.2f);
                    enemyProjectiles.Push({ spawnPos, Vector3Scale(shotDir, 15.5f), 0.24f, (12.0f + alarmLevel * 2.0f) * enemyDmgScale, 3.2f, { 255, 58, 88, 255 } });
                }
            }
        } else if (e.grounded) {
            const Vector3 target = e.goingToB ? e.patrolB : e.patrolA;
            Vector3 toTarget = Vector3Subtract(target, e.position);
            toTarget.y = 0.0f;
            const float dist = Vector3Length(toTarget);
            if (dist < 0.45f) {
                e.goingToB = !e.goingToB;
            } else {
                const Vector3 dir = Vector3Scale(toTarget, 1.0f / dist);
                if (MoveEnemyWithCollision(e, world, dir.x * (e.baseSpeed * 0.65f) * dt, dir.z * (e.baseSpeed * 0.65f) * dt, true)) {
                    e.goingToB = !e.goingToB;
                }
            }
        }
    }

    // 5) Projéteis inimigos (swap-and-pop O(1) + Parry Arcano)
    const float hitPad = (player.parryTimer > 0.0f) ? 0.22f : 0.04f;
    const float playerDmgMult = GetClassDef(player.activeClass).damageTakenMult;
    for (size_t i = 0; i < enemyProjectiles.Size();) {
        EnemyProjectile& ep = enemyProjectiles[i];
        ep.lifetime -= dt;
        const Vector3 prevPos = ep.position;
        ep.position = Vector3Add(ep.position, Vector3Scale(ep.velocity, dt));

        bool remove = (ep.lifetime <= 0.0f);
        if (!remove && !HasLineOfSight(world, prevPos, ep.position)) {
            magic.SpawnBurst(ep.position, ep.color, 4, 2.5f);
            remove = true;
        }
        for (const auto& v : vaults) {
            if (!remove && CheckCollisionBoxSphere(v.GetBounds(), ep.position, ep.radius)) {
                magic.SpawnBurst(ep.position, ep.color, 4, 2.5f);
                remove = true;
            }
        }

        if (!remove && engine::physics::OverlapsVerticalCylinderSphere(
                           player.position, Player::kRadius, Player::kHeight, ep.position, ep.radius, hitPad)) {
            if (player.parryTimer > 0.0f) {
                Projectile reflected{};
                reflected.position   = ep.position;
                reflected.velocity   = Vector3Scale(ep.velocity, -1.6f);
                reflected.radius     = ep.radius * 1.35f;
                reflected.lifetime   = 2.5f;
                reflected.damage     = ep.damage * 2.0f;
                reflected.knockback  = 4.5f;
                reflected.charged    = true;
                reflected.color      = GOLD;
                reflected.ownerClass = player.activeClass;
                magic.projectiles.Push(reflected);
                magic.SpawnBurst(ep.position, GOLD, 14, 5.0f);
                AddScreenShake(0.10f, 0.12f);
                ShowMessage("PARRY ARCANO! Projetil refletido (2x dano)!", 1.8f);
                hitmarkerTimer = 0.24f;
                hitmarkerKill = true;
                if (events_) {
                    events_->Publish(EvDamageDealt{ ep.position, reflected.damage, GOLD, true });
                }
                remove = true;
            } else {
                const float dmgTaken = ep.damage * playerDmgMult;
                player.hp = std::max(0.0f, player.hp - dmgTaken);
                const Vector3 fromDir = Vector3Subtract(ep.position, player.position);
                damageIndicatorAngle = std::atan2(fromDir.x, -fromDir.z) - player.yaw;
                damageIndicatorTimer = 0.65f;
                AddScreenShake(0.18f, 0.22f);
                magic.SpawnBurst(ep.position, ep.color, 6, 3.5f);
                remove = true;
                if (player.hp <= 0.0f) {
                    phase = RunPhase::Defeated;
                    save.Save();
                    ShowMessage("Voce foi derrotado e perdeu o saque da run!", 5.0f);
                    if (events_) events_->Publish(EvRunEnded{ false, false });
                }
            }
        }

        if (remove) {
            enemyProjectiles.EraseSwap(i);
        } else {
            ++i;
        }
    }

    // 6) Portais de extração
    playerInPortal = false;
    int portalType = 0;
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
        const float dur = (portalType == 1) ? 1.5f : (portalType == 2 ? 2.0f : extractDuration);
        if (portalType == 1 && (save.bankGold + bagGold) < 200) {
            ShowMessage("Portal Relampago exige 200 ouro!", 1.5f);
            extractProgress = 0.0f;
        } else {
            extractProgress += dt / dur;
            if (extractProgress >= 1.0f) {
                extractProgress = 1.0f;
                if (portalType == 1) {
                    if (bagGold >= 200) bagGold -= 200;
                    else { const int rem = 200 - bagGold; bagGold = 0; save.bankGold = std::max(0, save.bankGold - rem); }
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
                if (events_) events_->Publish(EvRunEnded{ true, portalType == 2 });
            }
        }
    } else {
        extractProgress = std::max(0.0f, extractProgress - dt * 0.6f);
    }
}
