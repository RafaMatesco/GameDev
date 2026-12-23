#pragma once

#include "inventory.h"
#include <array>
#include <string>
#include <vector>

struct SaveData {
    std::string savePath = "saves/mundo_1.dat";
    std::string playerName = "Aprendiz";
    std::string clanTag = "";
    int bankGold = 0;
    int totalRuns = 0;
    int totalExtractions = 0;
    int totalKills = 0;

    // Níveis de upgrade permanentes comprados no Hub
    int hpLevel = 0;       // +20 HP máx por nível
    int manaLevel = 0;     // +20 Mana máx por nível
    int damageLevel = 0;   // +20% dano por nível
    int backpackLevel = 0; // +6 células ativas na mochila por nível (12 -> 18 -> 24 -> 30 -> 36)

    // Baú permanente em grade espacial (6x8 = 48 células)
    Inventory stashGrid{};
    // Compatibilidade de acesso direto aos itens do baú
    std::vector<ItemInstance>& stashItems = stashGrid.items;

    // Equipamentos e Pouch (Bolsa Segura estilo Rob Run - nunca se perde ao morrer!)
    int equippedRuneId = -1;
    int equippedGrimoireId = -1;
    std::array<ItemInstance, 4> pouchSlots{}; // id < 0 significa vazio

    SaveData();
    SaveData(const SaveData& other);
    SaveData& operator=(const SaveData& other);

    int GetUpgradeCost(int currentLevel) const;
    float GetMaxHp() const;
    float GetMaxMana() const;
    float GetDamageMultiplier() const;
    float GetCooldownMultiplier() const;
    float GetSpeedMultiplier() const;
    int GetBackpackMaxSlots() const;
    int GetPouchUnlockedSlots() const;

    int CountStashItem(int itemId) const;
    bool ConsumeStashItem(int itemId, int quantity = 1);
    void AddToStash(int itemId, int quantity = 1);
    bool SellFromStash(int index);

    bool Load(const char* path = nullptr);
    bool Save(const char* path = nullptr) const;
};

std::vector<std::string> ListSaveSlots();
std::string CreateNextSaveSlot();
bool DeleteSaveSlot(const std::string& path);
