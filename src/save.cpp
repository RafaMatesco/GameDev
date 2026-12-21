#include "save.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>

static void InitDefaultPouch(std::array<ItemInstance, 4>& pouch) {
    for (auto& slot : pouch) {
        slot.id = -1;
        slot.quantity = 0;
        slot.gx = 0;
        slot.gy = 0;
    }
}

SaveData::SaveData() {
    stashGrid.cols = 6;
    stashGrid.rows = 8;
    stashGrid.maxSlots = 48;
    InitDefaultPouch(pouchSlots);
}

SaveData::SaveData(const SaveData& other)
    : savePath(other.savePath),
      playerName(other.playerName),
      clanTag(other.clanTag),
      bankGold(other.bankGold),
      totalRuns(other.totalRuns),
      totalExtractions(other.totalExtractions),
      totalKills(other.totalKills),
      hpLevel(other.hpLevel),
      manaLevel(other.manaLevel),
      damageLevel(other.damageLevel),
      backpackLevel(other.backpackLevel),
      stashGrid(other.stashGrid),
      stashItems(stashGrid.items),
      equippedRuneId(other.equippedRuneId),
      equippedGrimoireId(other.equippedGrimoireId),
      pouchSlots(other.pouchSlots) {}

SaveData& SaveData::operator=(const SaveData& other) {
    if (this != &other) {
        savePath = other.savePath;
        playerName = other.playerName;
        clanTag = other.clanTag;
        bankGold = other.bankGold;
        totalRuns = other.totalRuns;
        totalExtractions = other.totalExtractions;
        totalKills = other.totalKills;
        hpLevel = other.hpLevel;
        manaLevel = other.manaLevel;
        damageLevel = other.damageLevel;
        backpackLevel = other.backpackLevel;
        stashGrid = other.stashGrid;
        equippedRuneId = other.equippedRuneId;
        equippedGrimoireId = other.equippedGrimoireId;
        pouchSlots = other.pouchSlots;
    }
    return *this;
}

int SaveData::GetUpgradeCost(int currentLevel) const {
    return 150 + currentLevel * 120;
}

float SaveData::GetMaxHp() const {
    return 100.0f + hpLevel * 20.0f;
}

float SaveData::GetMaxMana() const {
    float bonus = (equippedGrimoireId == 13) ? 25.0f : ((equippedGrimoireId == 14) ? 45.0f : 0.0f);
    return 100.0f + manaLevel * 20.0f + bonus;
}

float SaveData::GetDamageMultiplier() const {
    float mult = 1.0f + damageLevel * 0.20f;
    if (equippedRuneId == 10) mult += 0.15f;     // Runa de Fogo
    if (equippedGrimoireId == 13) mult += 0.15f; // Grimório Solar
    if (equippedGrimoireId == 14) mult += 0.28f; // Grimório Abissal
    return mult;
}

float SaveData::GetCooldownMultiplier() const {
    if (equippedGrimoireId == 14) return 0.82f;
    if (equippedGrimoireId == 13) return 0.90f;
    return 1.0f;
}

float SaveData::GetSpeedMultiplier() const {
    return (equippedRuneId == 11) ? 1.15f : 1.0f; // Runa Gravitacional
}

int SaveData::GetBackpackMaxSlots() const {
    int slots = 18 + backpackLevel * 6; // 3 linhas de 6 (18) até 6 linhas de 6 (36)
    return (slots > 36) ? 36 : slots;
}

int SaveData::GetPouchUnlockedSlots() const {
    int unlocked = 2 + (backpackLevel >= 1 ? 1 : 0) + (backpackLevel >= 2 ? 1 : 0);
    return (unlocked > 4) ? 4 : unlocked;
}

int SaveData::CountStashItem(int itemId) const {
    return stashGrid.CountItem(itemId);
}

bool SaveData::ConsumeStashItem(int itemId, int quantity) {
    if (quantity <= 0 || CountStashItem(itemId) < quantity) return false;
    for (int q = 0; q < quantity; ++q) {
        if (!stashGrid.ConsumeItem(itemId)) return false;
    }
    return true;
}

void SaveData::AddToStash(int itemId, int quantity) {
    if (quantity <= 0) return;
    stashGrid.AddItem(itemId, quantity);
}

bool SaveData::SellFromStash(int index) {
    if (index < 0 || index >= static_cast<int>(stashGrid.items.size())) {
        return false;
    }
    const ItemDef& def = GetItemDef(stashGrid.items[index].id);
    bankGold += def.valueGold;
    stashGrid.items[index].quantity--;
    if (stashGrid.items[index].quantity <= 0) {
        stashGrid.items.erase(stashGrid.items.begin() + index);
    }
    return true;
}

