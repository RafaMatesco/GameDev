#pragma once

#include "../data/game_database.h"
#include "../inventory/inventory_system.h"
#include "../progression/save_system.h"
#include "../world/overworld_grid.h"
#include "desert_macro_sim.h"

#include <cstdint>
#include <string>
#include <vector>

namespace grimor {

enum class BlackMarketTab : uint8_t {
  Gear = 0,
  Vehicles = 1,
  Construction = 2
};

struct BlackMarketItem {
  std::string itemId;
  std::string displayName;
  BlackMarketTab tab = BlackMarketTab::Gear;
  int64_t basePrice = 1000;
  bool isWeapon = false;
  bool isGearOrTool = false;
  int requiredJailYears = 0; // Desbloqueio permanente via Prison!
};

struct FederalRaidReport {
  int64_t confiscatedWealth = 0;
  int jailYearsAdded = 0;
  int totalJailYears = 0;
  std::vector<std::string> newlyUnlockedTattoos;
};

class SupportNodesSim {
public:
  static constexpr float kHubLaunderingFee = 0.15f; // 15% taxa no HUB
  static constexpr int64_t kWealthPerJailYear = 150000;

  static std::vector<BlackMarketItem> BlackMarketCatalog();
  static int64_t EffectiveBlackMarketPrice(const BlackMarketItem &entry,
                                           const OverworldGrid &grid,
                                           const SaveProfileV3 &profile);

  // HUB: Black Market, Lavagem 15%, Cofre Dinheiro Vivo, Roleta, Carro Gratis
  static MacroOutcome BuyBlackMarketItem(const BlackMarketItem &entry,
                                         const OverworldGrid &grid,
                                         SaveProfileV3 &profile,
                                         PlayerInventoryState &inv,
                                         const GameDatabase &db);
  static MacroOutcome LaunderAtHub(int64_t dirtyAmount, SaveProfileV3 &profile);
  static MacroOutcome DepositHubCashSafe(int64_t amount,
                                         SaveProfileV3 &profile);
  static MacroOutcome WithdrawHubCashSafe(int64_t amount,
                                          SaveProfileV3 &profile);
  static MacroOutcome PlayRoulette(int64_t bet, bool betRed,
                                   SaveProfileV3 &profile,
                                   int forceRollOverride = -1);

  // Sales Center: Bonus territorial (+10/+20/+30%) + Informantes
  static int ComputeSalesCenterBonusPct(const OverworldGrid &grid,
                                        const SaveProfileV3 &profile);
  static MacroOutcome SellLootAtSalesCenter(PlayerInventoryState &inv,
                                            const GameDatabase &db,
                                            const OverworldGrid &grid,
                                            SaveProfileV3 &profile);
  static std::vector<std::string> QueryInformants(const OverworldGrid &grid);

  // Prison & Federal Raid (Wipe de 7 Dias)
  static int64_t ComputeTotalWealth(const SaveProfileV3 &profile,
                                    const PlayerInventoryState &inv,
                                    const GameDatabase &db,
                                    const OverworldGrid &grid);
  static int CalculateJailYearsFromWealth(int64_t totalWealth);
  static std::vector<std::string> SyncPermanentJailUnlocks(SaveProfileV3 &profile);

  static FederalRaidReport TriggerFederalRaid(SaveProfileV3 &profile,
                                              PlayerInventoryState &inv,
                                              const GameDatabase &db,
                                              OverworldGrid &grid);
  static FederalRaidReport SurrenderToFederals(SaveProfileV3 &profile,
                                               PlayerInventoryState &inv,
                                               const GameDatabase &db,
                                               OverworldGrid &grid);
};

} // namespace grimor
