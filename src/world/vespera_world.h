#pragma once

#include "../inventory/inventory_system.h"
#include "../magic/magic_system.h"

#include "engine/scene/components.h"
#include "engine/servers/physics_server.h"
#include "engine/servers/rendering_server.h"

#include <string>
#include <vector>

namespace grimor {

enum class PlayerRole : uint8_t { Citizen = 0, Outlaw = 1, Inquisitor = 2 };

enum class WorldZone : uint8_t {
  Vespera = 0,
  ContainmentCloister = 1,
  GrimoireTower = 2,
  Hideout = 3
};

struct HideoutState {
  Vector3 altarPos{0.0f, 0.0f, -8.0f};
  Vector3 exitPortalPos{0.0f, 0.0f, 9.5f};
  int queuedMarkedEther = 0;
  float purifyProgress = 0.0f; // [0..1]
  std::vector<Vector3> defensiveTraps;
};

struct ManaFragmentNode {
  Vector3 position{};
  bool collected = false;
};

struct CloisterState {
  int sealGrade = 1;       // Grau I (3 runas), Grau II (4), Grau III (5)
  int runesCollected = 0;
  int runesRequired = 3;
  int bailCostEther = 1200;
  Vector3 runographerPos{-9.0f, 0.0f, -4.0f};
  Vector3 pillarPos{0.0f, 0.0f, -10.0f};
  std::vector<ManaFragmentNode> fragments;
};

struct StreetBlockVisual {
  Vector3 center;
  Vector3 size;
  Color color;
  bool emissiveTrim = false;
  Color trimColor{80, 140, 255, 255};
};

struct StreetLamp {
  Vector3 pos;
  Color color;
};

struct AbyssalVaultState {
  Vector3 position{-18.0f, 0.0f, -26.0f};
  bool sealed = true;
  bool looted = false;
  float channelProgress = 0.0f;
};

struct VaultState {
  Vector3 position{0.0f, 0.0f, -24.0f};
  bool sealed = true;
  float sealHp = 100.0f;
  float maxSealHp = 100.0f;
  bool alarmActive = false;
  float timerSec = 166.0f; // 02:46 como na imagem de referência
  int remainingCanisters = 3;
  float channelProgress = 0.0f; // [0..1]
  bool channeling = false;
};

struct InquisitorUnit {
  Vector3 position{0.0f, 0.0f, 0.0f};
  Vector3 patrolHome{0.0f, 0.0f, 0.0f};
  float yawDeg = 0.0f;
  float hp = 85.0f;
  float maxHp = 85.0f;
  float castCooldown = 0.0f;
  bool alerted = false;
  std::string name;
};

struct FloatingRewardPopup {
  std::string text;
  Color color;
  float life = 2.5f;
};

struct ChatMessage {
  std::string timestamp;
  std::string text;
  Color color;
};

struct RainDrop {
  Vector3 pos;
  float speed;
};

class VesperaWorld {
public:
  void BuildDistrict(engine::Scene &scene, engine::Entity &outPlayer,
                     engine::Entity &outVehicle);
  void BuildContainmentCloister(engine::Scene &scene, engine::Entity &outPlayer,
                                int sealGrade);
  void BuildGrimoireTower(engine::Scene &scene, engine::Entity &outPlayer);
  void BuildHideout(engine::Scene &scene, engine::Entity &outPlayer,
                    int savedTraps);

  WorldZone ActiveZone() const { return zone_; }
  CloisterState &Cloister() { return cloister_; }
  const CloisterState &Cloister() const { return cloister_; }
  HideoutState &Hideout() { return hideout_; }
  const HideoutState &Hideout() const { return hideout_; }
  Vector3 TowerPortalPos() const { return towerPortalPos_; }
  Vector3 HideoutPortalPos() const { return hideoutPortalPos_; }
  Vector3 BastilleGatePos() const { return bastilleGatePos_; }
  Vector3 BankPos() const { return bankPos_; }
  Vector3 LecternPos() const { return lecternPos_; }
  const std::vector<Vector3> &FencePositions() const { return fencePositions_; }
  const std::vector<StreetLamp> &Lamps() const { return lamps_; }

  void StepWorld(float dt, Vector3 playerPos, bool playerInVehicle,
                 PlayerRole role, int &saturationLevel, int &bountyCount,
                 bool playerSurrendered, MagicSystem &magic,
                 std::vector<FloatingRewardPopup> &popups,
                 std::vector<ChatMessage> &chat);

  void SubmitSceneVisuals(engine::RenderingServer &renderer,
                          const engine::Scene &scene, engine::Entity playerEnt,
                          engine::Entity vehicleEnt, bool inVehicle,
                          bool firstPerson, PlayerRole role,
                          bool surrendered, int cloakStyleIdx = 0,
                          bool skipCharacterBlockouts = false,
                          bool skipWorldProps = false) const;

  VaultState &Vault() { return vault_; }
  const VaultState &Vault() const { return vault_; }
  AbyssalVaultState &AbyssalVault() { return abyssalVault_; }
  const AbyssalVaultState &AbyssalVault() const { return abyssalVault_; }
  Vector3 FencePosition() const { return fencePos_; }
  std::vector<InquisitorUnit> &Inquisitors() { return inquisitors_; }
  const std::vector<InquisitorUnit> &Inquisitors() const {
    return inquisitors_;
  }

  // Vetores paralelos para o MagicSystem (sem alocações no hot path)
  void SyncInquisitorBuffers(std::vector<Vector3> &positions,
                             std::vector<float> &hps) const;
  void ApplyInquisitorHps(const std::vector<float> &hps,
                          std::vector<FloatingRewardPopup> &popups);

  bool IsAnyInquisitorDemandingSurrender(Vector3 playerPos,
                                         PlayerRole role) const;

private:
  WorldZone zone_ = WorldZone::Vespera;
  CloisterState cloister_{};
  HideoutState hideout_{};
  std::vector<StreetBlockVisual> blocks_;
  std::vector<StreetLamp> lamps_;
  std::vector<InquisitorUnit> inquisitors_;
  std::vector<RainDrop> rain_;
  VaultState vault_{};
  AbyssalVaultState abyssalVault_{};
  Vector3 fencePos_{24.0f, 0.0f, 16.0f}; // Receptador Leste ($)
  std::vector<Vector3> fencePositions_{{24.0f, 0.0f, 16.0f}, {-22.0f, 0.0f, 12.0f}};
  Vector3 towerPortalPos_{0.0f, 0.0f, 22.0f};
  Vector3 hideoutPortalPos_{14.0f, 0.0f, 22.0f};
  Vector3 bastilleGatePos_{-16.0f, 0.0f, 22.0f};
  Vector3 bankPos_{-6.0f, 0.0f, -8.0f};
  Vector3 lecternPos_{0.0f, 0.0f, -10.0f};
  float animClock_ = 0.0f;
};

} // namespace grimor
