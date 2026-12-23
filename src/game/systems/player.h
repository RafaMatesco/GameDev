#pragma once

#include "../data/game_types.h"
#include "../world/world.h"
#include "engine/core/object_pool.h"
#include "raylib.h"

struct TempPlatform;

struct PlayerMoveIntent {
    float moveRight = 0.0f;   // Eixo horizontal [-1, +1]
    float moveForward = 0.0f; // Eixo frontal [-1, +1]
    bool sprintDown = false;
    bool jumpPressed = false;
};

struct Player {
    Vector3 prevPosition{ 0.0f, 0.0f, 6.0f };
    Vector3 position{ 0.0f, 0.0f, 6.0f };
    Vector3 velocity{ 0.0f, 0.0f, 0.0f };
    float yaw = 0.0f;
    float pitch = -0.15f;
    bool grounded = true;

    ClassType activeClass = ClassType::FireMage;
    float hp = 100.0f;
    float maxHp = 100.0f;
    float mana = 100.0f;
    float maxMana = 100.0f;
    float stamina = 100.0f;
    float maxStamina = 100.0f;
    float staminaRegenDelay = 0.0f;
    bool staminaExhausted = false;
    float parryTimer = 0.0f;
    float parryCooldown = 0.0f;
    float chargeTime = 0.0f;
    float impulseTimer = 0.0f;

    static constexpr float kHeight = 1.80f;
    static constexpr float kEyeHeight = 1.62f;
    static constexpr float kRadius = 0.34f;
    static constexpr float kWalkSpeed = 4.6f;
    static constexpr float kSprintSpeed = 7.2f;
    static constexpr float kStaminaDrain = 26.0f;
    static constexpr float kStaminaRegen = 22.0f;
    static constexpr float kStartAccel = 24.0f;
    static constexpr float kTurnAccel = 28.0f;
    static constexpr float kCruiseAccel = 32.0f;
    static constexpr float kDecel = 36.0f;
    static constexpr float kAirControl = 0.40f;
    static constexpr float kJumpSpeed = 8.2f;
    static constexpr float kGravity = 20.0f;
    static constexpr float kManaRegen = 14.0f;

    BoundingBox GetBounds() const;
    Vector3 GetAimDirection() const;
    void SnapPosition(const Vector3& pos);
    Vector3 GetInterpolatedPosition(float alpha) const;
    void ApplyLook(float deltaX, float deltaY, float sensitivity = 0.0025f);
    void AddImpulse(const Vector3& impulse, float duration);
    void FixedUpdate(const PlayerMoveIntent& intent, const World& world,
                     const engine::FlatPool<TempPlatform>& tempPlatforms, float fixedDt,
                     float gravityScale = 1.0f, float speedScale = 1.0f);
};

Vector3 GetForwardXZ(float yaw);
Vector3 GetRightXZ(float yaw);
