#pragma once

#include "../data/game_types.h"
#include "../events/game_events.h"
#include "engine/core/event_bus.h"
#include "player.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

// Máquina de Estados de Animação Determinística do Jogador Local.
// Atualizada na fase Update(dt) da simulação (e NUNCA dentro do Renderer!),
// garantindo que a replicação de rede (NetManager) leia estado puro de gameplay.
class PlayerAnimController {
public:
    void BindEvents(engine::EventBus& events) {
        events.Subscribe<EvSpellCast>([this](const EvSpellCast& ev) {
            TriggerCast(ev.castDurationSec);
        });
    }

    void Reset() {
        state_ = AnimState::Idle;
        animTime_ = 0.0f;
        castTimer_ = 0.0f;
        castDuration_ = 0.35f;
    }

    void TriggerCast(float durationSec) {
        castDuration_ = std::clamp(durationSec, 0.24f, 0.62f);
        castTimer_ = castDuration_;
        state_ = AnimState::Cast;
        animTime_ = 0.0f;
    }

    void Update(const Player& player, float dt) {
        if (castTimer_ > 0.0f) {
            castTimer_ = std::max(0.0f, castTimer_ - dt);
        }

        const float horizSpeed = std::sqrt(player.velocity.x * player.velocity.x +
                                           player.velocity.z * player.velocity.z);
        AnimState desired = AnimState::Idle;
        if (castTimer_ > 0.0f) {
            desired = AnimState::Cast;
        } else if (!player.grounded) {
            desired = AnimState::Jump;
        } else if (horizSpeed > 5.4f) {
            desired = AnimState::Run;
        } else if (horizSpeed > 0.35f) {
            desired = AnimState::Walk;
        }

        if (desired != state_) {
            state_ = desired;
            animTime_ = 0.0f;
        } else if (state_ != AnimState::Cast) {
            const float speedMult = (state_ == AnimState::Run) ? (0.85f + horizSpeed * 0.06f) : 1.0f;
            animTime_ += dt * speedMult;
        }
    }

    AnimState GetState() const { return state_; }
    uint8_t GetNetworkState() const { return static_cast<uint8_t>(state_); }
    float GetAnimTime() const { return animTime_; }
    bool IsCasting() const { return state_ == AnimState::Cast && castDuration_ > 0.0f; }

    float GetCastProgress01() const {
        if (castDuration_ <= 0.0001f) return 1.0f;
        return std::clamp(1.0f - (castTimer_ / castDuration_), 0.0f, 1.0f);
    }

private:
    AnimState state_ = AnimState::Idle;
    float animTime_ = 0.0f;
    float castTimer_ = 0.0f;
    float castDuration_ = 0.35f;
};
