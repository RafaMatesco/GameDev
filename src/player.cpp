#include "player.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>

Vector3 GetForwardXZ(float yaw) {
    return Vector3{ std::sin(yaw), 0.0f, -std::cos(yaw) };
}

Vector3 GetRightXZ(float yaw) {
    return Vector3{ std::cos(yaw), 0.0f, std::sin(yaw) };
}

static bool OverlapsXZ(const BoundingBox& a, const BoundingBox& b) {
    return (a.min.x < b.max.x && a.max.x > b.min.x) &&
           (a.min.z < b.max.z && a.max.z > b.min.z);
}

static bool OverlapsY(const BoundingBox& a, const BoundingBox& b) {
    return (a.min.y < b.max.y && a.max.y > b.min.y);
}

BoundingBox Player::GetBounds() const {
    return BoundingBox{
        { position.x - kRadius, position.y,           position.z - kRadius },
        { position.x + kRadius, position.y + kHeight, position.z + kRadius }
    };
}

Vector3 Player::GetAimDirection() const {
    return Vector3{
        std::cos(pitch) * std::sin(yaw),
        std::sin(pitch),
        -std::cos(pitch) * std::cos(yaw)
    };
}

void Player::AddImpulse(const Vector3& impulse, float duration) {
    velocity = impulse;
    impulseTimer = duration;
}

void Player::Update(const World& world, const std::vector<TempPlatform>& tempPlatforms, float dt,
                    float gravityScale, float speedScale) {
    constexpr float kMouseSensitivity = 0.0025f;
    Vector2 mouseDelta = GetMouseDelta();
    yaw += mouseDelta.x * kMouseSensitivity;
    pitch -= mouseDelta.y * kMouseSensitivity;
    pitch = std::clamp(pitch, -1.25f, 1.15f);

    // Regeneração suave de mana (Passiva do Feiticeiro Espacial: +35% regen)
    float manaMult = (activeClass == ClassType::SpaceSorcerer) ? 1.35f : 1.0f;
    mana = std::min(maxMana, mana + kManaRegen * manaMult * dt);

    // Parry Arcano (timers)
    if (parryTimer > 0.0f) parryTimer = std::max(0.0f, parryTimer - dt);
    if (parryCooldown > 0.0f) parryCooldown = std::max(0.0f, parryCooldown - dt);

    if (impulseTimer > 0.0f) {
        impulseTimer = std::max(0.0f, impulseTimer - dt);
    } else {
        Vector3 forward = GetForwardXZ(yaw);
        Vector3 right = GetRightXZ(yaw);

        Vector3 moveDir{ 0.0f, 0.0f, 0.0f };
        if (IsKeyDown(KEY_W)) moveDir = Vector3Add(moveDir, forward);
        if (IsKeyDown(KEY_S)) moveDir = Vector3Subtract(moveDir, forward);
        if (IsKeyDown(KEY_D)) moveDir = Vector3Add(moveDir, right);
        if (IsKeyDown(KEY_A)) moveDir = Vector3Subtract(moveDir, right);

        const bool hasMoveInput = (Vector3LengthSqr(moveDir) > 0.0f);
        const bool wantSprint = hasMoveInput && IsKeyDown(KEY_LEFT_SHIFT) && !staminaExhausted && stamina > 0.0f;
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
                float stamMult = (activeClass == ClassType::WindDruid) ? 1.6f : 1.0f;
                stamina = std::min(maxStamina, stamina + kStaminaRegen * stamMult * dt);
                if (staminaExhausted && stamina >= 25.0f) {
                    staminaExhausted = false;
                }
            }
        }

        float classSpeedMult = (activeClass == ClassType::ShadowWarlock) ? 1.10f : 1.0f;
        float chargeSlowMult = (chargeTime > 0.08f) ? 0.35f : 1.0f; // Reduz drasticamente sem travar!
        float targetSpeed = (wantSprint ? kSprintSpeed : kWalkSpeed) * speedScale * classSpeedMult * chargeSlowMult;
        const float airMult = grounded ? 1.0f : kAirControl;
        Vector3 horizVel{ velocity.x, 0.0f, velocity.z };
        float curSpeed = Vector3Length(horizVel);

        if (hasMoveInput) {
            moveDir = Vector3Normalize(moveDir);
            Vector3 desiredVel = Vector3Scale(moveDir, targetSpeed);

            // Diferencia arranque do repouso, mudança de direção (inércia) e aceleração em linha reta
            float accel = kCruiseAccel;
            if (curSpeed < 0.8f) {
                accel = kStartAccel;
            } else {
                Vector3 curDir = Vector3Scale(horizVel, 1.0f / curSpeed);
                float alignment = Vector3DotProduct(curDir, moveDir);
                if (alignment < 0.35f) {
                    // Mudança brusca ou reversão de direção: sente o peso da inércia
                    accel = kTurnAccel;
                }
            }

            Vector3 diff = Vector3Subtract(desiredVel, horizVel);
            float diffLen = Vector3Length(diff);
            float maxStep = accel * airMult * dt;
            if (diffLen <= maxStep || diffLen < 0.0001f) {
                horizVel = desiredVel;
            } else {
                horizVel = Vector3Add(horizVel, Vector3Scale(diff, maxStep / diffLen));
            }
        } else {
            // Desaceleração com peso ao soltar as teclas de movimento
            float decelStep = kDecel * airMult * dt;
            if (curSpeed <= decelStep) {
                horizVel = Vector3{ 0.0f, 0.0f, 0.0f };
            } else {
                horizVel = Vector3Scale(horizVel, (curSpeed - decelStep) / curSpeed);
            }
        }

        velocity.x = horizVel.x;
        velocity.z = horizVel.z;
    }

    if (grounded && IsKeyPressed(KEY_SPACE)) {
        velocity.y = kJumpSpeed;
        grounded = false;
    }

    velocity.y -= (kGravity * gravityScale) * dt;

    auto resolveAxis = [&](float& posAxis, float& velAxis, int axis) {
        posAxis += velAxis * dt;
        BoundingBox pb = GetBounds();

        auto testBox = [&](const BoundingBox& bb) {
            if (OverlapsXZ(pb, bb) && OverlapsY(pb, bb)) {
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

    // Limite horizontal da ilha flutuante
    const float limit = world.arenaHalfExtent - kRadius;
    position.x = std::clamp(position.x, -limit, limit);
    position.z = std::clamp(position.z, -limit, limit);

    // Segurança caso saia abaixo da arena
    if (position.y < -10.0f) {
        position = Vector3{ 0.0f, 0.5f, 6.0f };
        velocity = Vector3{ 0.0f, 0.0f, 0.0f };
        grounded = false;
    }
}
