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

static bool MoveEnemyWithCollision(Enemy& e, const World& world, float dx, float dz) {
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

void ExtractionState::SpawnEnemy(EnemyKind kind, const Vector3& a, const Vector3& b) {
    Enemy e{};
    e.kind = kind;
    e.position = a;
    e.patrolA = a;
    e.patrolB = b;
    e.goingToB = true;
    e.strafeSign = ((enemies.size() % 2) == 0) ? 1.0f : -1.0f;

    switch (kind) {
        case EnemyKind::Sentry:
            e.hp = e.maxHp = 65.0f;
            e.radius = 0.55f;
            e.height = 1.85f;
            e.baseSpeed = 3.2f;
            e.preferredDist = 6.5f;
            e.rewardGold = 45;
            break;
        case EnemyKind::Scout:
            e.hp = e.maxHp = 40.0f;
            e.radius = 0.42f;
            e.height = 1.45f;
            e.baseSpeed = 5.4f;
            e.preferredDist = 8.0f;
            e.rewardGold = 60;
            break;
        case EnemyKind::Brute:
            e.hp = e.maxHp = 135.0f;
            e.radius = 0.85f;
            e.height = 2.65f;
            e.baseSpeed = 2.15f;
            e.preferredDist = 5.5f;
            e.rewardGold = 110;
            break;
    }

    enemies.push_back(e);
}

void ExtractionState::ResetRun(bool goToPlaying) {
    phase = goToPlaying ? RunPhase::Playing : RunPhase::Hub;
    vaults.clear();
    enemies.clear();
    enemyProjectiles.clear();

    bagGold = 0;
    enemiesDefeated = 0;
    alarmLevel = 0;
    collapseTimer = maxCollapseTimer;
    extractProgress = 0.0f;
    playerInPortal = false;
    nearClosedVault = false;
    nearOpenedVault = false;
    activeVaultProgress = 0.0f;
    openVaultIndex = -1;
    inventoryOpen = false;
    backpack.Clear();
    backpack.maxSlots = save.GetBackpackMaxSlots();
    statusMessage = "";
    statusTimer = 0.0f;

    // Ilha Central: cofre principal + 2 cofres nas plataformas elevadas
    vaults.push_back({ { 0.0f, 0.9f, -3.5f }, 300, 0.0f, 2.0f, false, true, false, RollVaultLoot(true, false) });
    vaults.push_back({ { -13.5f, 4.1f, -5.5f }, 150, 0.0f, 1.4f, false, false, false, RollVaultLoot(false, false) });
    vaults.push_back({ {  13.5f, 3.3f, -3.5f }, 150, 0.0f, 1.4f, false, false, false, RollVaultLoot(false, false) });

    // Ilha Oeste e Ilha Leste: cofres extras de alto valor
    vaults.push_back({ { -36.5f, 2.1f,  0.0f }, 220, 0.0f, 1.7f, false, false, true, RollVaultLoot(false, true) });
    vaults.push_back({ {  38.0f, 2.4f, -1.0f }, 220, 0.0f, 1.7f, false, false, true, RollVaultLoot(false, true) });

    // Guardas variados nas 3 ilhas
    SpawnEnemy(EnemyKind::Sentry, { -4.5f, 0.0f, -9.5f }, {  4.5f, 0.0f, -9.5f });
    SpawnEnemy(EnemyKind::Scout,  { -8.5f, 0.0f,  5.5f }, { -8.5f, 0.0f, -3.5f });
    SpawnEnemy(EnemyKind::Scout,  {  8.5f, 0.0f, -3.5f }, {  8.5f, 0.0f,  5.5f });

    // Ilha Oeste
    SpawnEnemy(EnemyKind::Brute,  { -35.0f, 0.5f, -4.5f }, { -35.0f, 0.5f, 4.5f });
    SpawnEnemy(EnemyKind::Scout,  { -40.0f, 0.5f,  4.0f }, { -40.0f, 0.5f, -4.0f });

    // Ilha Leste
    SpawnEnemy(EnemyKind::Brute,  { 36.0f, 0.75f,  4.0f }, { 36.0f, 0.75f, -5.0f });
    SpawnEnemy(EnemyKind::Sentry, { 40.5f, 0.75f, -4.0f }, { 40.5f, 0.75f,  2.5f });

    if (goToPlaying) {
        save.totalRuns++;
        save.Save();
        ShowMessage("Explore as 3 ilhas, roube os cofres [F] e extraia!", 3.5f);
    }
}

void ExtractionState::Update(Player& player, const World& world, MagicSystem& magic, float dt) {
    if (statusTimer > 0.0f) {
        statusTimer = std::max(0.0f, statusTimer - dt);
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
                e.hp -= pit->damage * dmgMult;
                e.hitFlashTimer = 0.12f;
                magic.SpawnBurst(pit->position, pit->color, 7, 4.0f);
                if (e.hp <= 0.0f) {
                    e.alive = false;
                    enemiesDefeated++;
                    save.totalKills++;
                    bagGold += e.rewardGold;
                    magic.SpawnBurst(enemyCenter, Color{ 255, 195, 80, 255 }, 16, 5.5f);
                }
                hitEnemy = true;
                break;
            }
        }
        if (hitEnemy) {
            pit = magic.projectiles.erase(pit);
        } else {
            ++pit;
        }
    }

    // 3) Empurrão de inimigos por ondas de choque gravitacionais (com colisão AABB)
    for (const auto& wave : magic.shockwaves) {
        if (wave.lifetime > wave.maxLifetime - 0.08f) {
            for (auto& e : enemies) {
                if (!e.alive) continue;
                Vector3 diff = Vector3Subtract(e.position, wave.center);
                diff.y = 0.0f;
                float dist = Vector3Length(diff);
                if (dist > 0.01f && dist < wave.maxRadius) {
                    float resist = (e.kind == EnemyKind::Brute) ? 0.35f : 1.0f;
                    Vector3 push = Vector3Scale(diff, (4.5f * resist * dt * 10.0f) / dist);
                    MoveEnemyWithCollision(e, world, push.x, push.z);
                    e.hitFlashTimer = 0.12f;
                }
            }
        }
    }

    // 4) IA aprimorada dos inimigos (colisão AABB, strafing, desvio de obstáculo e linha de visão)
    const float detectRange = 13.0f + alarmLevel * 3.0f;
    for (auto& e : enemies) {
        if (!e.alive) continue;
        e.hitFlashTimer = std::max(0.0f, e.hitFlashTimer - dt);
        e.attackCooldown = std::max(0.0f, e.attackCooldown - dt);
        e.strafeTimer -= dt;
        if (e.strafeTimer <= 0.0f) {
            e.strafeSign = -e.strafeSign;
            e.strafeTimer = (e.kind == EnemyKind::Scout) ? 1.4f : 2.6f;
        }

        Vector3 toPlayer = Vector3Subtract(player.position, e.position);
        float verticalDiff = std::fabs(toPlayer.y);
        toPlayer.y = 0.0f;
        float distToPlayer = Vector3Length(toPlayer);

        if (distToPlayer <= detectRange && verticalDiff < 5.0f) {
            Vector3 dir = (distToPlayer > 0.01f) ? Vector3Scale(toPlayer, 1.0f / distToPlayer) : Vector3{ 0.0f, 0.0f, 1.0f };
            Vector3 side{ -dir.z * e.strafeSign, 0.0f, dir.x * e.strafeSign };
            float speed = e.baseSpeed + alarmLevel * 0.4f;

            Vector3 moveVec{ 0.0f, 0.0f, 0.0f };
            if (distToPlayer > e.preferredDist + 1.0f) {
                moveVec = Vector3Add(moveVec, dir);
            } else if (distToPlayer < e.preferredDist - 2.0f && e.kind != EnemyKind::Brute) {
                moveVec = Vector3Subtract(moveVec, Vector3Scale(dir, 0.7f));
            }
            // Strafing mais intenso para Batedores
            float strafeWeight = (e.kind == EnemyKind::Scout) ? 1.0f : 0.45f;
            moveVec = Vector3Add(moveVec, Vector3Scale(side, strafeWeight));

            if (Vector3LengthSqr(moveVec) > 0.0001f) {
                moveVec = Vector3Scale(Vector3Normalize(moveVec), speed * dt);
                if (MoveEnemyWithCollision(e, world, moveVec.x, moveVec.z)) {
                    // Se bateu em um obstáculo, tenta contornar lateralmente
                    MoveEnemyWithCollision(e, world, side.x * speed * dt, side.z * speed * dt);
                }
            }

            // Só atira se tiver linha de visão limpa
            Vector3 spawnPos = Vector3Add(e.position, Vector3{ 0.0f, e.height * 0.68f, 0.0f });
            Vector3 targetPos = Vector3Add(player.position, Vector3{ 0.0f, 1.05f, 0.0f });
            if (e.attackCooldown <= 0.0f && HasLineOfSight(world, spawnPos, targetPos)) {
                Vector3 shotDir = Vector3Normalize(Vector3Subtract(targetPos, spawnPos));
                if (e.kind == EnemyKind::Scout) {
                    e.attackCooldown = std::max(0.7f, 1.25f - alarmLevel * 0.12f);
                    enemyProjectiles.push_back({ spawnPos, Vector3Scale(shotDir, 19.5f), 0.18f, 9.0f, 2.8f, { 255, 165, 55, 255 } });
                } else if (e.kind == EnemyKind::Brute) {
                    e.attackCooldown = std::max(1.8f, 2.6f - alarmLevel * 0.2f);
                    const float angles[3] = { -0.18f, 0.0f, 0.18f };
                    for (float a : angles) {
                        float cs = std::cos(a);
                        float sn = std::sin(a);
                        Vector3 spread{ shotDir.x * cs - shotDir.z * sn, shotDir.y, shotDir.x * sn + shotDir.z * cs };
                        enemyProjectiles.push_back({ spawnPos, Vector3Scale(spread, 13.5f), 0.30f, 16.0f, 3.2f, { 215, 40, 120, 255 } });
                    }
                } else {
                    e.attackCooldown = std::max(1.1f, 1.9f - alarmLevel * 0.2f);
                    enemyProjectiles.push_back({ spawnPos, Vector3Scale(shotDir, 15.5f), 0.24f, 12.0f + alarmLevel * 2.0f, 3.2f, { 255, 58, 88, 255 } });
                }
            }
        } else {
            Vector3 target = e.goingToB ? e.patrolB : e.patrolA;
            Vector3 toTarget = Vector3Subtract(target, e.position);
            toTarget.y = 0.0f;
            float dist = Vector3Length(toTarget);
            if (dist < 0.45f) {
                e.goingToB = !e.goingToB;
            } else {
                Vector3 dir = Vector3Scale(toTarget, 1.0f / dist);
                if (MoveEnemyWithCollision(e, world, dir.x * (e.baseSpeed * 0.65f) * dt, dir.z * (e.baseSpeed * 0.65f) * dt)) {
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
            player.hp = std::max(0.0f, player.hp - it->damage);
            magic.SpawnBurst(it->position, it->color, 6, 3.5f);
            remove = true;
            if (player.hp <= 0.0f) {
                phase = RunPhase::Defeated;
                save.Save();
                ShowMessage("Voce foi derrotado e perdeu o saque da run!", 5.0f);
            }
        }

        if (remove) {
            it = enemyProjectiles.erase(it);
        } else {
            ++it;
        }
    }

    // 6) Portal de extração
    Vector3 toPortal = Vector3Subtract(player.position, portalCenter);
    toPortal.y = 0.0f;
    playerInPortal = (Vector3Length(toPortal) <= portalRadius && std::fabs(player.position.y - portalCenter.y) < 2.2f);
    if (playerInPortal) {
        extractProgress += dt / extractDuration;
        if (extractProgress >= 1.0f) {
            extractProgress = 1.0f;
            save.bankGold += bagGold;
            for (const auto& item : backpack.items) {
                save.AddToStash(item.id, item.quantity);
            }
            save.totalExtractions++;
            save.Save();
            phase = RunPhase::Extracted;
            openVaultIndex = -1;
            inventoryOpen = false;
            ShowMessage("Extracao concluida! Saque e itens salvos no bau.", 5.0f);
        }
    } else {
        extractProgress = std::max(0.0f, extractProgress - dt * 0.6f);
    }
}
