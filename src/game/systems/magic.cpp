#include "magic.h"
#include "player.h"
#include "../data/game_catalog.h"
#include "../events/game_events.h"
#include "../world/world.h"
#include "engine/servers/physics_queries.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {

float RandRange(float minVal, float maxVal) {
    return minVal + (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * (maxVal - minVal);
}

} // namespace

BoundingBox TempPlatform::GetBounds() const {
    return engine::physics::MakeBoundsFromCenterSize(center, size);
}

const char* MagicSystem::GetClassName(ClassType type)    { return GetClassDef(type).className; }
const char* MagicSystem::GetPrimaryName(ClassType type)  { return GetClassDef(type).primaryName; }
const char* MagicSystem::GetUtility1Name(ClassType type) { return GetClassDef(type).utility1Name; }
const char* MagicSystem::GetUtility2Name(ClassType type) { return GetClassDef(type).utility2Name; }

void MagicSystem::ClearAll() {
    projectiles.Clear();
    tempPlatforms.Clear();
    shockwaves.Clear();
    particles.Clear();
    primaryCooldown = 0.0f;
    utility1Cooldown = 0.0f;
    utility2Cooldown = 0.0f;
}

void MagicSystem::SpawnBurst(const Vector3& pos, Color color, int count, float speed) {
    for (int i = 0; i < count; ++i) {
        Vector3 dir{ RandRange(-1.0f, 1.0f), RandRange(-0.2f, 1.2f), RandRange(-1.0f, 1.0f) };
        if (Vector3LengthSqr(dir) > 0.0001f) {
            dir = Vector3Normalize(dir);
        }
        const float life = RandRange(0.2f, 0.45f);
        particles.Push(Particle{
            pos,
            Vector3Scale(dir, speed * RandRange(0.5f, 1.2f)),
            RandRange(0.06f, 0.14f),
            life,
            life,
            color
        });
    }
}

void MagicSystem::FixedUpdate(const World& world, float dt) {
    primaryCooldown  = std::max(0.0f, primaryCooldown - dt);
    utility1Cooldown = std::max(0.0f, utility1Cooldown - dt);
    utility2Cooldown = std::max(0.0f, utility2Cooldown - dt);

    // Projéteis com remoção O(1) swap-and-pop
    for (size_t i = 0; i < projectiles.Size();) {
        Projectile& p = projectiles[i];
        p.lifetime -= dt;
        const Vector3 prevPos = p.position;
        p.position = Vector3Add(p.position, Vector3Scale(p.velocity, dt));

        bool hit = (p.lifetime <= 0.0f);
        if (!hit) {
            const Vector3 seg = Vector3Subtract(p.position, prevPos);
            const float segLen = Vector3Length(seg);
            if (segLen > 0.0001f) {
                const Ray ray{ prevPos, Vector3Scale(seg, 1.0f / segLen) };
                for (const auto& block : world.blocks) {
                    if (block.kind == BlockKind::Portal) continue;
                    const RayCollision col = GetRayCollisionBox(ray, block.GetBounds());
                    if (col.hit && col.distance >= 0.0f && col.distance <= segLen + p.radius) {
                        hit = true;
                        SpawnBurst(col.point, p.color, 8, 4.5f);
                        break;
                    }
                }
            }
        }

        if (hit) {
            projectiles.EraseSwap(i);
        } else {
            ++i;
        }
    }

    // Pontes temporárias
    for (size_t i = 0; i < tempPlatforms.Size();) {
        TempPlatform& tp = tempPlatforms[i];
        tp.lifetime -= dt;
        if (tp.lifetime <= 0.0f) {
            SpawnBurst(tp.center, tp.color, 6, 2.5f);
            tempPlatforms.EraseSwap(i);
        } else {
            ++i;
        }
    }

    // Ondas de choque
    for (size_t i = 0; i < shockwaves.Size();) {
        Shockwave& sw = shockwaves[i];
        sw.lifetime -= dt;
        const float t = 1.0f - (sw.lifetime / sw.maxLifetime);
        sw.radius = 0.5f + t * (sw.maxRadius - 0.5f);
        if (sw.lifetime <= 0.0f) {
            shockwaves.EraseSwap(i);
        } else {
            ++i;
        }
    }

    // Partículas
    for (size_t i = 0; i < particles.Size();) {
        Particle& pt = particles[i];
        pt.lifetime -= dt;
        pt.position = Vector3Add(pt.position, Vector3Scale(pt.velocity, dt));
        pt.velocity.y -= 9.8f * dt;
        if (pt.lifetime <= 0.0f) {
            particles.EraseSwap(i);
        } else {
            ++i;
        }
    }
}

