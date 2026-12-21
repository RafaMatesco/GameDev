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
    Rune
};

struct ItemInstance {
    int id = 0; // índice na tabela de itens
    int quantity = 1;
};

struct ItemDef {
    int id = 0;
    const char* name = "";
    ItemRarity rarity = ItemRarity::Common;
    ItemCategory category = ItemCategory::Material;
    int valueGold = 25;
};

const std::vector<ItemDef>& GetItemCatalog();
const ItemDef& GetItemDef(int id);
const char* GetRarityName(ItemRarity rarity);
Color GetRarityColor(ItemRarity rarity);

std::vector<ItemInstance> RollVaultLoot(bool isMain, bool isOuterIsland);

struct Inventory {
    static constexpr int kBackpackSlots = 12;
    std::vector<ItemInstance> items;
    int maxSlots = kBackpackSlots;

    bool AddItem(int id, int quantity = 1);
    bool RemoveAt(int index);
    bool ConsumeItem(int id);
    int CountItem(int id) const;
    void Clear();
};
