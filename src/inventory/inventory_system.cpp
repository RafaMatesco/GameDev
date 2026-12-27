#include "inventory_system.h"

namespace grimor {

bool GridInventory::CanPlaceAt(int x, int y, int w, int h,
                               int ignoreIdx) const {
  if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > cols_ || y + h > rows_)
    return false;
  for (size_t i = 0; i < items_.size(); ++i) {
    if (static_cast<int>(i) == ignoreIdx)
      continue;
    const auto &it = items_[i];
    const bool overlapX = (x < it.x + it.w) && (x + w > it.x);
    const bool overlapY = (y < it.y + it.h) && (y + h > it.y);
    if (overlapX && overlapY)
      return false;
  }
  return true;
}

bool GridInventory::TryPlaceExact(int x, int y, const ItemDef &def, int count) {
  if (count <= 0)
    return false;
  if (!CanPlaceAt(x, y, def.gridW, def.gridH))
    return false;
  items_.push_back(
      GridItemInstance{def.id, x, y, def.gridW, def.gridH, count});
  return true;
}

bool GridInventory::TryAddItem(const ItemDef &def, int count) {
  if (count <= 0)
    return false;
  // Empilha itens 1x1 consumíveis/comuns já existentes
  if (def.gridW == 1 && def.gridH == 1 && !def.isCargo) {
    for (auto &it : items_) {
      if (it.itemId == def.id && it.count < 20) {
        it.count += count;
        return true;
      }
    }
  }
  for (int y = 0; y <= rows_ - def.gridH; ++y) {
    for (int x = 0; x <= cols_ - def.gridW; ++x) {
      if (CanPlaceAt(x, y, def.gridW, def.gridH)) {
        items_.push_back(
            GridItemInstance{def.id, x, y, def.gridW, def.gridH, count});
        return true;
      }
    }
  }
  return false;
}

bool GridInventory::RemoveIndex(size_t idx) {
  if (idx >= items_.size())
    return false;
  items_.erase(items_.begin() + static_cast<ptrdiff_t>(idx));
  return true;
}

int GridInventory::TotalValue(const GameDatabase &db) const {
  int sum = 0;
  for (const auto &it : items_) {
    if (const ItemDef *def = db.FindItem(it.itemId)) {
      sum += def->valueEther * it.count;
    }
  }
  return sum;
}

int GridInventory::TotalItemCount() const {
  int sum = 0;
  for (const auto &it : items_)
    sum += it.count;
  return sum;
}

bool PlayerInventoryState::QuickTransfer(GridInventory &src, size_t idx,
                                         GridInventory &dst,
                                         const GameDatabase &db) {
  if (idx >= src.Items().size())
    return false;
  const GridItemInstance inst = src.Items()[idx];
  const ItemDef *def = db.FindItem(inst.itemId);
  if (!def)
    return false;
  if (!dst.TryAddItem(*def, inst.count))
    return false;
  src.RemoveIndex(idx);
  return true;
}

int PlayerInventoryState::TakeAll(GridInventory &src, GridInventory &dst,
                                  const GameDatabase &db) {
  int moved = 0;
  for (size_t i = src.Items().size(); i > 0; --i) {
    if (QuickTransfer(src, i - 1, dst, db))
      ++moved;
  }
  return moved;
}

int PlayerInventoryState::LoseBagLootOnSurrender(const GameDatabase &db) {
  const int lostValue = bag.TotalValue(db);
  bag.Clear();
  return lostValue;
}

void PlayerInventoryState::OnDeathClearVulnerable() {
  bag.Clear();
}

} // namespace grimor