bool MagicSystem::TryCastPrimary(Player& player, const Vector3& aimDir, float chargeRatio,
                                 bool isHub, engine::EventBus* events) {
    if (primaryCooldown > 0.0f) return false;

    chargeRatio = std::clamp(chargeRatio, 0.0f, 1.0f);
    const bool isCharged = (chargeRatio >= 0.75f);
    const float dmgScale = 1.0f + chargeRatio * 0.75f;

    const ClassGrimoireDef& classDef = GetClassDef(player.activeClass);
    const SpellVariantDef& spell = isCharged ? classDef.primaryCharged : classDef.primaryNormal;

    if (player.mana < spell.manaCost) return false;
    player.mana -= spell.manaCost;
    primaryMaxCooldown = spell.cooldown;
    primaryCooldown = primaryMaxCooldown;

    const Vector3 dir = Vector3Normalize(aimDir);
    const Vector3 right = GetRightXZ(player.yaw);
    const Vector3 eyeOrigin = Vector3Add(player.position, Vector3{ 0.0f, Player::kEyeHeight - 0.12f, 0.0f });
    const Vector3 spawnPos = Vector3Add(eyeOrigin, Vector3Scale(dir, 0.85f));

    for (int i = 0; i < spell.projectileCount; ++i) {
        const float offset = (spell.projectileCount == 1)
            ? 0.0f
            : (static_cast<float>(i) - (spell.projectileCount - 1) * 0.5f) * spell.spread;
        const Vector3 shotDir = Vector3Normalize(Vector3Add(dir, Vector3Scale(right, offset)));

        Projectile p{};
        p.position     = spawnPos;
        p.velocity     = Vector3Scale(shotDir, spell.speed);
        p.radius       = spell.radius;
        p.lifetime     = isCharged ? 3.2f : 2.6f;
        p.damage       = spell.baseDamage * dmgScale;
        p.knockback    = spell.knockback;
        p.splashRadius = spell.splashRadius;
        p.piercing     = spell.piercing;
        p.charged      = isCharged;
        p.color        = spell.color;
        p.ownerClass   = player.activeClass;
        projectiles.Push(p);
    }

    SpawnBurst(spawnPos, spell.color, isCharged ? 12 : 5, isCharged ? 4.2f : 2.4f);

    if (events) {
        events->Publish(EvSpellCast{
            player.activeClass,
            0,
            std::clamp(primaryMaxCooldown, 0.24f, 0.58f),
            eyeOrigin,
            dir,
            isHub
        });
    }
    return true;
}

bool MagicSystem::TryCastUtility1(Player& player, const Vector3& aimDir,
                                  bool isHub, engine::EventBus* events) {
    if (utility1Cooldown > 0.0f) return false;

    const bool isFire = (player.activeClass == ClassType::FireMage);
    const float manaCost = isFire ? 20.0f : 22.0f;
    if (player.mana < manaCost) return false;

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
        player.AddImpulse(Vector3{ flatDir.x * 18.0f, 3.2f, flatDir.z * 18.0f }, 0.22f);
        SpawnBurst(Vector3Add(player.position, Vector3{ 0.0f, 0.8f, 0.0f }), Color{ 255, 140, 45, 255 }, 12, 4.5f);
    } else {
        player.AddImpulse(Vector3{ flatDir.x * 10.5f, 13.8f, flatDir.z * 10.5f }, 0.45f);
        player.grounded = false;
        SpawnBurst(player.position, Color{ 170, 100, 255, 255 }, 12, 4.0f);
    }

    if (events) {
        events->Publish(EvSpellCast{ player.activeClass, 1, 0.44f, player.position, flatDir, isHub });
    }
    return true;
}

bool MagicSystem::TryCastUtility2(Player& player, const Vector3& aimDir,
                                  bool isHub, engine::EventBus* events) {
    if (utility2Cooldown > 0.0f) return false;

    const bool isFire = (player.activeClass == ClassType::FireMage);
    const float manaCost = isFire ? 25.0f : 28.0f;
    if (player.mana < manaCost) return false;

    player.mana -= manaCost;
    utility2MaxCooldown = isFire ? 5.5f : 5.0f;
    utility2Cooldown = utility2MaxCooldown;

    if (isFire) {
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
        tempPlatforms.Push(plat);

        SpawnBurst(bridgePos, plat.color, 10, 3.2f);
    } else {
        const Vector3 center = Vector3Add(player.position, Vector3{ 0.0f, 0.8f, 0.0f });
        Shockwave wave{};
        wave.center = center;
        wave.radius = 0.6f;
        wave.maxRadius = 8.0f;
        wave.maxLifetime = 0.45f;
        wave.lifetime = wave.maxLifetime;
        wave.color = Color{ 180, 105, 255, 255 };
        shockwaves.Push(wave);

        for (auto& proj : projectiles) {
            const Vector3 diff = Vector3Subtract(proj.position, center);
            const float dist = Vector3Length(diff);
            if (dist > 0.01f && dist < wave.maxRadius) {
                proj.velocity = Vector3Scale(Vector3Scale(diff, 1.0f / dist), 28.0f);
            }
        }
        SpawnBurst(center, wave.color, 14, 5.5f);
    }

    if (events) {
        events->Publish(EvSpellCast{ player.activeClass, 2, 0.44f, player.position, aimDir, isHub });
    }
    return true;
}
