#pragma once

#include "../data/game_types.h"
#include "engine/core/event_bus.h"
#include "engine/core/object_pool.h"
#include "raylib.h"

struct Player;
struct World;

struct Projectile {
    Vector3 position{};
    Vector3 velocity{};
    float radius = 0.2f;
    float lifetime = 0.0f;
    float damage = 20.0f;
    float knockback = 0.0f;
    float splashRadius = 0.0f;
    bool piercing = false;
    bool charged = false;
    Color color{ ORANGE };
    ClassType ownerClass = ClassType::FireMage;
};

struct TempPlatform {
    Vector3 center{};
    Vector3 size{ 4.2f, 0.35f, 4.2f };
    float lifetime = 0.0f;
    float maxLifetime = 7.0f;
    Color color{ 250, 232, 130, 220 };

    BoundingBox GetBounds() const;
};

struct Shockwave {
    Vector3 center{};
    float radius = 0.5f;
    float maxRadius = 7.5f;
    float lifetime = 0.0f;
    float maxLifetime = 0.45f;
    Color color{ 170, 95, 255, 255 };
};

struct Particle {
    Vector3 position{};
    Vector3 velocity{};
    float radius = 0.1f;
    float lifetime = 0.0f;
    float maxLifetime = 0.35f;
    Color color{ ORANGE };
};

struct MagicSystem {
    // Object Pools contíguos (swap-and-pop O(1), sem realocações no hot path)
    engine::FlatPool<Projectile> projectiles{ 128 };
    engine::FlatPool<TempPlatform> tempPlatforms{ 16 };
    engine::FlatPool<Shockwave> shockwaves{ 16 };
    engine::FlatPool<Particle> particles{ 512 };

    float primaryCooldown = 0.0f;
    float utility1Cooldown = 0.0f;
    float utility2Cooldown = 0.0f;

    float primaryMaxCooldown = 0.3f;
    float utility1MaxCooldown = 3.0f;
    float utility2MaxCooldown = 6.0f;

    static const char* GetClassName(ClassType type);
    static const char* GetPrimaryName(ClassType type);
    static const char* GetUtility1Name(ClassType type);
    static const char* GetUtility2Name(ClassType type);

    void ClearAll();
    void FixedUpdate(const World& world, float fixedDt);
    bool TryCastPrimary(Player& player, const Vector3& aimDir, float chargeRatio,
                        bool isHub, engine::EventBus* events = nullptr);
    bool TryCastUtility1(Player& player, const Vector3& aimDir,
                         bool isHub, engine::EventBus* events = nullptr);
    bool TryCastUtility2(Player& player, const Vector3& aimDir,
                         bool isHub, engine::EventBus* events = nullptr);
    void SpawnBurst(const Vector3& pos, Color color, int count, float speed);
};
