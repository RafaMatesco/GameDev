#include "role_system.h"

namespace grimor {

void RoleSystem::EnterLootyBay() {
  role_ = PlayerRole::Civilian;
  maskVisible_ = false;
  bounty_ = 0;
  revealedOnMap_ = false;
}

RoleActionResult RoleSystem::ToggleMask() {
  if (role_ == PlayerRole::Cop) {
    return {false, "Policiais em turno nao podem vestir mascara."};
  }
  if (role_ == PlayerRole::Civilian) {
    role_ = PlayerRole::Criminal;
    maskVisible_ = true;
    return {true, "Mascara vestida -> Status CRIMINOSO ativo!"};
  }
  // Regra inviolavel: remover a mascara visualmente NAO limpa o status Criminal!
  maskVisible_ = !maskVisible_;
  if (!maskVisible_) {
    return {true,
            "Mascara removida visualmente, mas status CRIMINOSO permanece! "
            "Cruze a borda da cidade para extrair."};
  }
  return {true, "Mascara recolocada (Status CRIMINOSO)."};
}

bool RoleSystem::CrossLootyBayBorder() {
  if (role_ == PlayerRole::Criminal) {
    role_ = PlayerRole::Civilian;
    maskVisible_ = false;
    bounty_ = 0;
    revealedOnMap_ = false;
    return true;
  }
  return false;
}

RoleActionResult RoleSystem::EnlistAsCop(PlayerInventoryState &inv,
                                         const GameDatabase &db) {
  if (role_ == PlayerRole::Cop) {
    return {false, "Voce ja esta em turno policial."};
  }
  if (role_ != PlayerRole::Civilian) {
    return {false,
            "Apenas Civis podem se alistar na Delegacia de Palmside."};
  }

  // Guarda itens pessoais no armario da Delegacia
  copLocker_.active = true;
  copLocker_.savedBag = inv.bag;
  copLocker_.savedEquipment = inv.equipment;

  inv.bag.Clear();
  inv.equipment.maskId = "Quepe Policial";
  inv.equipment.primaryWeapon = "pistol_9mm";
  inv.equipment.armorVest = "Colete Balistico Policial";
  inv.equipment.backpack = "Cinto Tatico Policial";

  if (const ItemDef *pistol = db.FindItem("pistol_9mm")) {
    inv.bag.TryAddItem(*pistol, 1);
  }
  if (const ItemDef *med = db.FindItem("medkit_tactical")) {
    inv.bag.TryAddItem(*med, 2);
  }

  role_ = PlayerRole::Cop;
  maskVisible_ = false;
  bounty_ = 0;
  revealedOnMap_ = false;
  return {true,
          "Alistado na Delegacia de Palmside! Itens pessoais guardados no "
          "armario. Police Interceptor liberado."};
}

RoleActionResult RoleSystem::EndCopShift(PlayerInventoryState &inv) {
  if (role_ != PlayerRole::Cop) {
    return {false, "Voce nao esta em turno policial."};
  }
  if (copLocker_.active) {
    inv.bag = copLocker_.savedBag;
    inv.equipment = copLocker_.savedEquipment;
    copLocker_.active = false;
  }
  role_ = PlayerRole::Civilian;
  maskVisible_ = false;
  return {true, "Turno policial encerrado. Itens pessoais devolvidos."};
}

RoleActionResult RoleSystem::OnAttackCivilian() {
  if (role_ == PlayerRole::Cop) {
    return {false, "Proibido abater Civis durante turno policial!"};
  }
  if (role_ == PlayerRole::Criminal) {
    bounty_ += kCivilianAttackBounty;
    revealedOnMap_ = true;
    return {true,
            "Civil atacado! Bounty +" + std::to_string(kCivilianAttackBounty) +
                " e posicao revelada no mapa tatico!"};
  }
  return {false, "Civis nao podem atacar."};
}

bool RoleSystem::OnDeathInLootyBay(PlayerInventoryState &inv,
                                   int64_t &dirtyCash) {
  if (role_ == PlayerRole::Civilian) {
    // Regra inviolavel: Civil NAO perde inventario ao morrer em Looty Bay
    return false;
  }
  if (role_ == PlayerRole::Cop) {
    EndCopShift(inv);
    return false;
  }
  // Morte como Criminal: perda total da mochila e dinheiro sujo carregado
  inv.OnDeathClearVulnerable();
  dirtyCash = 0;
  role_ = PlayerRole::Civilian;
  maskVisible_ = false;
  bounty_ = 0;
  revealedOnMap_ = false;
  return true;
}

bool RoleSystem::ValidateSquadRoleLock(const std::vector<PlayerRole> &roles) {
  if (roles.empty() || static_cast<int>(roles.size()) > kMaxSquadSize)
    return false;
  const PlayerRole first = roles[0];
  for (size_t i = 1; i < roles.size(); ++i) {
    if (roles[i] != first)
      return false;
  }
  return true;
}

} // namespace grimor
