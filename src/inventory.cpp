#include "inventory.h"

#include <cstdlib>

static const std::vector<ItemDef> kCatalog = {
    // Materiais (usados para evoluir base/forja)
    { 0, "Pedra Runica",       ItemRarity::Common,    ItemCategory::Material,   30 },
    { 1, "Essencia Eterea",    ItemRarity::Uncommon,  ItemCategory::Material,   65 },
    { 2, "Cristal Solar",      ItemRarity::Rare,      ItemCategory::Material,  120 },
    { 3, "Fragmento do Vazio", ItemRarity::Epic,      ItemCategory::Material,  240 },

    // Relíquias (valiosas para venda)
    { 4, "Amuleto Quebrado",   ItemRarity::Common,    ItemCategory::Relic,      45 },
    { 5, "Calice Dourado",     ItemRarity::Uncommon,  ItemCategory::Relic,      95 },
    { 6, "Coroa Antiga",       ItemRarity::Rare,      ItemCategory::Relic,     190 },
    { 7, "Grimorio Proibido",  ItemRarity::Legendary, ItemCategory::Relic,     480 },

    // Consumíveis
    { 8, "Pocao de Vida",      ItemRarity::Common,    ItemCategory::Consumable, 40 },
    { 9, "Elixir de Mana",     ItemRarity::Uncommon,  ItemCategory::Consumable, 55 },

    // Runas (equipáveis/passivas)
    { 10, "Runa de Fogo",      ItemRarity::Rare,      ItemCategory::Rune,      160 },
    { 11, "Runa Gravitacional",ItemRarity::Epic,      ItemCategory::Rune,      280 },
};

const std::vector<ItemDef>& GetItemCatalog() {
    return kCatalog;
}

const ItemDef& GetItemDef(int id) {
    if (id >= 0 && id < static_cast<int>(kCatalog.size())) {
        return kCatalog[id];
    }
    return kCatalog[0];
}

const char* GetRarityName(ItemRarity rarity) {
    switch (rarity) {
        case ItemRarity::Common:    return "Comum";
        case ItemRarity::Uncommon:  return "Incomum";
        case ItemRarity::Rare:      return "Raro";
        case ItemRarity::Epic:      return "Epico";
        case ItemRarity::Legendary: return "Lendario";
    }
    return "Comum";
}

Color GetRarityColor(ItemRarity rarity) {
    switch (rarity) {
        case ItemRarity::Common:    return Color{ 185, 192, 200, 255 };
        case ItemRarity::Uncommon:  return Color{  90, 205, 115, 255 };
        case ItemRarity::Rare:      return Color{  85, 165, 255, 255 };
        case ItemRarity::Epic:      return Color{ 188,  98, 255, 255 };
        case ItemRarity::Legendary: return Color{ 255, 198,  55, 255 };
    }
    return WHITE;
}

static ItemRarity RollRarity(bool isMain, bool isOuterIsland) {
    int r = std::rand() % 100;
    if (isMain) {
        if (r < 12) return ItemRarity::Legendary;
        if (r < 32) return ItemRarity::Epic;
        if (r < 62) return ItemRarity::Rare;
        if (r < 88) return ItemRarity::Uncommon;
        return ItemRarity::Common;
    }
    if (isOuterIsland) {
        if (r < 6)  return ItemRarity::Legendary;
        if (r < 20) return ItemRarity::Epic;
        if (r < 48) return ItemRarity::Rare;
        if (r < 80) return ItemRarity::Uncommon;
        return ItemRarity::Common;
    }
    if (r < 2)  return ItemRarity::Legendary;
    if (r < 8)  return ItemRarity::Epic;
    if (r < 22) return ItemRarity::Rare;
    if (r < 50) return ItemRarity::Uncommon;
    return ItemRarity::Common;
}

std::vector<ItemInstance> RollVaultLoot(bool isMain, bool isOuterIsland) {
    std::vector<ItemInstance> loot;
    int count = isMain ? (4 + std::rand() % 2) : (2 + std::rand() % 3);

    for (int i = 0; i < count; ++i) {
        ItemRarity targetRarity = RollRarity(isMain, isOuterIsland);
        std::vector<int> candidates;
        for (const auto& def : kCatalog) {
            if (def.rarity == targetRarity) {
                candidates.push_back(def.id);
            }
        }
        int chosenId = candidates.empty() ? 0 : candidates[std::rand() % candidates.size()];
        loot.push_back(ItemInstance{ chosenId, 1 });
    }
    return loot;
}

bool Inventory::AddItem(int id, int quantity) {
    if (quantity <= 0) return false;
    // Tenta empilhar se já existir
    for (auto& item : items) {
        if (item.id == id) {
            item.quantity += quantity;
            return true;
        }
    }
    if (static_cast<int>(items.size()) >= maxSlots) {
        return false;
    }
    items.push_back(ItemInstance{ id, quantity });
    return true;
}

bool Inventory::RemoveAt(int index) {
    if (index < 0 || index >= static_cast<int>(items.size())) {
        return false;
    }
    items.erase(items.begin() + index);
    return true;
}

bool Inventory::ConsumeItem(int id) {
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        if (items[i].id == id && items[i].quantity > 0) {
            items[i].quantity--;
            if (items[i].quantity <= 0) {
                items.erase(items.begin() + i);
            }
            return true;
        }
    }
    return false;
}

int Inventory::CountItem(int id) const {
    int total = 0;
    for (const auto& item : items) {
        if (item.id == id) total += item.quantity;
    }
    return total;
}

void Inventory::Clear() {
    items.clear();
}
