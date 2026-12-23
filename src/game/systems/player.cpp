#include "player.h"
#include "magic.h"
#include "../data/game_catalog.h"
#include "engine/servers/physics_queries.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>

Vector3 GetForwardXZ(float yaw) {
    return Vector3{ std::sin(yaw), 0.0f, -std::cos(yaw) };
}

Vector3 GetRightXZ(float yaw) {
    return Vector3{ std::cos(yaw), 0.0f, std::sin(yaw) };
}

BoundingBox Player::GetBounds() const {
    return engine::physics::MakeActorBounds(position, kRadius, kHeight);
}

Vector3 Player::GetAimDirection() const {
    return Vector3{
        std::cos(pitch) * std::sin(yaw),
        std::sin(pitch),
        -std::cos(pitch) * std::cos(yaw)
    };
}

void Player::SnapPosition(const Vector3& pos) {
    prevPosition = pos;
    position = pos;
}

Vector3 Player::GetInterpolatedPosition(float alpha) const {
    return Vector3Lerp(prevPosition, position, std::clamp(alpha, 0.0f, 1.0f));
}

void Player::ApplyLook(float deltaX, float deltaY, float sensitivity) {
    yaw += deltaX * sensitivity;
    pitch -= deltaY * sensitivity;
    pitch = std::clamp(pitch, -1.25f, 1.15f);
}

void Player::AddImpulse(const Vector3& impulse, float duration) {
    velocity = impulse;
    impulseTimer = duration;
}

void Player::FixedUpdate(const PlayerMoveIntent& intent, const World& world,
                         const engine::FlatPool<TempPlatform>& tempPlatforms, float dt,
                         float gravityScale, float speedScale) {
    prevPosition = position;
    const ClassGrimoireDef& classDef = GetClassDef(activeClass);

    mana = std::min(maxMana, mana + kManaRegen * classDef.manaRegenMult * dt);

    if (parryTimer > 0.0f) parryTimer = std::max(0.0f, parryTimer - dt);
    if (parryCooldown > 0.0f) parryCooldown = std::max(0.0f, parryCooldown - dt);

    if (impulseTimer > 0.0f) {
        impulseTimer = std::max(0.0f, impulseTimer - dt);
    } else {
        const Vector3 forward = GetForwardXZ(yaw);
        const Vector3 right = GetRightXZ(yaw);
        Vector3 moveDir = Vector3Add(Vector3Scale(forward, intent.moveForward),
                                     Vector3Scale(right, intent.moveRight));

        const bool hasMoveInput = (Vector3LengthSqr(moveDir) > 0.0001f);
        const bool wantSprint = hasMoveInput && intent.sprintDown && !staminaExhausted && stamina > 0.0f;
        if (wantSprint) {
            stamina = std::max(0.0f, stamina - kStaminaDrain * dt);
            staminaRegenDelay = 0.75f;
            if (stamina <= 0.0f) {
                staminaExhausted = true;
            }
        } else {
            if (staminaRegenDelay > 0.0f) {
                staminaRegenDelay = std::max(0.0f, staminaRegenDelay - dt);
            } else {
                stamina = std::min(maxStamina, stamina + kStaminaRegen * classDef.staminaRegenMult * dt);
                if (staminaExhausted && stamina >= 25.0f) {
                    staminaExhausted = false;
                }
            }
        }

        const float chargeSlowMult = (chargeTime > 0.08f) ? 0.35f : 1.0f;
        const float targetSpeed = (wantSprint ? kSprintSpeed : kWalkSpeed) * speedScale * classDef.moveSpeedMult * chargeSlowMult;
        const float airMult = grounded ? 1.0f : kAirControl;
        Vector3 horizVel{ velocity.x, 0.0f, velocity.z };
        const float curSpeed = Vector3Length(horizVel);

        if (hasMoveInput) {
            moveDir = Vector3Normalize(moveDir);
            const Vector3 desiredVel = Vector3Scale(moveDir, targetSpeed);

            float accel = kCruiseAccel;
            if (curSpeed < 0.8f) {
                accel = kStartAccel;
            } else {
                const Vector3 curDir = Vector3Scale(horizVel, 1.0f / curSpeed);
                if (Vector3DotProduct(curDir, moveDir) < 0.35f) {
                    accel = kTurnAccel;
                }
            }

            const Vector3 diff = Vector3Subtract(desiredVel, horizVel);
            const float diffLen = Vector3Length(diff);
            const float maxStep = accel * airMult * dt;
            if (diffLen <= maxStep || diffLen < 0.0001f) {
                horizVel = desiredVel;
            } else {
                horizVel = Vector3Add(horizVel, Vector3Scale(diff, maxStep / diffLen));
            }
        } else {
            const float decelStep = kDecel * airMult * dt;
            if (curSpeed <= decelStep) {
                horizVel = Vector3{ 0.0f, 0.0f, 0.0f };
            } else {
                horizVel = Vector3Scale(horizVel, (curSpeed - decelStep) / curSpeed);
            }
        }

        velocity.x = horizVel.x;
        velocity.z = horizVel.z;
    }

    if (grounded && intent.jumpPressed) {
        velocity.y = kJumpSpeed;
        grounded = false;
    }

    velocity.y -= (kGravity * gravityScale) * dt;

    auto resolveAxis = [&](float& posAxis, float& velAxis, int axis) {
        posAxis += velAxis * dt;
        BoundingBox pb = GetBounds();

        auto testBox = [&](const BoundingBox& bb) {
            if (engine::physics::OverlapsAABB(pb, bb)) {
                if (axis == 0) {
                    posAxis = (velAxis > 0.0f) ? (bb.min.x - kRadius) : (bb.max.x + kRadius);
                } else if (axis == 2) {
                    posAxis = (velAxis > 0.0f) ? (bb.min.z - kRadius) : (bb.max.z + kRadius);
                } else {
                    if (velAxis <= 0.0f) {
                        posAxis = bb.max.y;
                        grounded = true;
                    } else {
                        posAxis = bb.min.y - kHeight;
                    }
                }
                velAxis = 0.0f;
                pb = GetBounds();
            }
        };

        for (const auto& block : world.blocks) {
            if (block.kind == BlockKind::Portal) continue;
            testBox(block.GetBounds());
        }
        for (const auto& plat : tempPlatforms) {
            testBox(plat.GetBounds());
        }
    };

    resolveAxis(position.x, velocity.x, 0);
    resolveAxis(position.z, velocity.z, 2);
    grounded = false;
    resolveAxis(position.y, velocity.y, 1);

    const float limit = world.arenaHalfExtent - kRadius;
    position.x = std::clamp(position.x, -limit, limit);
    position.z = std::clamp(position.z, -limit, limit);

    if (position.y < -10.0f) {
        SnapPosition(Vector3{ 0.0f, 0.5f, 6.0f });
        velocity = Vector3{ 0.0f, 0.0f, 0.0f };
        grounded = false;
    }
}
