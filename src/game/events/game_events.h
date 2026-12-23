#pragma once

#include "../data/game_types.h"
#include "raylib.h"
#include <cstdint>

// Canais de Eventos Desacoplados de Gameplay (publicados via engine::EventBus).
// Eliminam flags manuais de polling (ex: antigo hitSoundPending) e permitem que Audio, HUD e VFX
// reajam a acontecimentos da simulação sem acoplamento cruzado.

struct EvSpellCast {
    ClassType casterClass = ClassType::FireMage;
    uint8_t slot = 0; // 0 = primário, 1 = utilitário 1, 2 = utilitário 2
    float castDurationSec = 0.35f;
    Vector3 origin{};
    Vector3 direction{};
    bool isHub = false;
};

struct EvDamageDealt {
    Vector3 worldPos{};
    float amount = 0.0f;
    Color color{ 255, 255, 255, 255 };
    bool killed = false;
};

struct EvVaultOpened {
    int vaultIndex = -1;
    Vector3 position{};
    bool isMain = false;
    int rewardGold = 0;
};

struct EvRunEnded {
    bool extracted = false;
    bool emergencyPortal = false;
};

struct EvConsumableUsed {
    int itemId = 0;
};
