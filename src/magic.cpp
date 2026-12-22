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

void MagicSystem::TryCastPrimary(Player& player, const Vector3& aimDir, float chargeRatio) {
    if (primaryCooldown > 0.0f) return;

    chargeRatio = std::clamp(chargeRatio, 0.0f, 1.0f);
    const bool isCharged = (chargeRatio >= 0.75f);
    const float dmgScale = 1.0f + chargeRatio * 0.75f;

    float manaCost = 8.0f;
    float cd = 0.28f;
    float speed = 34.0f;
    float radius = 0.20f;
    float dmg = 18.0f;
    float knockback = 0.0f;
    float splashRadius = 0.0f;
    bool piercing = false;
    int count = 1;
    float spread = 0.0f;
    Color col{ 255, 128, 40, 255 };

    switch (player.activeClass) {
        case ClassType::FireMage:
            // Explosivo em área (Passiva: +12% dano); carregado = Meteoro Incandescente
            manaCost = isCharged ? 16.0f : 9.0f;
            cd = isCharged ? 0.50f : 0.30f;
            speed = isCharged ? 28.0f : 34.0f;
            radius = isCharged ? 0.42f : 0.22f;
            dmg = 20.0f * 1.12f * dmgScale;
            splashRadius = isCharged ? 4.5f : 2.2f;
            knockback = isCharged ? 4.5f : 1.5f;
            col = isCharged ? Color{ 255, 78, 25, 255 } : Color{ 255, 128, 40, 255 };
            break;
        case ClassType::GravityWarrior:
            // Esfera pesada com forte empurrão (derruba no abismo); carregado = onda gravitacional
            manaCost = isCharged ? 20.0f : 13.0f;
            cd = isCharged ? 0.72f : 0.55f;
            speed = isCharged ? 17.0f : 22.0f;
            radius = isCharged ? 0.52f : 0.34f;
            dmg = 34.0f * dmgScale;
            knockback = isCharged ? 9.0f : 5.2f;
            splashRadius = isCharged ? 5.0f : 2.5f;
            col = isCharged ? Color{ 210, 110, 255, 255 } : Color{ 165, 92, 255, 255 };
            break;
        case ClassType::ShadowWarlock:
            // Rajada de 2 lanças rápidas (3 perfurantes quando carregado!)
            manaCost = isCharged ? 16.0f : 10.0f;
            cd = isCharged ? 0.48f : 0.34f;
            speed = 42.0f;
            radius = isCharged ? 0.22f : 0.16f;
            dmg = 14.0f * dmgScale;
            count = isCharged ? 3 : 2;
            spread = isCharged ? 0.08f : 0.05f;
            piercing = isCharged;
            col = isCharged ? Color{ 175, 85, 245, 255 } : Color{ 118, 66, 178, 255 };
            break;
        case ClassType::WindDruid:
            // Lâmina veloz; carregado = Tornado Cortante perfurante
            manaCost = isCharged ? 14.0f : 6.0f;
            cd = isCharged ? 0.42f : 0.22f;
            speed = isCharged ? 50.0f : 44.0f;
            radius = isCharged ? 0.38f : 0.18f;
            dmg = 15.0f * dmgScale;
            piercing = isCharged;
            knockback = isCharged ? 4.0f : 1.0f;
            col = isCharged ? Color{ 140, 255, 195, 255 } : Color{ 92, 230, 155, 255 };
            break;
        case ClassType::SpaceSorcerer:
            // Dardo espacial perfurante ultra-rápido; carregado = Raio Prismático
            manaCost = isCharged ? 18.0f : 11.0f;
            cd = isCharged ? 0.56f : 0.38f;
            speed = isCharged ? 68.0f : 52.0f;
            radius = isCharged ? 0.30f : 0.20f;
            dmg = 27.0f * dmgScale;
            piercing = true;
            col = isCharged ? Color{ 150, 245, 255, 255 } : Color{ 82, 215, 255, 255 };
            break;
    }

    if (player.mana < manaCost) return;
    player.mana -= manaCost;
    primaryMaxCooldown = cd;
    primaryCooldown = primaryMaxCooldown;

    Vector3 dir = Vector3Normalize(aimDir);
    Vector3 right = GetRightXZ(player.yaw);
    Vector3 spawnPos = Vector3Add(player.position, Vector3{ 0.0f, Player::kEyeHeight - 0.12f, 0.0f });
    spawnPos = Vector3Add(spawnPos, Vector3Scale(dir, 0.85f));

    for (int i = 0; i < count; ++i) {
        float offset = (count == 1) ? 0.0f : (static_cast<float>(i) - (count - 1) * 0.5f) * spread;
        Vector3 shotDir = Vector3Normalize(Vector3Add(dir, Vector3Scale(right, offset)));
        Projectile p{};
        p.position = spawnPos;
        p.velocity = Vector3Scale(shotDir, speed);
        p.radius = radius;
        p.lifetime = isCharged ? 3.2f : 2.6f;
        p.damage = dmg;
        p.knockback = knockback;
        p.splashRadius = splashRadius;
        p.piercing = piercing;
        p.charged = isCharged;
        p.color = col;
        p.ownerClass = player.activeClass;
        projectiles.push_back(p);
    }

    SpawnBurst(spawnPos, col, isCharged ? 12 : 5, isCharged ? 4.2f : 2.4f);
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
