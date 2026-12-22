#pragma once

#include "raylib.h"
#include "magic.h"
#include "world.h"
#include <vector>

struct Player {
    Vector3 position{ 0.0f, 0.0f, 6.0f };
    Vector3 velocity{ 0.0f, 0.0f, 0.0f };
    float yaw = 0.0f;     // radianos (rotação horizontal)
    float pitch = -0.15f; // radianos (rotação vertical)
    bool grounded = true;

    // Atributos de combate (Fase 2)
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

    static constexpr float kHeight = 1.8f;
    static constexpr float kEyeHeight = 1.55f;
    static constexpr float kRadius = 0.45f;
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
    void AddImpulse(const Vector3& impulse, float duration);
    void Update(const World& world, const std::vector<TempPlatform>& tempPlatforms, float dt,
                float gravityScale = 1.0f, float speedScale = 1.0f);
};

Vector3 GetForwardXZ(float yaw);
Vector3 GetRightXZ(float yaw);
