#pragma once

#include "../inventory/inventory_system.h"
#include "../world/rob_run_world_types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace grimor {

struct CopLockerBackup {
  bool active = false;
  GridInventory savedBag{6, 8};
  EquipmentSlots savedEquipment{};
};

struct RoleActionResult {
  bool ok = false;
  std::string message;
};

class RoleSystem {
public:
  static constexpr int kMaxSquadSize = 3;
  static constexpr int64_t kCivilianAttackBounty = 25000;

  PlayerRole Role() const { return role_; }
  bool IsMaskVisible() const { return maskVisible_; }
  int64_t Bounty() const { return bounty_; }
  bool IsRevealedOnMap() const { return revealedOnMap_; }
  bool HasCopLockerBackup() const { return copLocker_.active; }

  void EnterLootyBay();
  RoleActionResult ToggleMask();
  bool CrossLootyBayBorder();

  bool CanUseWeaponsOrHeistTools() const {
    return role_ == PlayerRole::Criminal || role_ == PlayerRole::Cop;
  }
  bool CanOpenBankAccount() const { return role_ == PlayerRole::Civilian; }
  bool CanCommitHeist() const { return role_ == PlayerRole::Criminal; }

  RoleActionResult EnlistAsCop(PlayerInventoryState &inv,
                               const GameDatabase &db);
  RoleActionResult EndCopShift(PlayerInventoryState &inv);

  // Retorna false se a acao for proibida (ex: Policial tentando abater Civil)
  RoleActionResult OnAttackCivilian();

  // Retorna true se houve perda de loot/dinheiro sujo (morte como Criminal)
  bool OnDeathInLootyBay(PlayerInventoryState &inv, int64_t &dirtyCash);

  // Regra de grupo: esquadrao de ate 3 integrantes no mesmo papel
  static bool ValidateSquadRoleLock(const std::vector<PlayerRole> &roles);

private:
  PlayerRole role_ = PlayerRole::Civilian;
  bool maskVisible_ = false;
  int64_t bounty_ = 0;
  bool revealedOnMap_ = false;
  CopLockerBackup copLocker_{};
};

} // namespace grimor
