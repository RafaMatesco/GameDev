#include "inventory.h"

#include <algorithm>
#include <cstdlib>

static const std::vector<ItemDef> kCatalog = {
    // Materiais (usados para evoluir base/forja/alquimia)
    { 0,  "Pedra Runica",        ItemRarity::Common,    ItemCategory::Material,    30, 1, 1, 5 },
    { 1,  "Essencia Eterea",     ItemRarity::Uncommon,  ItemCategory::Material,    65, 1, 1, 5 },
    { 2,  "Cristal Solar",       ItemRarity::Rare,      ItemCategory::Material,   120, 1, 2, 3 },
    { 3,  "Fragmento do Vazio",  ItemRarity::Epic,      ItemCategory::Material,   240, 2, 1, 3 },

    // Relíquias (valiosas para venda, tamanhos variados estilo Rob Run)
    { 4,  "Amuleto Quebrado",    ItemRarity::Common,    ItemCategory::Relic,       45, 1, 1, 1 },
    { 5,  "Calice Dourado",      ItemRarity::Uncommon,  ItemCategory::Relic,       95, 1, 2, 1 },
    { 6,  "Coroa Antiga",        ItemRarity::Rare,      ItemCategory::Relic,      190, 2, 1, 1 },
    { 7,  "Grimorio Proibido",   ItemRarity::Legendary, ItemCategory::Relic,      480, 2, 2, 1 },

    // Consumíveis (podem ir no Pouch ou Bag)
    { 8,  "Pocao de Vida",       ItemRarity::Common,    ItemCategory::Consumable,  40, 1, 1, 4 },
    { 9,  "Elixir de Mana",      ItemRarity::Uncommon,  ItemCategory::Consumable,  55, 1, 1, 4 },

    // Runas (equipáveis)
    { 10, "Runa de Fogo",        ItemRarity::Rare,      ItemCategory::Rune,       160, 1, 1, 1 },
    { 11, "Runa Gravitacional",  ItemRarity::Epic,      ItemCategory::Rune,       280, 1, 1, 1 },

    // Novos itens e Grimórios equipáveis
    { 12, "Estatua Astral",      ItemRarity::Legendary, ItemCategory::Relic,      620, 2, 2, 1 },
    { 13, "Grimorio Solar",      ItemRarity::Epic,      ItemCategory::Grimoire,   340, 2, 2, 1 },
    { 14, "Grimorio Abissal",    ItemRarity::Legendary, ItemCategory::Grimoire,   540, 2, 2, 1 },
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
        case ItemRarity::Common:    return Color{ 155, 165, 175, 255 };
        case ItemRarity::Uncommon:  return Color{  82, 200, 108, 255 };
        case ItemRarity::Rare:      return Color{  72, 160, 250, 255 };
        case ItemRarity::Epic:      return Color{ 182,  88, 250, 255 };
        case ItemRarity::Legendary: return Color{ 245, 192,  48, 255 };
    }
    return WHITE;
}

static ItemRarity RollRarity(bool isMain, bool isOuterIsland) {
    int r = std::rand() % 100;
    if (isMain) {
        if (r < 14) return ItemRarity::Legendary;
        if (r < 34) return ItemRarity::Epic;
        if (r < 64) return ItemRarity::Rare;
        if (r < 88) return ItemRarity::Uncommon;
        return ItemRarity::Common;
    }
    if (isOuterIsland) {
        if (r < 7)  return ItemRarity::Legendary;
        if (r < 22) return ItemRarity::Epic;
        if (r < 50) return ItemRarity::Rare;
        if (r < 80) return ItemRarity::Uncommon;
        return ItemRarity::Common;
    }
    if (r < 3)  return ItemRarity::Legendary;
    if (r < 10) return ItemRarity::Epic;
    if (r < 25) return ItemRarity::Rare;
    if (r < 55) return ItemRarity::Uncommon;
    return ItemRarity::Common;
}

std::vector<ItemInstance> RollVaultLoot(bool isMain, bool isOuterIsland) {
    Inventory tempGrid{};
    tempGrid.cols = 6;
    tempGrid.rows = 6;
    tempGrid.maxSlots = 36;

    int count = isMain ? (4 + std::rand() % 3) : (2 + std::rand() % 3);
    for (int i = 0; i < count; ++i) {
        ItemRarity targetRarity = RollRarity(isMain, isOuterIsland);
        std::vector<int> candidates;
        for (const auto& def : kCatalog) {
            if (def.rarity == targetRarity) {
                candidates.push_back(def.id);
            }
        }
        int chosenId = candidates.empty() ? 0 : candidates[std::rand() % candidates.size()];
        tempGrid.AddItem(chosenId, 1);
    }
    return tempGrid.items;
}

