#include "magic.h"
#include "player.h"
#include "world.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

static float RandRange(float minVal, float maxVal) {
    return minVal + (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * (maxVal - minVal);
}

BoundingBox TempPlatform::GetBounds() const {
    Vector3 half = Vector3Scale(size, 0.5f);
    return BoundingBox{
        Vector3Subtract(center, half),
        Vector3Add(center, half)
    };
}

const char* MagicSystem::GetClassName(ClassType type) {
    switch (type) {
        case ClassType::FireMage:       return "Mago de Fogo";
        case ClassType::GravityWarrior: return "Guerreiro de Gravidade";
        case ClassType::ShadowWarlock:  return "Bruxo das Sombras";
        case ClassType::WindDruid:      return "Druida do Vento";
        case ClassType::SpaceSorcerer:  return "Feiticeiro Espacial";
    }
    return "Mago de Fogo";
}

const char* MagicSystem::GetPrimaryName(ClassType type) {
    switch (type) {
        case ClassType::FireMage:       return "Orbe de Fogo";
        case ClassType::GravityWarrior: return "Esfera Gravitacional";
        case ClassType::ShadowWarlock:  return "Lanca Sombria";
        case ClassType::WindDruid:      return "Lamina de Vento";
        case ClassType::SpaceSorcerer:  return "Dardo Espacial";
    }
    return "Orbe de Fogo";
}

const char* MagicSystem::GetUtility1Name(ClassType type) {
    switch (type) {
        case ClassType::FireMage:       return "Dash Flamejante";
        case ClassType::GravityWarrior: return "Salto Gravitacional";
        case ClassType::ShadowWarlock:  return "Passo das Sombras";
        case ClassType::WindDruid:      return "Impulso de Vento";
        case ClassType::SpaceSorcerer:  return "Blink Espacial";
    }
    return "Dash Flamejante";
}

const char* MagicSystem::GetUtility2Name(ClassType type) {
    switch (type) {
        case ClassType::FireMage:       return "Ponte de Luz";
        case ClassType::GravityWarrior: return "Pulso Gravitacional";
        case ClassType::ShadowWarlock:  return "Manto Sombrio";
        case ClassType::WindDruid:      return "Ponte Eolica";
        case ClassType::SpaceSorcerer:  return "Ruptura Espacial";
    }
    return "Ponte de Luz";
}

void MagicSystem::SpawnBurst(const Vector3& pos, Color color, int count, float speed) {
    for (int i = 0; i < count; ++i) {
        Vector3 dir{ RandRange(-1.0f, 1.0f), RandRange(-0.2f, 1.2f), RandRange(-1.0f, 1.0f) };
        if (Vector3LengthSqr(dir) > 0.0001f) {
            dir = Vector3Normalize(dir);
        }
        float life = RandRange(0.2f, 0.45f);
        particles.push_back(Particle{
            pos,
            Vector3Scale(dir, speed * RandRange(0.5f, 1.2f)),
            RandRange(0.06f, 0.14f),
            life,
            life,
            color
        });
    }
}

void MagicSystem::Update(const World& world, float dt) {
    primaryCooldown = std::max(0.0f, primaryCooldown - dt);
    utility1Cooldown = std::max(0.0f, utility1Cooldown - dt);
    utility2Cooldown = std::max(0.0f, utility2Cooldown - dt);

    // Atualiza projéteis e checa colisão com blocos sólidos
    for (auto it = projectiles.begin(); it != projectiles.end();) {
        it->lifetime -= dt;
        Vector3 prevPos = it->position;
        it->position = Vector3Add(it->position, Vector3Scale(it->velocity, dt));

        bool hit = (it->lifetime <= 0.0f);
        if (!hit) {
            Vector3 seg = Vector3Subtract(it->position, prevPos);
            float segLen = Vector3Length(seg);
            if (segLen > 0.0001f) {
                Ray ray{ prevPos, Vector3Scale(seg, 1.0f / segLen) };
                for (const auto& block : world.blocks) {
                    if (block.kind == BlockKind::Portal) continue;
                    RayCollision col = GetRayCollisionBox(ray, block.GetBounds());
                    if (col.hit && col.distance >= 0.0f && col.distance <= segLen + it->radius) {
                        hit = true;
                        SpawnBurst(col.point, it->color, 8, 4.5f);
                        break;
                    }
                }
            }
        }

        if (hit) {
            it = projectiles.erase(it);
        } else {
            ++it;
        }
    }

    // Atualiza pontes temporárias
    for (auto it = tempPlatforms.begin(); it != tempPlatforms.end();) {
        it->lifetime -= dt;
        if (it->lifetime <= 0.0f) {
            SpawnBurst(it->center, it->color, 6, 2.5f);
            it = tempPlatforms.erase(it);
        } else {
            ++it;
        }
    }

    // Atualiza ondas de choque
    for (auto it = shockwaves.begin(); it != shockwaves.end();) {
        it->lifetime -= dt;
        float t = 1.0f - (it->lifetime / it->maxLifetime);
        it->radius = 0.5f + t * (it->maxRadius - 0.5f);
        if (it->lifetime <= 0.0f) {
            it = shockwaves.erase(it);
        } else {
            ++it;
        }
    }

    // Atualiza partículas
    for (auto it = particles.begin(); it != particles.end();) {
        it->lifetime -= dt;
        it->position = Vector3Add(it->position, Vector3Scale(it->velocity, dt));
        it->velocity.y -= 9.8f * dt;
        if (it->lifetime <= 0.0f) {
            it = particles.erase(it);
        } else {
            ++it;
        }
    }
}

void MagicSystem::TryCastPrimary(Player& player, const Vector3& aimDir) {
    if (primaryCooldown > 0.0f) return;

    float manaCost = 8.0f;
    float cd = 0.24f;
    float speed = 34.0f;
    float radius = 0.20f;
    float dmg = 18.0f;
    Color col{ 255, 128, 40, 255 };

    switch (player.activeClass) {
        case ClassType::FireMage:
            manaCost = 8.0f;  cd = 0.24f; speed = 34.0f; radius = 0.20f; dmg = 18.0f; col = { 255, 128, 40, 255 }; break;
        case ClassType::GravityWarrior:
            manaCost = 14.0f; cd = 0.55f; speed = 20.0f; radius = 0.34f; dmg = 34.0f; col = { 165, 92, 255, 255 }; break;
        case ClassType::ShadowWarlock:
            manaCost = 10.0f; cd = 0.32f; speed = 38.0f; radius = 0.18f; dmg = 24.0f; col = { 110, 62, 165, 255 }; break;
        case ClassType::WindDruid:
            manaCost = 6.0f;  cd = 0.18f; speed = 42.0f; radius = 0.16f; dmg = 14.0f; col = { 92, 230, 155, 255 }; break;
        case ClassType::SpaceSorcerer:
            manaCost = 12.0f; cd = 0.40f; speed = 48.0f; radius = 0.22f; dmg = 28.0f; col = { 82, 215, 255, 255 }; break;
    }

    if (player.mana < manaCost) return;
    player.mana -= manaCost;
    primaryMaxCooldown = cd;
    primaryCooldown = primaryMaxCooldown;

    Vector3 dir = Vector3Normalize(aimDir);
    Vector3 spawnPos = Vector3Add(player.position, Vector3{ 0.0f, Player::kEyeHeight - 0.12f, 0.0f });
    spawnPos = Vector3Add(spawnPos, Vector3Scale(dir, 0.85f));

    Projectile p{};
    p.position = spawnPos;
    p.velocity = Vector3Scale(dir, speed);
    p.radius = radius;
    p.lifetime = 2.6f;
    p.damage = dmg;
    p.color = col;
    p.ownerClass = player.activeClass;
    projectiles.push_back(p);

    SpawnBurst(spawnPos, p.color, 4, 2.2f);
}

void MagicSystem::TryCastUtility1(Player& player, const Vector3& aimDir) {
    if (utility1Cooldown > 0.0f) return;

    const bool isFire = (player.activeClass == ClassType::FireMage);
    const float manaCost = isFire ? 20.0f : 22.0f;
    if (player.mana < manaCost) return;

    player.mana -= manaCost;
    utility1MaxCooldown = isFire ? 2.6f : 3.2f;
    utility1Cooldown = utility1MaxCooldown;

    Vector3 flatDir{ aimDir.x, 0.0f, aimDir.z };
    if (Vector3LengthSqr(flatDir) > 0.0001f) {
        flatDir = Vector3Normalize(flatDir);
    } else {
        flatDir = GetForwardXZ(player.yaw);
    }

    if (isFire) {
        // Dash flamejante rápido para frente
        player.AddImpulse(Vector3{ flatDir.x * 18.0f, 3.2f, flatDir.z * 18.0f }, 0.22f);
        SpawnBurst(Vector3Add(player.position, Vector3{ 0.0f, 0.8f, 0.0f }), Color{ 255, 140, 45, 255 }, 12, 4.5f);
    } else {
        // Salto gravitacional alto com avanço
        player.AddImpulse(Vector3{ flatDir.x * 10.5f, 13.8f, flatDir.z * 10.5f }, 0.45f);
        player.grounded = false;
        SpawnBurst(player.position, Color{ 170, 100, 255, 255 }, 12, 4.0f);
    }
}

void MagicSystem::TryCastUtility2(Player& player, const Vector3& aimDir) {
    if (utility2Cooldown > 0.0f) return;

    const bool isFire = (player.activeClass == ClassType::FireMage);
    const float manaCost = isFire ? 25.0f : 28.0f;
    if (player.mana < manaCost) return;

    player.mana -= manaCost;
    utility2MaxCooldown = isFire ? 5.5f : 5.0f;
    utility2Cooldown = utility2MaxCooldown;

    if (isFire) {
        // Ponte de Luz: cria uma plataforma temporária à frente do jogador
        Vector3 flatDir{ aimDir.x, 0.0f, aimDir.z };
        if (Vector3LengthSqr(flatDir) > 0.0001f) {
            flatDir = Vector3Normalize(flatDir);
        } else {
            flatDir = GetForwardXZ(player.yaw);
        }
        Vector3 bridgePos = Vector3Add(player.position, Vector3Scale(flatDir, 4.2f));
        bridgePos.y = player.position.y + 0.1f;

        TempPlatform plat{};
        plat.center = bridgePos;
        plat.size = Vector3{ 4.4f, 0.35f, 4.4f };
        plat.maxLifetime = 8.0f;
        plat.lifetime = plat.maxLifetime;
        plat.color = Color{ 252, 232, 138, 220 };
        tempPlatforms.push_back(plat);

        SpawnBurst(bridgePos, plat.color, 10, 3.2f);
    } else {
        // Pulso Gravitacional: onda de choque radial que empurra projéteis próximos
        Vector3 center = Vector3Add(player.position, Vector3{ 0.0f, 0.8f, 0.0f });
        Shockwave wave{};
        wave.center = center;
        wave.radius = 0.6f;
        wave.maxRadius = 8.0f;
        wave.maxLifetime = 0.45f;
        wave.lifetime = wave.maxLifetime;
        wave.color = Color{ 180, 105, 255, 255 };
        shockwaves.push_back(wave);

        for (auto& proj : projectiles) {
            Vector3 diff = Vector3Subtract(proj.position, center);
            float dist = Vector3Length(diff);
            if (dist > 0.01f && dist < wave.maxRadius) {
                Vector3 pushDir = Vector3Scale(diff, 1.0f / dist);
                proj.velocity = Vector3Scale(pushDir, 28.0f);
            }
        }
        SpawnBurst(center, wave.color, 14, 5.5f);
    }
}
