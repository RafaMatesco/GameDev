#pragma once

#include "raylib.h"
#include "magic.h"
#include "player.h"
#include "world.h"
#include <vector>

enum class RunPhase {
    Playing,
    Extracted,
    Defeated
};

struct Vault {
    Vector3 position{};
    int rewardGold = 150;
    float openProgress = 0.0f; // 0.0 a 1.0
    float openDuration = 1.6f;
    bool opened = false;
    bool isMain = false;
};

struct Enemy {
    Vector3 position{};
    Vector3 velocity{};
    Vector3 patrolA{};
    Vector3 patrolB{};
    bool goingToB = true;

    float hp = 60.0f;
    float maxHp = 60.0f;
    float radius = 0.55f;
    float height = 1.85f;
    float hitFlashTimer = 0.0f;
    float attackCooldown = 0.0f;
    int rewardGold = 45;
    bool alive = true;
};

struct EnemyProjectile {
    Vector3 position{};
    Vector3 velocity{};
    float radius = 0.24f;
    float damage = 14.0f;
    float lifetime = 3.0f;
};

struct ExtractionState {
    RunPhase phase = RunPhase::Playing;
    std::vector<Vault> vaults;
    std::vector<Enemy> enemies;
    std::vector<EnemyProjectile> enemyProjectiles;

    int bagGold = 0;
    int totalBankGold = 0; // persistido em memória por enquanto (Fase 4 salva em disco)
    int enemiesDefeated = 0;
    int alarmLevel = 0;
    float collapseTimer = 120.0f;
    float maxCollapseTimer = 120.0f;

    Vector3 portalCenter{ 0.0f, 0.1f, 14.0f };
    float portalRadius = 2.6f;
    float extractProgress = 0.0f; // 0.0 a 1.0
    float extractDuration = 3.5f;
    bool playerInPortal = false;
    bool nearClosedVault = false;
    float activeVaultProgress = 0.0f;

    const char* statusMessage = "";
    float statusTimer = 0.0f;

    void ResetRun();
    void Update(Player& player, const World& world, MagicSystem& magic, float dt);
    void ShowMessage(const char* msg, float duration = 2.5f);
    void SpawnEnemy(const Vector3& a, const Vector3& b, float hp = 60.0f);
};
