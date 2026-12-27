#pragma once

#include "../data/game_database.h"
#include "../inventory/inventory_system.h"
#include "../progression/save_system.h"
#include "../world/overworld_grid.h"

#include "raylib.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace grimor {

struct AdjacencyModifiers {
  float weaponCostMult = 1.0f;    // ArmsFactory: -15% cumulativo
  float gearCostMult = 1.0f;      // GearFactory: -10% cumulativo
  int bonusDefense = 0;           // Bunker: +3 defesa por estrutura
  float benchSpeedMult = 1.0f;    // Laboratory: +20% velocidade bancada
  float extraYieldChance = 0.0f;  // Reservoir: +50% chance rendimento extra
  bool hasAlliedGuards = false;   // AbandonedCheckpoint: guardas IA aliados
  float cargoValueMult = 1.0f;    // BlackMarketHub: +12% valor Cargo
};

struct TaxVanState {
  int hexId = -1;
  int64_t accumulatedTax = 0;
  bool collecting = false;
  bool globalAlertActive = false;
  float collectProgressSec = 0.0f;
  static constexpr float kCollectDurationSec = 30.0f;
};

struct RivalBaseState {
  int hexId = -1;
  std::string clanName;
  int defenseScore = 3;
  int maxDefenseScore = 3;
  bool breached = false;
  float breachTimerSec = 0.0f;     // 180s aberto apos breach
  float decoderChannelSec = 0.0f;  // 10s por Breach Decoder
  bool decoderActive = false;
  int64_t vaultDirtyCash = 65000;
  bool looted = false;
  Vector3 panelPos{22.0f, 0.0f, -12.0f};
  static constexpr int kDecoderPower = 5;
  static constexpr float kDecoderChannelDurationSec = 10.0f;
  static constexpr float kBreachOpenDurationSec = 180.0f;
};

struct DesertBot {
  std::string name;
  bool allied = false; // true = guarda AbandonedCheckpoint; false = invasor/cla rival
  Vector3 position{};
  float hp = 85.0f;
  bool alive = true;
};

struct MacroOutcome {
  bool ok = false;
  std::string message;
  Color color{130, 235, 160, 255};
};

class DesertMacroSim {
public:
  static constexpr int kDistrictMajorityThreshold = 4; // >= 4 de 7 hexes
  static constexpr float kSettlementTaxRate = 0.05f;   // 5% imposto base
  static constexpr float kDistrictOwnerBonusRate = 0.02f;
  static constexpr float kShadowGovernorGlobalRate = 0.01f;

  void InitForSettlement(int hexId, const OverworldGrid &grid,
                         const SaveProfileV3 &profile);

  static AdjacencyModifiers ComputeAdjacencyModifiers(const OverworldGrid &grid,
                                                      int hexId);

  static bool IsDistrictOwner(const OverworldGrid &grid, int districtId,
                              const std::string &ownerId);
  static bool IsShadowGovernor(const OverworldGrid &grid,
                               const std::string &ownerId);

  // Compra de Settlement Title (max 5) e Aluguel de Plot
  static MacroOutcome PurchaseSettlementTitle(int hexId, OverworldGrid &grid,
                                              SaveProfileV3 &profile);
  static MacroOutcome RentPlot(int hexId, int plotIndex,
                               const OverworldGrid &grid,
                               SaveProfileV3 &profile);
  static MacroOutcome BuildBaseModule(int hexId, const std::string &moduleType,
                                      const OverworldGrid &grid,
                                      SaveProfileV3 &profile);

  // Lavagem na base (imposto de 5% vai para a Van de Cobranca do hex)
  MacroOutcome LaunderAtBase(int hexId, int64_t dirtyAmount,
                             const OverworldGrid &grid, SaveProfileV3 &profile);

  // Processamento de Cargo na bancada (aplica BlackMarketHub +12% e Reservoir +50%)
  static MacroOutcome ProcessCargoAtBench(PlayerInventoryState &inv,
                                          const GameDatabase &db,
                                          const OverworldGrid &grid, int hexId,
                                          int64_t &dirtyCash,
                                          bool forceExtraYieldForTest = false);

  // Van de Cobranca fisica (alerta global + 30s de coleta + ondas de invasores)
  void AccrueSimulatedResidentTaxes(int hexId, int64_t taxAmount);
  int64_t GetTaxVanBalance(int hexId) const;
  MacroOutcome StartTaxVanCollection(int hexId, const OverworldGrid &grid,
                                     const SaveProfileV3 &profile);
  MacroOutcome StepTaxVanCollection(float dt, const OverworldGrid &grid,
                                    SaveProfileV3 &profile);

  // Raids de base rival com Breach Decoders (Breaching = 5, 10s, 180s aberto)
  static int ComputeBaseDefense(int baseLevel, const OverworldGrid &grid,
                                int hexId);
  MacroOutcome ChannelBreachDecoder(float dt, PlayerInventoryState &inv);
  MacroOutcome LootBreachedBase(SaveProfileV3 &profile,
                                PlayerInventoryState &inv,
                                const GameDatabase &db);

  // Morte no Deserto (zona sem lei: perda total da mochila e dinheiro sujo)
  static void OnDeathInDesert(PlayerInventoryState &inv, int64_t &dirtyCash);

  void Step(float dt, Vector3 playerPos, const OverworldGrid &grid,
            SaveProfileV3 &profile, std::vector<std::string> &outEvents);

  const TaxVanState &ActiveTaxVan() const { return activeVan_; }
  const RivalBaseState &ActiveRivalBase() const { return rivalBase_; }
  const std::vector<DesertBot> &Bots() const { return bots_; }
  Vector3 TaxVanPos() const { return {0.0f, 0.0f, -14.0f}; }

private:
  static bool DeductFunds(SaveProfileV3 &profile, int64_t cost);

  std::unordered_map<int, int64_t> taxLedger_;
  TaxVanState activeVan_{};
  RivalBaseState rivalBase_{};
  std::vector<DesertBot> bots_;
  int64_t simulatedGlobalDistrictRevenue_ = 500000;
};

} // namespace grimor
