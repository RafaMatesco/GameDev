#pragma once

#include "../audio/audio_manager.h"
#include "../data/game_database.h"
#include "../gameplay/desert_macro_sim.h"
#include "../gameplay/looty_bay_sim.h"
#include "../gameplay/role_system.h"
#include "../gameplay/support_nodes_sim.h"
#include "../inventory/inventory_system.h"
#include "../progression/save_system.h"
#include "../ui/game_hud.h"
#include "../ui/overworld_ui.h"
#include "../ui/product_menus_ui.h"
#include "../ui/tactical_map_ui.h"
#include "../ui/ui_font.h"
#include "../world/overworld_grid.h"
#include "../world/rob_run_assets.h"
#include "../world/zone_manager.h"

#include "engine/core/game_app.h"
#include "engine/scene/components.h"

#include <filesystem>
#include <string>
#include <vector>

namespace grimor {

class GrimorHeistApp final : public engine::IGameApp {
public:
  explicit GrimorHeistApp(std::filesystem::path gameRoot);

  bool OnInit(engine::EngineContext &ctx) override;
  void ProcessInput(engine::EngineContext &ctx, float dt) override;
  void FixedUpdate(engine::EngineContext &ctx, float fixedDt) override;
  void Update(engine::EngineContext &ctx, float dt) override;
  void LateUpdate(engine::EngineContext &ctx, float dt, float alpha) override;
  void Render(engine::EngineContext &ctx, float alpha) override;
  void RenderOverlay(engine::EngineContext &ctx) override;
  void OnShutdown(engine::EngineContext &ctx) override;

private:
  bool IsAnyMenuOpen() const {
    return menuScreen_ != MenuScreen::None || inventoryOpen_ || bankOpen_ ||
           tacticalMapOpen_;
  }
  void ApplyZoneAtmosphere();
  bool TransitionToZone(ZoneId target, int hexId = -1);
  void UpdateCamera(float dt);
  void HandleInteractions(float dt);
  void SaveProfile();
  void AddChat(const std::string &tag, const std::string &msg, Color col);
  void AddPopup(const std::string &msg, Color col);

  std::filesystem::path gameRoot_;

  engine::EngineContext *ctx_ = nullptr;
  engine::Scene scene_;
  engine::Entity playerEnt_{};
  engine::Entity vehicleEnt_{};

  GameDatabase db_;
  AudioManager audioMgr_;
  PlayerInventoryState inv_{};
  SaveProfileV3 profile_{};
  OverworldGrid overworldGrid_;
  RobRunAssets robAssets_;
  ZoneManager zoneManager_;
  RoleSystem roleSys_;
  LootyBaySim lootySim_;
  DesertMacroSim desertSim_;
  UiFont uiFont_;
  OverworldUi overworldUi_;
  TacticalMapUi tacticalMapUi_;
  ProductMenusUi productMenus_;
  GameHud hud_;

  float playerHp_ = 100.0f;
  float playerMaxHp_ = 100.0f;
  float playerYawDeg_ = 180.0f;
  bool inVehicle_ = false;
  bool firstPerson_ = false;
  bool rightShoulder_ = true;
  float shoulderBlend_ = 1.0f;
  float camYawDeg_ = 180.0f;
  float camPitchDeg_ = -14.0f;
  Camera3D camera_{};

  int activeHotbarSlot_ = 0;
  float fireCooldown_ = 0.0f;
  float channelProgress_ = 0.0f;

  MenuScreen menuScreen_ = MenuScreen::Title;
  MenuScreen settingsReturnScreen_ = MenuScreen::Title;
  float mouseSensitivity_ = 0.16f;
  bool inventoryOpen_ = false;
  bool bankOpen_ = false;
  bool tacticalMapOpen_ = false;
  bool atmOnlyMode_ = false;
  bool vehicleTabCargo_ = false;
  bool cursorLocked_ = false;
  float borderGraceTimer_ = 0.0f;

  std::string contextTitle_;
  std::string contextAction_;
  std::vector<FloatingRewardPopup> popups_;
  std::vector<ChatMessage> chat_;
};

} // namespace grimor