bool SaveData::Load(const char* path) {
    if (path && path[0] != '\0') {
        savePath = path;
    }
    std::FILE* f = std::fopen(savePath.c_str(), "r");
    if (!f) {
        return false;
    }

    stashGrid.Clear();
    InitDefaultPouch(pouchSlots);
    equippedRuneId = -1;
    equippedGrimoireId = -1;

    char line[160];
    while (std::fgets(line, sizeof(line), f)) {
        int val = 0;
        int id = 0, qty = 0, gx = -1, gy = -1, slot = 0;
        char strBuf[64]{};
        if (std::sscanf(line, "playerName=%63[^\n\r]", strBuf) == 1) playerName = strBuf;
        else if (std::sscanf(line, "clanTag=%63[^\n\r]", strBuf) == 1) clanTag = strBuf;
        else if (std::sscanf(line, "bankGold=%d", &val) == 1) bankGold = val;
        else if (std::sscanf(line, "totalRuns=%d", &val) == 1) totalRuns = val;
        else if (std::sscanf(line, "totalExtractions=%d", &val) == 1) totalExtractions = val;
        else if (std::sscanf(line, "totalKills=%d", &val) == 1) totalKills = val;
        else if (std::sscanf(line, "hpLevel=%d", &val) == 1) hpLevel = val;
        else if (std::sscanf(line, "manaLevel=%d", &val) == 1) manaLevel = val;
        else if (std::sscanf(line, "damageLevel=%d", &val) == 1) damageLevel = val;
        else if (std::sscanf(line, "backpackLevel=%d", &val) == 1) backpackLevel = val;
        else if (std::sscanf(line, "equippedRuneId=%d", &val) == 1) equippedRuneId = val;
        else if (std::sscanf(line, "equippedGrimoireId=%d", &val) == 1) equippedGrimoireId = val;
        else if (std::sscanf(line, "pouch=%d:%d:%d", &slot, &id, &qty) == 3) {
            if (slot >= 0 && slot < 4 && id >= 0 && qty > 0) {
                pouchSlots[slot] = ItemInstance{ id, qty, 0, 0 };
            }
        } else if (std::sscanf(line, "stashPos=%d:%d:%d:%d", &id, &qty, &gx, &gy) == 4) {
            if (!stashGrid.PlaceItemAt(id, qty, gx, gy)) {
                stashGrid.AddItem(id, qty);
            }
        } else if (std::sscanf(line, "stash=%d:%d", &id, &qty) == 2) {
            stashGrid.AddItem(id, qty);
        }
    }

    stashGrid.EnsureSpatialLayout();
    std::fclose(f);
    return true;
}

bool SaveData::Save(const char* path) const {
    const char* target = (path && path[0] != '\0') ? path : savePath.c_str();
    std::filesystem::path p(target);
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    std::FILE* f = std::fopen(target, "w");
    if (!f) {
        return false;
    }

    std::fprintf(f, "playerName=%s\n", playerName.c_str());
    std::fprintf(f, "clanTag=%s\n", clanTag.c_str());
    std::fprintf(f, "bankGold=%d\n", bankGold);
    std::fprintf(f, "totalRuns=%d\n", totalRuns);
    std::fprintf(f, "totalExtractions=%d\n", totalExtractions);
    std::fprintf(f, "totalKills=%d\n", totalKills);
    std::fprintf(f, "hpLevel=%d\n", hpLevel);
    std::fprintf(f, "manaLevel=%d\n", manaLevel);
    std::fprintf(f, "damageLevel=%d\n", damageLevel);
    std::fprintf(f, "backpackLevel=%d\n", backpackLevel);
    std::fprintf(f, "equippedRuneId=%d\n", equippedRuneId);
    std::fprintf(f, "equippedGrimoireId=%d\n", equippedGrimoireId);
    for (int i = 0; i < 4; ++i) {
        if (pouchSlots[i].id >= 0 && pouchSlots[i].quantity > 0) {
            std::fprintf(f, "pouch=%d:%d:%d\n", i, pouchSlots[i].id, pouchSlots[i].quantity);
        }
    }
    for (const auto& item : stashGrid.items) {
        std::fprintf(f, "stashPos=%d:%d:%d:%d\n", item.id, item.quantity, item.gx, item.gy);
    }

    std::fclose(f);
    return true;
}

std::vector<std::string> ListSaveSlots() {
    std::vector<std::string> slots;
    std::error_code ec;
    if (!std::filesystem::exists("saves", ec)) {
        std::filesystem::create_directories("saves", ec);
    }
    for (const auto& entry : std::filesystem::directory_iterator("saves", ec)) {
        if (entry.is_regular_file() && entry.path().extension() == ".dat") {
            slots.push_back(entry.path().string());
        }
    }
    std::sort(slots.begin(), slots.end());
    if (slots.empty()) {
        SaveData def{};
        def.savePath = "saves/mundo_1.dat";
        if (std::filesystem::exists("save.dat", ec)) {
            def.Load("save.dat");
            def.savePath = "saves/mundo_1.dat";
        }
        def.Save();
        slots.push_back(def.savePath);
    }
    return slots;
}

std::string CreateNextSaveSlot() {
    auto slots = ListSaveSlots();
    int nextIdx = 1;
    std::error_code ec;
    while (std::filesystem::exists("saves/mundo_" + std::to_string(nextIdx) + ".dat", ec)) {
        nextIdx++;
    }
    SaveData fresh{};
    fresh.savePath = "saves/mundo_" + std::to_string(nextIdx) + ".dat";
    fresh.playerName = "Aprendiz " + std::to_string(nextIdx);
    fresh.Save();
    return fresh.savePath;
}

bool DeleteSaveSlot(const std::string& path) {
    std::error_code ec;
    return std::filesystem::remove(path, ec);
}
