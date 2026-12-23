#pragma once

#include "raylib.h"
#include <string>
#include <vector>

enum class ItemRarity {
    Common,
    Uncommon,
    Rare,
    Epic,
    Legendary
};

enum class ItemCategory {
    Material,
    Relic,
    Consumable,
    Rune,
    Grimoire
};

struct ItemInstance {
    int id = 0;       // índice na tabela de itens
    int quantity = 1;
    int gx = -1;      // coluna na grade espacial (-1 = auto)
    int gy = -1;      // linha na grade espacial (-1 = auto)
};

struct ItemDef {
    int id = 0;
    const char* name = "";
    ItemRarity rarity = ItemRarity::Common;
    ItemCategory category = ItemCategory::Material;
    int valueGold = 25;
    int gridW = 1;    // largura na grade espacial (estilo Rob Run)
    int gridH = 1;    // altura na grade espacial
    int maxStack = 1;
};

const std::vector<ItemDef>& GetItemCatalog();
const ItemDef& GetItemDef(int id);
const char* GetRarityName(ItemRarity rarity);
Color GetRarityColor(ItemRarity rarity);

std::vector<ItemInstance> RollVaultLoot(bool isMain, bool isOuterIsland);

struct Inventory {
    static constexpr int kDefaultCols = 6;
    static constexpr int kDefaultRows = 4;

    std::vector<ItemInstance> items;
    int cols = kDefaultCols;
    int rows = kDefaultRows;
    int maxSlots = 24; // células ativas (cols * activeRows ou limite de slots desbloqueados)

    bool IsCellUnlocked(int x, int y) const;
    bool CanPlaceAt(int id, int gx, int gy, int ignoreIndex = -1) const;
    bool PlaceItemAt(int id, int quantity, int gx, int gy);
    int FindItemAtCell(int cx, int cy) const;
    void EnsureSpatialLayout();

    bool AddItem(int id, int quantity = 1);
    bool RemoveAt(int index);
    bool ConsumeItem(int id);
    int CountItem(int id) const;
    int GetTotalValueGold() const;
    void Clear();
};
