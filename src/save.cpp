#include "save.h"

#include <cstdio>

int SaveData::GetUpgradeCost(int currentLevel) const {
    return 150 + currentLevel * 120;
}

float SaveData::GetMaxHp() const {
    return 100.0f + hpLevel * 20.0f;
}

float SaveData::GetMaxMana() const {
    return 100.0f + manaLevel * 20.0f;
}

float SaveData::GetDamageMultiplier() const {
    float mult = 1.0f + damageLevel * 0.20f;
    if (equippedRuneId == 10) mult += 0.15f; // Runa de Fogo
    return mult;
}

float SaveData::GetSpeedMultiplier() const {
    return (equippedRuneId == 11) ? 1.15f : 1.0f; // Runa Gravitacional
}

int SaveData::GetBackpackMaxSlots() const {
    int slots = 12 + backpackLevel * 4;
    return (slots > 24) ? 24 : slots;
}

int SaveData::CountStashItem(int itemId) const {
    int total = 0;
    for (const auto& item : stashItems) {
        if (item.id == itemId) total += item.quantity;
    }
    return total;
}

bool SaveData::ConsumeStashItem(int itemId, int quantity) {
    if (quantity <= 0 || CountStashItem(itemId) < quantity) return false;
    for (int i = 0; i < static_cast<int>(stashItems.size()); ++i) {
        if (stashItems[i].id == itemId) {
            stashItems[i].quantity -= quantity;
            if (stashItems[i].quantity <= 0) {
                stashItems.erase(stashItems.begin() + i);
            }
            return true;
        }
    }
    return false;
}

void SaveData::AddToStash(int itemId, int quantity) {
    if (quantity <= 0) return;
    for (auto& item : stashItems) {
        if (item.id == itemId) {
            item.quantity += quantity;
            return;
        }
    }
    stashItems.push_back(ItemInstance{ itemId, quantity });
}

bool SaveData::SellFromStash(int index) {
    if (index < 0 || index >= static_cast<int>(stashItems.size())) {
        return false;
    }
    const ItemDef& def = GetItemDef(stashItems[index].id);
    bankGold += def.valueGold;
    stashItems[index].quantity--;
    if (stashItems[index].quantity <= 0) {
        stashItems.erase(stashItems.begin() + index);
    }
    return true;
}

bool SaveData::Load(const char* path) {
    std::FILE* f = std::fopen(path, "r");
    if (!f) {
        return false;
    }

    stashItems.clear();
    char line[128];
    while (std::fgets(line, sizeof(line), f)) {
        int val = 0;
        int id = 0, qty = 0;
        if (std::sscanf(line, "bankGold=%d", &val) == 1) bankGold = val;
        else if (std::sscanf(line, "totalRuns=%d", &val) == 1) totalRuns = val;
        else if (std::sscanf(line, "totalExtractions=%d", &val) == 1) totalExtractions = val;
        else if (std::sscanf(line, "totalKills=%d", &val) == 1) totalKills = val;
        else if (std::sscanf(line, "hpLevel=%d", &val) == 1) hpLevel = val;
        else if (std::sscanf(line, "manaLevel=%d", &val) == 1) manaLevel = val;
        else if (std::sscanf(line, "damageLevel=%d", &val) == 1) damageLevel = val;
        else if (std::sscanf(line, "backpackLevel=%d", &val) == 1) backpackLevel = val;
        else if (std::sscanf(line, "equippedRuneId=%d", &val) == 1) equippedRuneId = val;
        else if (std::sscanf(line, "stash=%d:%d", &id, &qty) == 2) AddToStash(id, qty);
    }

    std::fclose(f);
    return true;
}

bool SaveData::Save(const char* path) const {
    std::FILE* f = std::fopen(path, "w");
    if (!f) {
        return false;
    }

    std::fprintf(f, "bankGold=%d\n", bankGold);
    std::fprintf(f, "totalRuns=%d\n", totalRuns);
    std::fprintf(f, "totalExtractions=%d\n", totalExtractions);
    std::fprintf(f, "totalKills=%d\n", totalKills);
    std::fprintf(f, "hpLevel=%d\n", hpLevel);
    std::fprintf(f, "manaLevel=%d\n", manaLevel);
    std::fprintf(f, "damageLevel=%d\n", damageLevel);
    std::fprintf(f, "backpackLevel=%d\n", backpackLevel);
    std::fprintf(f, "equippedRuneId=%d\n", equippedRuneId);
    for (const auto& item : stashItems) {
        std::fprintf(f, "stash=%d:%d\n", item.id, item.quantity);
    }

    std::fclose(f);
    return true;
}
