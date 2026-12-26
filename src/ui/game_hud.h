#pragma once

#include "../data/game_database.h"
#include "../inventory/inventory_system.h"
#include "../magic/magic_system.h"
#include "../net/game_session_net.h"
#include "../world/vespera_world.h"

#include "engine/ui/hud_renderer.h"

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
  float cameraYawDeg = 0.0f;
  float playerHp = 100.0f;
  float playerMaxHp = 100.0f;
  bool inVehicle = false;
  float vehicleSpeedKmh = 0.0f;
  bool firstPerson = false;
  bool rightShoulder = true;
  PlayerRole role = PlayerRole::Citizen;
  bool surrendered = false;
  int saturationLevel = 0;
  int bountyCount = 0;
  int activeHotbarSlot = 0;
  bool inventoryOpen = false;
  bool grimoireScreenOpen = false;
  bool runographerOpen = false;
  bool bankOpen = false;
  bool netMenuOpen = false;
  bool helpOpen = false;
  bool vehicleTabCargo = false;
  bool netConnected = false;
  bool netIsHost = false;
  uint16_t netPort = 7777;
  std::string inquisitorRankName;
  std::vector<SquadMemberInfo> squad;
  int bankEther = 0;
  int essenceXp = 0;
  int nextStageEssence = 350;
  int cloakStyleIdx = 0;
  std::string contextTitle;
  std::string contextAction;
  bool showSurrenderPrompt = false;
  float timeSec = 0.0f;
};

struct HudActions {
  bool closeInventory = false;
  bool takeAllFromVehicle = false;
  int selectGrimoireIdx = -1;
  int assignRuneSlot = -1;
  std::string assignRuneId;
  bool payCloisterBail = false;
  int setCloakStyleIdx = -1;
  int bankDelta = 0; // >0 = depositar, <0 = sacar
  bool startHost = false;
  bool joinLocalhost = false;
  bool disconnectNet = false;
};

class GameHud {
public:
  void Init(const std::filesystem::path &assetsRoot);
  void Shutdown();

  HudActions Render(const HudContext &hctx, const GameDatabase &db,
                    const PlayerMagicState &magic,
                    PlayerInventoryState &inv, const VesperaWorld &world,
                    const std::vector<FloatingRewardPopup> &popups,
                    const std::vector<ChatMessage> &chat,
                    Vector3 vehiclePos) const;

private:
  struct IconBank {
    Texture2D gem{};
    Texture2D gold{};
    Texture2D grimoire{};
    Texture2D potion{};
    Texture2D relic{};
    Texture2D rune{};
    Texture2D canister{};
    Texture2D antimagic{};
    Texture2D fire{};
    Texture2D gravity{};
  };

  const Texture2D *ResolveItemIcon(const std::string &itemId) const;
  const Texture2D *ResolveAttributeIcon(MagicAttribute attr) const;

  void DrawMinimap(const HudContext &hctx, const VesperaWorld &world,
                   Vector3 vehiclePos) const;
  void DrawCompass(const HudContext &hctx, Vector3 objectivePos) const;
  void DrawBottomLeftStatus(const HudContext &hctx,
                            const PlayerMagicState &magic,
                            const std::vector<ChatMessage> &chat) const;
  void DrawBottomRightHotbar(const HudContext &hctx, const GameDatabase &db,
                             const PlayerMagicState &magic,
                             const std::vector<FloatingRewardPopup> &popups) const;
  void DrawWorldMarkers(const HudContext &hctx, const VesperaWorld &world) const;
  void DrawInventory3Col(const HudContext &hctx, const GameDatabase &db,
                         PlayerInventoryState &inv, HudActions &out) const;
  void DrawGrimoireOverlay(const HudContext &hctx, const GameDatabase &db,
                           const PlayerMagicState &magic,
                           HudActions &out) const;
  void DrawRunographerOverlay(const HudContext &hctx, const GameDatabase &db,
                              const PlayerMagicState &magic,
                              const VesperaWorld &world,
                              HudActions &out) const;
  void DrawBankOverlay(const HudContext &hctx, const PlayerInventoryState &inv,
                       HudActions &out) const;

  IconBank icons_{};
};

} // namespace grimor
