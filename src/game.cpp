#include "game.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>

void ExtractionState::ShowMessage(const char* msg, float duration) {
    statusMessage = msg;
    statusTimer = duration;
}

void ExtractionState::SpawnEnemy(const Vector3& a, const Vector3& b, float hp) {
    Enemy e{};
    e.position = a;
    e.patrolA = a;
    e.patrolB = b;
    e.goingToB = true;
    e.hp = hp;
    e.maxHp = hp;
    enemies.push_back(e);
}

void ExtractionState::ResetRun() {
    phase = RunPhase::Playing;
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
    activeVaultProgress = 0.0f;
    statusMessage = "";
    statusTimer = 0.0f;

    // Cofre principal (frente do bloco dourado)
    vaults.push_back({ { 0.0f, 0.9f, -4.0f }, 300, 0.0f, 2.0f, false, true });
    // Cofres menores nas plataformas elevadas (incentiva Ponte de Luz / Salto Gravitacional)
    vaults.push_back({ { -13.5f, 4.1f, -5.5f }, 150, 0.0f, 1.4f, false, false });
    vaults.push_back({ {  13.5f, 3.3f, -3.5f }, 150, 0.0f, 1.4f, false, false });

    // Guardas/Golens iniciais em patrulha
    SpawnEnemy({ -4.5f, 0.0f, -8.5f }, {  4.5f, 0.0f, -8.5f }, 75.0f);
    SpawnEnemy({ -8.0f, 0.0f,  5.0f }, { -8.0f, 0.0f, -3.0f }, 55.0f);
    SpawnEnemy({  8.0f, 0.0f, -3.0f }, {  8.0f, 0.0f,  5.0f }, 55.0f);

    ShowMessage("Roube os cofres [F] e extraia no portal azul!", 3.5f);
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
        ShowMessage("O Colapso Arcano te alcancou!", 5.0f);
        return;
    }

    // 1) Interação com cofres (segurar [F])
    nearClosedVault = false;
    activeVaultProgress = 0.0f;
    for (auto& v : vaults) {
        if (v.opened) continue;
        float dist = Vector3Distance(player.position, v.position);
        if (dist <= 3.6f) {
            nearClosedVault = true;
            if (IsKeyDown(KEY_F)) {
                v.openProgress += dt / v.openDuration;
                activeVaultProgress = v.openProgress;
                if (v.openProgress >= 1.0f) {
                    v.openProgress = 1.0f;
                    v.opened = true;
                    bagGold += v.rewardGold;
                    alarmLevel = std::min(3, alarmLevel + 1);
                    magic.SpawnBurst(v.position, GOLD, 16, 5.2f);
                    ShowMessage(v.isMain ? "Cofre Principal aberto! Alarme subiu!" : "Cofre aberto! +Ouro", 2.8f);

                    // Reforço de guarda quando o alarme sobe
                    if (alarmLevel == 1) {
                        SpawnEnemy({ -2.5f, 0.0f, 9.0f }, { 2.5f, 0.0f, 9.0f }, 65.0f);
                    } else if (alarmLevel == 2) {
                        SpawnEnemy({ -5.5f, 0.0f, -11.5f }, { 5.5f, 0.0f, -11.5f }, 80.0f);
                    }
                }
            } else {
                v.openProgress = std::max(0.0f, v.openProgress - dt * 0.5f);
                activeVaultProgress = v.openProgress;
            }
            break;
        } else {
            v.openProgress = std::max(0.0f, v.openProgress - dt * 0.3f);
        }
    }

    // 2) Colisão dos projéteis do jogador com inimigos
    for (auto pit = magic.projectiles.begin(); pit != magic.projectiles.end();) {
        bool hitEnemy = false;
        for (auto& e : enemies) {
            if (!e.alive) continue;
            Vector3 enemyCenter = Vector3Add(e.position, Vector3{ 0.0f, e.height * 0.5f, 0.0f });
            float dist = Vector3Distance(pit->position, enemyCenter);
            if (dist <= e.radius + pit->radius + 0.25f) {
                e.hp -= pit->damage;
                e.hitFlashTimer = 0.12f;
                magic.SpawnBurst(pit->position, pit->color, 7, 4.0f);
                if (e.hp <= 0.0f) {
                    e.alive = false;
                    enemiesDefeated++;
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

    // 3) Empurrão de inimigos por ondas de choque gravitacionais
    for (const auto& wave : magic.shockwaves) {
        if (wave.lifetime > wave.maxLifetime - 0.08f) {
            for (auto& e : enemies) {
                if (!e.alive) continue;
                Vector3 diff = Vector3Subtract(e.position, wave.center);
                diff.y = 0.0f;
                float dist = Vector3Length(diff);
                if (dist > 0.01f && dist < wave.maxRadius) {
                    Vector3 push = Vector3Scale(diff, 1.0f / dist);
                    e.position = Vector3Add(e.position, Vector3Scale(push, 4.5f * dt * 10.0f));
                    e.hitFlashTimer = 0.12f;
                }
            }
        }
    }

    // 4) IA simples dos inimigos (patrulha / perseguição / ataque)
    const float detectRange = 11.0f + alarmLevel * 3.0f;
    for (auto& e : enemies) {
        if (!e.alive) continue;
        e.hitFlashTimer = std::max(0.0f, e.hitFlashTimer - dt);
        e.attackCooldown = std::max(0.0f, e.attackCooldown - dt);

        Vector3 toPlayer = Vector3Subtract(player.position, e.position);
        toPlayer.y = 0.0f;
        float distToPlayer = Vector3Length(toPlayer);

        if (distToPlayer <= detectRange) {
            Vector3 dir = (distToPlayer > 0.01f) ? Vector3Scale(toPlayer, 1.0f / distToPlayer) : Vector3{ 0.0f, 0.0f, 1.0f };
            if (distToPlayer > 4.5f) {
                float speed = 3.2f + alarmLevel * 0.45f;
                e.position.x += dir.x * speed * dt;
                e.position.z += dir.z * speed * dt;
            }
            if (e.attackCooldown <= 0.0f && distToPlayer <= detectRange) {
                e.attackCooldown = std::max(1.1f, 2.0f - alarmLevel * 0.25f);
                Vector3 spawnPos = Vector3Add(e.position, Vector3{ 0.0f, 1.25f, 0.0f });
                Vector3 targetPos = Vector3Add(player.position, Vector3{ 0.0f, 1.0f, 0.0f });
                Vector3 shotDir = Vector3Normalize(Vector3Subtract(targetPos, spawnPos));
                enemyProjectiles.push_back(EnemyProjectile{
                    spawnPos,
                    Vector3Scale(shotDir, 15.0f),
                    0.24f,
                    12.0f + alarmLevel * 2.0f,
                    3.2f
                });
            }
        } else {
            Vector3 target = e.goingToB ? e.patrolB : e.patrolA;
            Vector3 toTarget = Vector3Subtract(target, e.position);
            toTarget.y = 0.0f;
            float dist = Vector3Length(toTarget);
            if (dist < 0.4f) {
                e.goingToB = !e.goingToB;
            } else {
                Vector3 dir = Vector3Scale(toTarget, 1.0f / dist);
                e.position.x += dir.x * 2.2f * dt;
                e.position.z += dir.z * 2.2f * dt;
            }
        }

        // Mantém inimigo dentro da arena
        const float limit = world.arenaHalfExtent - e.radius;
        e.position.x = std::clamp(e.position.x, -limit, limit);
        e.position.z = std::clamp(e.position.z, -limit, limit);
    }

    // 5) Projéteis inimigos
    Vector3 playerCenter = Vector3Add(player.position, Vector3{ 0.0f, Player::kHeight * 0.5f, 0.0f });
    for (auto it = enemyProjectiles.begin(); it != enemyProjectiles.end();) {
        it->lifetime -= dt;
        it->position = Vector3Add(it->position, Vector3Scale(it->velocity, dt));

        bool remove = (it->lifetime <= 0.0f);
        if (!remove && Vector3Distance(it->position, playerCenter) <= Player::kRadius + it->radius + 0.2f) {
            player.hp = std::max(0.0f, player.hp - it->damage);
            magic.SpawnBurst(it->position, Color{ 255, 65, 85, 255 }, 6, 3.5f);
            remove = true;
            if (player.hp <= 0.0f) {
                phase = RunPhase::Defeated;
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
            totalBankGold += bagGold;
            phase = RunPhase::Extracted;
            ShowMessage("Extracao concluida! Saque salvo.", 5.0f);
        }
    } else {
        extractProgress = std::max(0.0f, extractProgress - dt * 0.6f);
    }
}
