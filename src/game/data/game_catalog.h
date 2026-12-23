#pragma once

#include "game_types.h"
#include "raylib.h"

// Data Assets Imutáveis (Padrão ScriptableObject / Resource):
// Concentram todos os atributos estáticos de classes/grimórios, arquétipos de inimigos, contratos e caminhos 3D,
// deixando nas instâncias em runtime apenas o estado mutável (posição, velocidade, HP atual, cooldowns).

struct SpellVariantDef {
    float manaCost = 10.0f;
    float cooldown = 0.30f;
    float speed = 34.0f;
    float radius = 0.20f;
    float baseDamage = 20.0f;
    float splashRadius = 0.0f;
    float knockback = 0.0f;
    int projectileCount = 1;
    float spread = 0.0f;
    bool piercing = false;
    Color color{ 255, 128, 40, 255 };
};

struct ClassGrimoireDef {
    ClassType type = ClassType::FireMage;
    const char* className = "";
    const char* forgeButtonLabel = "";
    const char* primaryName = "";
    const char* utility1Name = "";
    const char* utility2Name = "";

    // Passivas da classe
    float manaRegenMult = 1.0f;
    float staminaRegenMult = 1.0f;
    float moveSpeedMult = 1.0f;
    float damageTakenMult = 1.0f;

    // Representação visual e sonora
    OutfitRigId outfitRig = OutfitRigId::Mage;
    WeaponVisualId weaponVisual = WeaponVisualId::Staff;
    bool femaleBody = false;
    bool hasHood = true;
    Color modelTint{ 255, 255, 255, 255 };
    Color forgeActiveBg{ 165, 68, 38, 240 };
    bool usesGravityCastSfx = false;
    float castSfxPitch = 1.0f;

    // Atributos do ataque primário (Normal vs Carregado >= 75%)
    SpellVariantDef primaryNormal{};
    SpellVariantDef primaryCharged{};
};

struct EnemyArchetypeDef {
    EnemyKind kind = EnemyKind::Sentry;
    const char* displayName = "";
    float baseHp = 65.0f;
    float radius = 0.46f;
    float height = 1.35f;
    float baseSpeed = 2.3f;
    float preferredDist = 6.5f;
    int rewardGold = 45;
    float knockbackResist = 1.0f;
    float strafePeriod = 2.6f;
    float strafeWeight = 0.45f;

    // Representação visual e minimapa
    bool usesImpModel = false;
    float visualScale = 1.45f;
    float animFps = 28.0f;
    Color modelTint{ 255, 255, 255, 255 };
    Color minimapColor{ 240, 72, 78, 255 };
};

struct ContractDef {
    ContractId id = ContractId::WindRuins;
    const char* name = "";
    const char* menuCardLabel = "";
    float collapseDurationSec = 900.0f;
    float difficultyMult = 1.0f;
    Color skyColor{ 148, 194, 236, 255 };
    Color cardBgColor{ 36, 62, 58, 238 };
    Color cardBorderColor{ 95, 220, 165, 220 };
};

const ClassGrimoireDef& GetClassDef(ClassType type);
const EnemyArchetypeDef& GetEnemyArchetype(EnemyKind kind);
const ContractDef& GetContractDef(ContractId id);
const char* GetModifierName(RunModifier mod);
const char* GetSceneryModelPath(SceneryModelId id);
const char* GetWeaponModelPath(WeaponVisualId id);
const char* GetOutfitModelPath(OutfitRigId id);
