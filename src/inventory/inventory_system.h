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
  std::string boundGrimoireId = "grimoire_fire"; // Soulbound (nunca perdido)
  std::string focusWeapon = "Cajado Rúnico";
  std::string cloakArmor = "Manto de Vespera";
  std::string backpack = "Bolsa de Contrabandista";
};

struct PlayerInventoryState {
  GridInventory bag{6, 8};
  GridInventory vehicleTrunk{6, 8};
  GridInventory vehicleCargo{6, 4};
  GridInventory sealedPouch{2, 2}; // Protegido ao morrer!
  EquipmentSlots equipment{};

  int purifiedEther = 12500;
  int markedEther = 0;
  int magicStage = 9; // Estágio 9 -> 0
  int essenceXp = 0;

  bool QuickTransfer(GridInventory &src, size_t idx, GridInventory &dst,
                     const GameDatabase &db);
  int TakeAll(GridInventory &src, GridInventory &dst, const GameDatabase &db);

  // Rendição: perde apenas saque da bolsa (preserva equipamento e bolso selado)
  int LoseBagLootOnSurrender(const GameDatabase &db);
  // Morte: perde bolsa (preserva Grimório vinculado e Bolso Selado)
  void OnDeathClearVulnerable();
};

} // namespace grimor
