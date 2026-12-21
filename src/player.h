#pragma once

#include "raylib.h"
#include "world.h"

struct Player {
    Vector3 position{ 0.0f, 0.0f, 6.0f };
    Vector3 velocity{ 0.0f, 0.0f, 0.0f };
    float yaw = 0.0f;     // radianos (rotação horizontal)
    float pitch = -0.15f; // radianos (rotação vertical)
    bool grounded = true;

    static constexpr float kHeight = 1.8f;
    static constexpr float kEyeHeight = 1.55f;
    static constexpr float kRadius = 0.45f;
    static constexpr float kWalkSpeed = 6.5f;
    static constexpr float kSprintSpeed = 10.5f;
    static constexpr float kJumpSpeed = 8.4f;
    static constexpr float kGravity = 20.0f;

    BoundingBox GetBounds() const;
    void Update(const World& world, float dt);
};

Vector3 GetForwardXZ(float yaw);
Vector3 GetRightXZ(float yaw);
