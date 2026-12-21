#pragma once

#include "raylib.h"
#include "inventory.h"
#include "magic.h"
#include "player.h"
#include "save.h"
#include "world.h"
#include <vector>

enum class RunPhase {
    Hub,
    Playing,
    Extracted,
    Defeated
};

enum class EnemyKind {
    Sentry, // equilibrado
    Scout,  // rápido, menor, dá strafe e atira rápido
    Brute   // grande, lento, resistente, rajada de 3 orbes pesados
};

struct Vault {
    Vector3 position{};
    int rewardGold = 150;
    float openProgress = 0.0f; // 0.0 a 1.0
    float openDuration = 1.6f;
    bool opened = false;
    bool isMain = false;
    bool isOuterIsland = false;
    std::vector<ItemInstance> loot;
};

struct Enemy {
    EnemyKind kind = EnemyKind::Sentry;
    Vector3 position{};
    Vector3 patrolA{};
    Vector3 patrolB{};
    bool goingToB = true;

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

struct ExtractionState {
    RunPhase phase = RunPhase::Hub;
    std::vector<Vault> vaults;
    std::vector<Enemy> enemies;
    std::vector<EnemyProjectile> enemyProjectiles;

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

    void ResetRun(bool goToPlaying = true);
    void Update(Player& player, const World& world, MagicSystem& magic, float dt);
    void ShowMessage(const char* msg, float duration = 2.5f);
    void SpawnEnemy(EnemyKind kind, const Vector3& a, const Vector3& b);
};