bool Inventory::IsCellUnlocked(int x, int y) const {
    if (x < 0 || y < 0 || x >= cols || y >= rows) return false;
    int idx = y * cols + x;
    return idx < maxSlots;
}

bool Inventory::CanPlaceAt(int id, int gx, int gy, int ignoreIndex) const {
    const ItemDef& def = GetItemDef(id);
    if (gx < 0 || gy < 0 || gx + def.gridW > cols || gy + def.gridH > rows) {
        return false;
    }
    for (int dy = 0; dy < def.gridH; ++dy) {
        for (int dx = 0; dx < def.gridW; ++dx) {
            if (!IsCellUnlocked(gx + dx, gy + dy)) {
                return false;
            }
        }
    }
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        if (i == ignoreIndex) continue;
        const auto& other = items[i];
        if (other.gx < 0 || other.gy < 0) continue;
        const ItemDef& odef = GetItemDef(other.id);
        bool overlapX = (gx < other.gx + odef.gridW) && (gx + def.gridW > other.gx);
        bool overlapY = (gy < other.gy + odef.gridH) && (gy + def.gridH > other.gy);
        if (overlapX && overlapY) {
            return false;
        }
    }
    return true;
}

bool Inventory::PlaceItemAt(int id, int quantity, int gx, int gy) {
    if (quantity <= 0) return false;
    const ItemDef& def = GetItemDef(id);

    // Verifica se soltou em cima de uma pilha compatível
    int existingIdx = FindItemAtCell(gx, gy);
    if (existingIdx >= 0 && items[existingIdx].id == id && def.maxStack > 1) {
        if (items[existingIdx].quantity + quantity <= def.maxStack) {
            items[existingIdx].quantity += quantity;
            return true;
        }
    }

    if (!CanPlaceAt(id, gx, gy, -1)) {
        return false;
    }
    items.push_back(ItemInstance{ id, quantity, gx, gy });
    return true;
}

int Inventory::FindItemAtCell(int cx, int cy) const {
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const auto& it = items[i];
        if (it.gx < 0 || it.gy < 0) continue;
        const ItemDef& def = GetItemDef(it.id);
        if (cx >= it.gx && cx < it.gx + def.gridW &&
            cy >= it.gy && cy < it.gy + def.gridH) {
            return i;
        }
    }
    return -1;
}

void Inventory::EnsureSpatialLayout() {
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        if (items[i].gx >= 0 && items[i].gy >= 0 && CanPlaceAt(items[i].id, items[i].gx, items[i].gy, i)) {
            continue;
        }
        items[i].gx = -1;
        items[i].gy = -1;
        bool placed = false;
        for (int y = 0; y < rows && !placed; ++y) {
            for (int x = 0; x < cols && !placed; ++x) {
                if (CanPlaceAt(items[i].id, x, y, i)) {
                    items[i].gx = x;
                    items[i].gy = y;
                    placed = true;
                }
            }
        }
    }
}

bool Inventory::AddItem(int id, int quantity) {
    if (quantity <= 0) return false;
    EnsureSpatialLayout();
    const ItemDef& def = GetItemDef(id);

    int remaining = quantity;
    if (def.maxStack > 1) {
        for (auto& item : items) {
            if (item.id == id && item.quantity < def.maxStack) {
                int space = def.maxStack - item.quantity;
                int add = std::min(space, remaining);
                item.quantity += add;
                remaining -= add;
                if (remaining <= 0) return true;
            }
        }
    }

    while (remaining > 0) {
        int chunk = std::min(remaining, std::max(1, def.maxStack));
        bool placed = false;
        for (int y = 0; y < rows && !placed; ++y) {
            for (int x = 0; x < cols && !placed; ++x) {
                if (CanPlaceAt(id, x, y, -1)) {
                    items.push_back(ItemInstance{ id, chunk, x, y });
                    placed = true;
                }
            }
        }
        if (!placed) {
            return remaining < quantity;
        }
        remaining -= chunk;
    }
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

int Inventory::GetTotalValueGold() const {
    int total = 0;
    for (const auto& item : items) {
        total += GetItemDef(item.id).valueGold * item.quantity;
    }
    return total;
}

void Inventory::Clear() {
    items.clear();
}
