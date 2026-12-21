#pragma once

struct SaveData {
    int bankGold = 0;
    int totalRuns = 0;
    int totalExtractions = 0;
    int totalKills = 0;

    // Níveis de upgrade permanentes comprados no Hub
    int hpLevel = 0;     // +20 HP máx por nível
    int manaLevel = 0;   // +20 Mana máx por nível
    int damageLevel = 0; // +20% dano por nível

    int GetUpgradeCost(int currentLevel) const;
    float GetMaxHp() const;
    float GetMaxMana() const;
    float GetDamageMultiplier() const;

    bool Load(const char* path = "save.dat");
    bool Save(const char* path = "save.dat") const;
};
