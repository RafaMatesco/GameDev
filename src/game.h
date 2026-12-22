#pragma once

#include "raylib.h"
#include "inventory.h"
#include "magic.h"
#include "player.h"
#include "save.h"
#include "world.h"
#include <vector>

enum class RunPhase {
    MainMenu,
    Hub,
    Playing,
    Extracted,
    Defeated
};

enum class ContractId {
    WindRuins,
    SolarTower,
    ArcaneAbyss
};

enum class EnemyKind {
    Sentry, // equilibrado
    Scout,  // rápido, menor, dá strafe e atira rápido
    Brute,  // grande, lento, resistente, rajada de 3 orbes pesados
    Boss    // Mini-Boss Guardião do Santuário Norte (2 fases + barra no topo)
};

struct KillFeedEntry {
    char text[96]{};
    Color color{ WHITE };
    float lifetime = 4.5f;
    float maxLifetime = 4.5f;
};

struct Vault {
    Vector3 position{};
    int rewardGold = 150;
    float openProgress = 0.0f; // 0.0 a 1.0
    float openDuration = 1.6f;
    bool opened = false;
    bool isMain = false;
    bool isOuterIsland = false;
    Inventory grid{};
};

struct Enemy {
    EnemyKind kind = EnemyKind::Sentry;
    Vector3 position{};
    Vector3 patrolA{};
    Vector3 patrolB{};
    bool goingToB = true;

    float velocityY = 0.0f;
    bool grounded = true;

    float hp = 60.0f;
    float maxHp = 60.0f;
    float radius = 0.55f;
    float height = 1.85f;
    float baseSpeed = 3.2f;
    float preferredDist = 5.5f;
    float strafeSign = 1.0f;
    float strafeTimer = 2.0f;
    float hitFlashTimer = 0.0f;
    float attackCooldown = 0.0f;
    int rewardGold = 45;
    bool alive = true;

    BoundingBox GetBounds() const;
};

struct EnemyProjectile {
    Vector3 position{};
    Vector3 velocity{};
    float radius = 0.24f;
    float damage = 14.0f;
    float lifetime = 3.0f;
    Color color{ 255, 58, 88, 255 };
};

enum class RunModifier {
    None,
    LowGravity,      // saltos mais altos
    ArcaneStorm,     // colapso mais rápido + ouro extra
    ColossusAssault, // inimigos extras
    GoldenVaults     // recompensas de cofre aumentadas
};

struct DamageNumber {
    Vector3 position{};
    float amount = 0.0f;
    Color color{ WHITE };
    float lifetime = 0.85f;
    float maxLifetime = 0.85f;
};

struct ExtractionState {
    RunPhase phase = RunPhase::MainMenu;
    ContractId activeContract = ContractId::WindRuins;
    RunModifier activeModifier = RunModifier::None;
    std::vector<Vault> vaults;
    std::vector<Enemy> enemies;
    std::vector<EnemyProjectile> enemyProjectiles;
    std::vector<KillFeedEntry> killFeed;
    std::vector<DamageNumber> damageNumbers;

    float hitmarkerTimer = 0.0f;
    bool hitmarkerKill = false;
    bool hitSoundPending = false;
    float screenShakeTimer = 0.0f;
    float screenShakeIntensity = 0.0f;
    float damageIndicatorTimer = 0.0f;
    float damageIndicatorAngle = 0.0f;
    float dynamicEventTimer = 75.0f;
    float eclipseTimer = 0.0f;
    float runElapsedTime = 0.0f;
    float totalDamageDealt = 0.0f;
    float enemyHpScale = 1.0f;
    float enemyDmgScale = 1.0f;
    float enemyGoldScale = 1.0f;
    float activeWorldPower = 0.0f;

    SaveData save{};
    Inventory backpack{};
    int openVaultIndex = -1;
    bool inventoryOpen = false;

    int bagGold = 0;
    int enemiesDefeated = 0;
    int alarmLevel = 0;
    float collapseTimer = 150.0f;
    float maxCollapseTimer = 150.0f;

    Vector3 portalCenter{ 0.0f, 0.1f, 14.0f };
    float portalRadius = 2.6f;
    float extractProgress = 0.0f;
    float extractDuration = 3.5f;
    bool playerInPortal = false;
    bool nearClosedVault = false;
    bool nearOpenedVault = false;
    float activeVaultProgress = 0.0f;

    const char* statusMessage = "";
    float statusTimer = 0.0f;

    void ResetRun(bool goToPlaying = true, ContractId contract = ContractId::WindRuins,
                  float worldPower = -1.0f, int playerCount = 1);
    void Update(Player& player, const World& world, MagicSystem& magic, float dt);
    void ShowMessage(const char* msg, float duration = 2.5f);
    void AddKillFeed(const char* msg, Color color = WHITE);
    void TriggerHitFeedback(const Vector3& pos, float damage, Color color, bool killed);
    void AddScreenShake(float intensity, float duration);
    void SpawnEnemy(EnemyKind kind, const Vector3& a, const Vector3& b);
    static const char* GetContractName(ContractId id);
    static const char* GetModifierName(RunModifier mod);
};
