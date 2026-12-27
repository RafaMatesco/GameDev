#pragma once

#include "../data/game_database.h"
#include "../gameplay/looty_bay_sim.h"
#include "../inventory/inventory_system.h"
#include "../progression/save_system.h"
#include "../world/zone_manager.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace grimor {

struct HudContext {
  int screenW = 1280;
  int screenH = 720;
  int fps = 60;
  Camera3D camera{};
  Vector3 playerPos{};
  float playerHp = 100.0f;
  float playerMaxHp = 100.0f;
  bool inVehicle = false;
  float vehicleSpeedKmh = 0.0f;
  bool firstPerson = false;
  bool rightShoulder = true;
  PlayerRole role = PlayerRole::Civilian;
  bool maskVisible = false;
  int64_t bounty = 0;
  bool revealedOnMap = false;
  bool globalAlarmActive = false;
  int activeHotbarSlot = 0;
  float channelProgress = 0.0f;
  bool inventoryOpen = false;
  bool bankOpen = false;
  bool atmOnlyMode = false;
  bool vehicleTabCargo = false;
  std::string contextTitle;
  std::string contextAction;
};

struct HudActions {
  bool closeInventory = false;
  bool closeBank = false;
  bool takeAllFromVehicle = false;
  bool openOverworld = false;
  bool openBankAccount = false;
  int64_t bankDepositAmount = 0;
  int64_t bankWithdrawAmount = 0;
};

class GameHud {
public:
  void Init(const std::filesystem::path &assetsRoot);
  void Shutdown();

  HudActions Render(const HudContext &hctx, const GameDatabase &db,
                    const SaveProfileV3 &profile, PlayerInventoryState &inv,
                    const ZoneManager &zones, const LootyBaySim *lootySim,
                    const std::vector<FloatingRewardPopup> &popups,
                    const std::vector<ChatMessage> &chat) const;

private:
  void DrawTopBars(const HudContext &hctx, const SaveProfileV3 &profile,
                   const ZoneManager &zones) const;
  void DrawLootyBayMinimap(const HudContext &hctx,
                           const LootyBaySim &sim) const;
  void DrawBottomStatus(const HudContext &hctx,
                        const std::vector<ChatMessage> &chat,
                        const std::vector<FloatingRewardPopup> &popups) const;
  void DrawHotbar(const HudContext &hctx, const PlayerInventoryState &inv) const;
  void DrawLandmarkLabels(const HudContext &hctx,
                          const ZoneManager &zones) const;
  void DrawInventory3Col(const HudContext &hctx, const GameDatabase &db,
                         PlayerInventoryState &inv, HudActions &out) const;
  void DrawBankOverlay(const HudContext &hctx, const SaveProfileV3 &profile,
                       HudActions &out) const;

  Texture2D icoRoleCiv_{};
  Texture2D icoRoleCrim_{};
  Texture2D icoRoleCop_{};
  Texture2D icoPistol_{};
  Texture2D icoLockpick_{};
  Texture2D icoJammer_{};
  Texture2D icoMedkit_{};
  Texture2D texLootyMap_{};
};

} // namespace grimor
