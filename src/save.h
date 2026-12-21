#pragma once

#include "inventory.h"
#include <vector>

struct SaveData {
    int bankGold = 0;
    int totalRuns = 0;
    int totalExtractions = 0;
    int totalKills = 0;

    // Níveis de upgrade permanentes comprados no Hub
    int hpLevel = 0;       // +20 HP máx por nível
    int manaLevel = 0;     // +20 Mana máx por nível
    int damageLevel = 0;   // +20% dano por nível
    int backpackLevel = 0; // +4 slots na mochila por nível

    // Baú permanente (itens extraídos) e runa equipada
    std::vector<ItemInstance> stashItems;
    int equippedRuneId = -1;

    int GetUpgradeCost(int currentLevel) const;
    float GetMaxHp() const;
    float GetMaxMana() const;
    float GetDamageMultiplier() const;
    float GetSpeedMultiplier() const;
    int GetBackpackMaxSlots() const;
    int CountStashItem(int itemId) const;
    bool ConsumeStashItem(int itemId, int quantity = 1);
    void AddToStash(int itemId, int quantity = 1);
    bool SellFromStash(int index);

    bool Load(const char* path = "save.dat");
    bool Save(const char* path = "save.dat") const;
};
