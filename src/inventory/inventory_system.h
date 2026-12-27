#pragma once

#include "../data/game_database.h"

#include <string>
#include <vector>

namespace grimor {

struct GridItemInstance {
  std::string itemId;
  int x = 0;
  int y = 0;
  int w = 1;
  int h = 1;
  int count = 1;
};

class GridInventory {
public:
  GridInventory(int cols = 6, int rows = 8) : cols_(cols), rows_(rows) {}

  int Cols() const { return cols_; }
  int Rows() const { return rows_; }

  bool CanPlaceAt(int x, int y, int w, int h, int ignoreIdx = -1) const;
  bool TryPlaceExact(int x, int y, const ItemDef &def, int count = 1);
  bool TryAddItem(const ItemDef &def, int count = 1);
  bool RemoveIndex(size_t idx);
  void Clear() { items_.clear(); }

  int TotalValue(const GameDatabase &db) const;
  int TotalItemCount() const;

  const std::vector<GridItemInstance> &Items() const { return items_; }
  std::vector<GridItemInstance> &Items() { return items_; }

private:
  int cols_ = 6;
  int rows_ = 8;
  std::vector<GridItemInstance> items_;
};

struct EquipmentSlots {
  std::string maskId = "ski_mask";
  std::string primaryWeapon = "pistol_9mm";
  std::string armorVest = "Colete Leve";
  std::string backpack = "Mochila Tatica";
};

struct PlayerInventoryState {
  GridInventory bag{6, 8};
  GridInventory vehicleTrunk{6, 8};
  GridInventory vehicleCargo{6, 4};
  GridInventory nightstandSafe{4, 4}; // Cofre/mesa da base (ou armazenamento seguro)
  EquipmentSlots equipment{};

  bool QuickTransfer(GridInventory &src, size_t idx, GridInventory &dst,
                     const GameDatabase &db);
  int TakeAll(GridInventory &src, GridInventory &dst, const GameDatabase &db);

  // Rendição ou morte criminal: perde todo o saque carregado na mochila
  int LoseBagLootOnSurrender(const GameDatabase &db);
  void OnDeathClearVulnerable();
};

} // namespace grimor
