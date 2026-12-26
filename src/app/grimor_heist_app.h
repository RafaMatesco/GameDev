#pragma once

#include "../audio/game_audio.h"
#include "../data/game_database.h"
#include "../inventory/inventory_system.h"
#include "../magic/magic_system.h"
#include "../net/game_session_net.h"
#include "../progression/save_system.h"
#include "../ui/game_hud.h"
#include "../world/character_rig_manager.h"
#include "../world/vespera_world.h"
#include "../world/world_assets_manager.h"

#include "engine/core/game_app.h"
#include "engine/scene/components.h"

#include <filesystem>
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
  void UpdateCamera(float dt);
  void HandleInteractions(float dt);
  void EnterCloister(int sealGrade);
  void EnterGrimoireTower();
  void EnterHideout();
  void ReturnToVespera();
  void SaveProfile();
  void AddChat(const std::string &tag, const std::string &msg, Color col);
  void AddPopup(const std::string &msg, Color col);
  bool IsAnyMenuOpen() const {
    return inventoryOpen_ || grimoireScreenOpen_ || runographerOpen_ ||
           bankOpen_ || netMenuOpen_ || helpOpen_;
  }

  std::filesystem::path gameRoot_;
  engine::EngineContext *ctx_ = nullptr;
  engine::Scene scene_;
  engine::Entity playerEnt_{};
  engine::Entity vehicleEnt_{};

  GameDatabase db_;
  GameAudioBank sfx_;
  MagicSystem magic_;
  PlayerMagicState magicState_{};
  PlayerInventoryState inv_{};
  PersistentProfile profile_{};
  GameSessionNet net_;
  VesperaWorld world_;
  CharacterRigManager rigs_;
  WorldAssetsManager worldAssets_;
  GameHud hud_;

  // Estado do jogador & câmera (1P + 3P com troca de ombro Esq/Dir!)
  float playerHp_ = 100.0f;
  float playerMaxHp_ = 100.0f;
  float playerYawDeg_ = 180.0f;
  float castAnimTimer_ = 0.0f;
  bool lastCastWasSword_ = false;
  float moveSpeedSq_ = 0.0f;
  bool sprinting_ = false;
  bool playerGrounded_ = true;
  bool inVehicle_ = false;
  bool firstPerson_ = false;
  bool rightShoulder_ = true;
  float shoulderBlend_ = 1.0f; // +1 = ombro direito, -1 = ombro esquerdo
  bool aiming_ = false;
  float camYawDeg_ = 180.0f;
  float camPitchDeg_ = -12.0f;
  Camera3D camera_{};

  // Gameplay (Papel, Saturação, Bounty, Rendição)
  PlayerRole role_ = PlayerRole::Citizen;
  bool surrendered_ = false;
  int saturationLevel_ = 0;
  int bountyCount_ = 0;
  int activeHotbarSlot_ = 0;

  // Menus
  bool inventoryOpen_ = false;
  bool grimoireScreenOpen_ = false;
  bool runographerOpen_ = false;
  bool bankOpen_ = false;
  bool netMenuOpen_ = false;
  bool helpOpen_ = false;
  bool vehicleTabCargo_ = false;
  bool cursorLocked_ = false;

  // Contexto de interação e feedback
  std::string contextTitle_;
  std::string contextAction_;
  std::vector<FloatingRewardPopup> popups_;
  std::vector<ChatMessage> chat_;
  std::vector<Vector3> inqPosBuf_;
  std::vector<float> inqHpBuf_;
  float elapsedSec_ = 0.0f;
  float eclipseCountdownSec_ = 10800.0f; // 3h sazonais (F9 dispara teste)
};

} // namespace grimor
