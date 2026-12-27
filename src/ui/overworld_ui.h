#pragma once

#include "../progression/save_system.h"
#include "../world/overworld_grid.h"

namespace grimor {

struct OverworldAction {
  bool travelRequested = false;
  ZoneId targetZone = ZoneId::Overworld;
  int targetHexId = -1;
  int purchaseHexId = -1;
  bool surrenderToPrison = false;
};

class OverworldUi {
public:
  OverworldAction Render(int screenW, int screenH, const OverworldGrid &grid,
                         const SaveProfileV3 &profile,
                         int forceHoverHexId = -1) const;
};

} // namespace grimor
