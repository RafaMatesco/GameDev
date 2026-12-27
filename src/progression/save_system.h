#pragma once

#include "../inventory/inventory_system.h"
#include "../world/rob_run_world_types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace grimor {

struct RentedPlotRef {
  int hexId = -1;     // -1 = Hobo (sem lote alugado)
  int plotIndex = -1; // 0..3

  bool IsValid() const { return hexId >= 0 && plotIndex >= 0 && plotIndex < 4; }
};

struct BaseModuleRecord {
  int hexId = -1;
  std::string moduleType; // ex: "house", "garage", "cargo_bench", "laundering_desk", "turret"
  int level = 1;
  float posX = 0.0f;
  float posZ = 0.0f;
};

struct SaveProfileV3 {
  static constexpr int kSchemaVersion = 3;
  static constexpr int kMaxOwnedSettlements = 5;
  static constexpr int64_t kDefaultWipeDurationSec = 7 * 24 * 3600; // 7 dias

  int64_t dirtyCash = 0;
  int64_t cleanCash = 15000;
  int64_t bankBalance = 0;
  int64_t hubCashSafe = 0; // Cofre do HUB (exclusivamente dinheiro vivo)
  bool hasBankAccount = false;
  int jailYears = 0;
  std::vector<std::string> unlockedTattoos; // Preservado no Federal Raid!

  std::vector<int> ownedSettlements; // max 5 hexIds (0..69)
  RentedPlotRef rentedPlot{};
  std::vector<BaseModuleRecord> baseModules;

  int64_t wipeDeadline = 0; // Unix timestamp (segundos) do proximo Federal Raid
  ZoneId activeZone = ZoneId::Overworld;
  int activeHexId = -1;
  bool tutorialCompleted = false;

  bool IsHobo() const { return !rentedPlot.IsValid(); }

  bool Save(const std::filesystem::path &path,
            const PlayerInventoryState &inv) const;
  bool Load(const std::filesystem::path &path, PlayerInventoryState &inv,
            const GameDatabase &db);
};

} // namespace grimor
