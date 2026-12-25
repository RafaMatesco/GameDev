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

  void StepWorld(float dt, Vector3 playerPos, bool playerInVehicle,
                 PlayerRole role, int &saturationLevel, int &bountyCount,
                 bool playerSurrendered, MagicSystem &magic,
                 std::vector<FloatingRewardPopup> &popups,
                 std::vector<ChatMessage> &chat);

  void SubmitSceneVisuals(engine::RenderingServer &renderer,
                          const engine::Scene &scene, engine::Entity playerEnt,
                          engine::Entity vehicleEnt, bool inVehicle,
                          bool firstPerson, PlayerRole role,
                          bool surrendered) const;

  VaultState &Vault() { return vault_; }
  const VaultState &Vault() const { return vault_; }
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
  std::vector<StreetBlockVisual> blocks_;
  std::vector<StreetLamp> lamps_;
  std::vector<InquisitorUnit> inquisitors_;
  std::vector<RainDrop> rain_;
  VaultState vault_{};
  Vector3 fencePos_{24.0f, 0.0f, 16.0f}; // Receptador ($)
  float animClock_ = 0.0f;
};

} // namespace grimor
