#pragma once

#include "../data/game_database.h"
#include "../inventory/inventory_system.h"
#include "../progression/save_system.h"
#include "role_system.h"

#include "raylib.h"

#include <cstdint>
#include <string>
#include <vector>

namespace grimor {

enum class NeighborhoodId : uint8_t {
  LoraineHills = 0,
  RecantoDoSol = 1,
  Palmside = 2,
  Centro = 3
};

struct HeistTarget {
  std::string id;
  std::string name;
  NeighborhoodId neighborhood = NeighborhoodId::Centro;
  Vector3 position{};
  int64_t dirtyCashReward = 10000;
  std::string bonusItemId;
  int bonusItemCount = 1;
  bool grantsCargo = false;
  bool requiresJammer = false;
  bool triggersGlobalAlarm = false;
  bool silentAlarm = false;
  float durationSec = 4.0f;
  float progress = 0.0f;
  bool looted = false;
};

struct FenceStation {
  std::string name;
  Vector3 position{};
  int64_t counterCash = 0; // Dinheiro fisico no balcao (roubavel por bots!)
};

struct AtmTerminal {
  std::string name;
  Vector3 position{};
  bool hacked = false;
};

enum class BotKind : uint8_t {
  Civilian = 0,
  Police = 1,
  RivalCriminal = 2
};

struct UrbanBot {
  std::string name;
  BotKind kind = BotKind::Civilian;
  Vector3 position{};
  Vector3 patrolHome{};
  Vector3 roadblockPost{};
  bool assignedToRoadblock = false;
  float yawDeg = 0.0f;
  float hp = 100.0f;
  float maxHp = 100.0f;
  float fireCooldown = 0.0f;
  int64_t contrabandValue = 0;
  bool alive = true;
};

struct BridgeBlockade {
  std::string name;
  Vector3 position{};
  bool active = false;
};

struct BulletTracer {
  Vector3 start{};
  Vector3 end{};
  Color color{255, 225, 110, 255};
  float life = 0.14f;
};

struct SimActionOutcome {
  bool ok = false;
  std::string message;
  Color color{140, 225, 165, 255};
};

class LootyBaySim {
public:
  void Reset();

  void Step(float dt, Vector3 playerPos, const RoleSystem &roleSys,
            float &outPlayerDamage, std::vector<std::string> &outEvents);

  // Alvos de assalto (segurar [E] ou chamar com dt)
  SimActionOutcome ChannelHeistTarget(int targetIdx, float dt,
                                      const RoleSystem &roleSys,
                                      PlayerInventoryState &inv,
                                      const GameDatabase &db,
                                      int64_t &dirtyCash);

  // Fences (dinheiro surge fisicamente no balcao!)
  SimActionOutcome SellBagToFence(int fenceIdx, PlayerInventoryState &inv,
                                  const GameDatabase &db);
  SimActionOutcome CollectFenceCounterCash(int fenceIdx, int64_t &dirtyCash);

  // Looty Bay Bank presencial (conta so como Civil; deposito so de cleanCash)
  SimActionOutcome OpenBankAccount(const RoleSystem &roleSys,
                                   SaveProfileV3 &profile) const;
  SimActionOutcome DepositCleanCash(SaveProfileV3 &profile,
                                    int64_t amount) const;
  SimActionOutcome WithdrawBankCash(SaveProfileV3 &profile,
                                    int64_t amount) const;

  // ATMs (saque de bankBalance ou hack criminal)
  SimActionOutcome WithdrawAtm(SaveProfileV3 &profile, int64_t amount) const;
  SimActionOutcome HackAtm(int atmIdx, const RoleSystem &roleSys,
                           const PlayerInventoryState &inv,
                           int64_t &dirtyCash);

  // Smuggler (venda imediata de Cargo)
  SimActionOutcome SellCargoToSmuggler(PlayerInventoryState &inv,
                                       const GameDatabase &db,
                                       int64_t &dirtyCash) const;

  // Armas de fogo (hitscan + tracer)
  SimActionOutcome FirePlayerWeapon(Vector3 origin, Vector3 dir,
                                    RoleSystem &roleSys,
                                    SaveProfileV3 &profile);

  // Helpers de consulta
  static bool HasItemInBag(const PlayerInventoryState &inv,
                           const std::string &itemId);
  static bool IsSellableLoot(const std::string &itemId);

  bool IsGlobalAlarmActive() const { return globalAlarmActive_; }
  bool AreBridgeRoadblocksActive() const;
  void TriggerGlobalAlarm() { globalAlarmActive_ = true; }

  const std::vector<HeistTarget> &Targets() const { return targets_; }
  std::vector<HeistTarget> &Targets() { return targets_; }
  const std::vector<FenceStation> &Fences() const { return fences_; }
  std::vector<FenceStation> &Fences() { return fences_; }
  const std::vector<AtmTerminal> &Atms() const { return atms_; }
  const std::vector<UrbanBot> &Bots() const { return bots_; }
  std::vector<UrbanBot> &Bots() { return bots_; }
  const std::vector<BridgeBlockade> &Roadblocks() const { return roadblocks_; }
  const std::vector<BulletTracer> &Tracers() const { return tracers_; }

  Vector3 BankCounterPos() const { return bankCounterPos_; }
  Vector3 PoliceStationPos() const { return policeStationPos_; }
  Vector3 SmugglerPos() const { return smugglerPos_; }

private:
  bool globalAlarmActive_ = false;
  float simClock_ = 0.0f;

  Vector3 bankCounterPos_{54.0f, 0.0f, -10.0f};
  Vector3 policeStationPos_{-10.0f, 0.0f, -7.5f};
  Vector3 smugglerPos_{76.0f, 0.0f, 24.0f};

  std::vector<HeistTarget> targets_;
  std::vector<FenceStation> fences_;
  std::vector<AtmTerminal> atms_;
  std::vector<UrbanBot> bots_;
  std::vector<BridgeBlockade> roadblocks_;
  std::vector<BulletTracer> tracers_;
};

} // namespace grimor
