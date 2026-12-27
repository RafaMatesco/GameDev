#include "looty_bay_sim.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>

namespace grimor {

bool LootyBaySim::HasItemInBag(const PlayerInventoryState &inv,
                               const std::string &itemId) {
  for (const auto &it : inv.bag.Items()) {
    if (it.itemId == itemId && it.count > 0)
      return true;
  }
  return false;
}

bool LootyBaySim::IsSellableLoot(const std::string &itemId) {
  return itemId == "gold_bar" || itemId == "stolen_watch" ||
         itemId == "cargo_crate";
}

void LootyBaySim::Reset() {
  globalAlarmActive_ = false;
  simClock_ = 0.0f;
  tracers_.clear();

  targets_ = {
      {"loraine_mansion", "Mansao Loraine Hills", NeighborhoodId::LoraineHills,
       {-64.0f, 0.0f, -12.0f}, 8000, "stolen_watch", 1, true, false, false,
       false, 2.5f, 0.0f, false},
      {"recanto_jewelry", "Joalheria Recanto", NeighborhoodId::RecantoDoSol,
       {-68.0f, 0.0f, 6.0f}, 15000, "gold_bar", 1, false, false, false, false,
       3.0f, 0.0f, false},
      {"grand_hotel", "Grand Hotel (Carro de Exposicao)",
       NeighborhoodId::RecantoDoSol, {-60.0f, 0.0f, 10.0f}, 45000, "gold_bar",
       1, true, true, true, false, 4.0f, 0.0f, false},
      {"art_gallery", "Art Gallery (Palmside)", NeighborhoodId::Palmside,
       {0.0f, 0.0f, 9.5f}, 24000, "stolen_watch", 2, false, false, false, true,
       3.5f, 0.0f, false},
      {"looty_bank_vault", "Cofre do Looty Bay Bank", NeighborhoodId::Centro,
       {62.0f, 0.0f, -8.0f}, 80000, "gold_bar", 2, false, true, true, false,
       5.0f, 0.0f, false},
      {"centro_eemporium", "eEmporium (Centro)", NeighborhoodId::Centro,
       {62.0f, 0.0f, 9.0f}, 12000, "stolen_watch", 1, true, false, false, false,
       2.8f, 0.0f, false},
  };

  fences_ = {
      {"Van Fence - Recanto", {-46.0f, 0.0f, 20.0f}, 0},
      {"Van Fence - Centro", {48.0f, 0.0f, 20.0f}, 0},
  };

  atms_ = {
      {"ATM Loraine", {-45.0f, 0.0f, -10.0f}, false},
      {"ATM Palmside", {12.0f, 0.0f, -7.5f}, false},
      {"ATM Centro", {46.0f, 0.0f, -10.0f}, false},
  };

  roadblocks_ = {
      {"Bloqueio Ponte Oeste-Centro", {-30.0f, 0.0f, 0.0f}, false},
      {"Bloqueio Ponte Centro-Leste", {30.0f, 0.0f, 0.0f}, false},
  };

  bots_.clear();
  // 6 Policiais (4 destacados para bloqueios de pontes-gargalo quando alerta ativo)
  bots_.push_back({"Oficial Vance", BotKind::Police, {-14.0f, 0.0f, -4.0f},
                   {-14.0f, 0.0f, -4.0f}, {-28.0f, 0.0f, -2.5f}, true, 90.0f,
                   100.0f, 100.0f, 0.8f, 0, true});
  bots_.push_back({"Oficial Cruz", BotKind::Police, {-16.0f, 0.0f, 5.0f},
                   {-16.0f, 0.0f, 5.0f}, {-28.0f, 0.0f, 2.5f}, true, 90.0f,
                   100.0f, 100.0f, 1.0f, 0, true});
  bots_.push_back({"Sgt. Holloway", BotKind::Police, {16.0f, 0.0f, -4.0f},
                   {16.0f, 0.0f, -4.0f}, {28.0f, 0.0f, -2.5f}, true, 270.0f,
                   100.0f, 100.0f, 0.9f, 0, true});
  bots_.push_back({"Oficial Park", BotKind::Police, {18.0f, 0.0f, 5.0f},
                   {18.0f, 0.0f, 5.0f}, {28.0f, 0.0f, 2.5f}, true, 270.0f,
                   100.0f, 100.0f, 1.1f, 0, true});
  bots_.push_back({"Patrulha Centro", BotKind::Police, {56.0f, 0.0f, 2.0f},
                   {56.0f, 0.0f, 2.0f}, {56.0f, 0.0f, 2.0f}, false, 180.0f,
                   100.0f, 100.0f, 1.0f, 0, true});
  bots_.push_back({"Patrulha Recanto", BotKind::Police, {-54.0f, 0.0f, 3.0f},
                   {-54.0f, 0.0f, 3.0f}, {-54.0f, 0.0f, 3.0f}, false, 0.0f,
                   100.0f, 100.0f, 1.0f, 0, true});

  // 6 Civis
  bots_.push_back({"Civil Ana", BotKind::Civilian, {-56.0f, 0.0f, -16.0f},
                   {-56.0f, 0.0f, -16.0f}, {}, false, 0.0f, 60.0f, 60.0f, 0.0f,
                   0, true});
  bots_.push_back({"Civil Bruno", BotKind::Civilian, {-4.0f, 0.0f, 5.0f},
                   {-4.0f, 0.0f, 5.0f}, {}, false, 90.0f, 60.0f, 60.0f, 0.0f, 0,
                   true});
  bots_.push_back({"Civil Carla", BotKind::Civilian, {8.0f, 0.0f, 6.0f},
                   {8.0f, 0.0f, 6.0f}, {}, false, 180.0f, 60.0f, 60.0f, 0.0f, 0,
                   true});
  bots_.push_back({"Civil Diego", BotKind::Civilian, {50.0f, 0.0f, -4.0f},
                   {50.0f, 0.0f, -4.0f}, {}, false, 270.0f, 60.0f, 60.0f, 0.0f,
                   0, true});
  bots_.push_back({"Civil Elena", BotKind::Civilian, {68.0f, 0.0f, 4.0f},
                   {68.0f, 0.0f, 4.0f}, {}, false, 45.0f, 60.0f, 60.0f, 0.0f, 0,
                   true});
  bots_.push_back({"Civil Marcos", BotKind::Civilian, {-52.0f, 0.0f, 12.0f},
                   {-52.0f, 0.0f, 12.0f}, {}, false, 135.0f, 60.0f, 60.0f, 0.0f,
                   0, true});

  // 4 Criminosos Rivais (podem roubar dinheiro deixado no balcao do Fence e
  // carregam contrabando confiscavel por Policiais!)
  bots_.push_back({"Rival Rico", BotKind::RivalCriminal, {-41.0f, 0.0f, 24.0f},
                   {-41.0f, 0.0f, 24.0f}, {}, false, 210.0f, 80.0f, 80.0f, 1.2f,
                   12000, true});
  bots_.push_back({"Rival Sombra", BotKind::RivalCriminal, {43.0f, 0.0f, 24.0f},
                   {43.0f, 0.0f, 24.0f}, {}, false, 140.0f, 80.0f, 80.0f, 1.2f,
                   16000, true});
  bots_.push_back({"Rival Knox", BotKind::RivalCriminal, {-66.0f, 0.0f, -6.0f},
                   {-66.0f, 0.0f, -6.0f}, {}, false, 40.0f, 80.0f, 80.0f, 1.2f,
                   14000, true});
  bots_.push_back({"Rival Vex", BotKind::RivalCriminal, {68.0f, 0.0f, 18.0f},
                   {68.0f, 0.0f, 18.0f}, {}, false, 300.0f, 80.0f, 80.0f, 1.2f,
                   18000, true});
}

bool LootyBaySim::AreBridgeRoadblocksActive() const {
  for (const auto &rb : roadblocks_) {
    if (rb.active)
      return true;
  }
  return false;
}

void LootyBaySim::Step(float dt, Vector3 playerPos, const RoleSystem &roleSys,
                       float &outPlayerDamage,
                       std::vector<std::string> &outEvents) {
  simClock_ += dt;
  outPlayerDamage = 0.0f;

  // Atualiza tracers
  for (size_t i = tracers_.size(); i > 0; --i) {
    tracers_[i - 1].life -= dt;
    if (tracers_[i - 1].life <= 0.0f) {
      tracers_.erase(tracers_.begin() + static_cast<ptrdiff_t>(i - 1));
    }
  }

  // Bloqueio policial nas 2 pontes centrais quando ha alerta global ou bounty
  const bool wantBlockade = globalAlarmActive_ || roleSys.Bounty() > 0;
  for (auto &rb : roadblocks_) {
    if (wantBlockade && !rb.active) {
      outEvents.push_back("Policia fechou " + rb.name +
                          "! Use a Ponte Norte ou rompa o bloqueio.");
    }
    rb.active = wantBlockade;
  }

  for (size_t i = 0; i < bots_.size(); ++i) {
    auto &b = bots_[i];
    if (!b.alive)
      continue;
    b.fireCooldown = std::max(0.0f, b.fireCooldown - dt);

    if (b.kind == BotKind::Police) {
      Vector3 goal = b.patrolHome;
      if (wantBlockade && b.assignedToRoadblock) {
        goal = b.roadblockPost;
      } else {
        const float phase = simClock_ * 0.7f + static_cast<float>(i);
        goal.x += std::cos(phase) * 4.0f;
        goal.z += std::sin(phase) * 3.0f;
      }

      const Vector3 toGoal = Vector3Subtract(goal, b.position);
      const float distGoal = Vector3Length(toGoal);
      if (distGoal > 0.35f) {
        const Vector3 step = Vector3Scale(Vector3Normalize(toGoal),
                                          (wantBlockade ? 7.5f : 3.2f) * dt);
        b.position = Vector3Add(b.position, step);
        b.yawDeg = std::atan2(toGoal.x, toGoal.z) * RAD2DEG;
      }

      // Engajamento contra jogador Criminal (ou revelado no mapa)
      if (roleSys.Role() == PlayerRole::Criminal) {
        const float distPlayer = Vector3Distance(b.position, playerPos);
        const float engageRange =
            (globalAlarmActive_ || roleSys.IsRevealedOnMap()) ? 24.0f : 14.0f;
        if (distPlayer < engageRange && b.fireCooldown <= 0.0f) {
          b.fireCooldown = 1.15f;
          const Vector3 from{b.position.x, b.position.y + 1.4f, b.position.z};
          const Vector3 to{playerPos.x, playerPos.y + 1.2f, playerPos.z};
          tracers_.push_back({from, to, {95, 185, 255, 255}, 0.14f});
          outPlayerDamage += 8.0f;
        }
      }
    } else if (b.kind == BotKind::Civilian) {
      const float phase = simClock_ * 0.45f + static_cast<float>(i) * 1.7f;
      Vector3 goal = b.patrolHome;
      goal.x += std::cos(phase) * 5.0f;
      goal.z += std::sin(phase) * 4.0f;
      const Vector3 toGoal = Vector3Subtract(goal, b.position);
      if (Vector3Length(toGoal) > 0.3f) {
        b.position =
            Vector3Add(b.position, Vector3Scale(Vector3Normalize(toGoal), 2.0f * dt));
        b.yawDeg = std::atan2(toGoal.x, toGoal.z) * RAD2DEG;
      }
    } else if (b.kind == BotKind::RivalCriminal) {
      // Se houver dinheiro fisico deixado no balcao de um Fence proximo, tenta roubar!
      int targetFence = -1;
      float bestDist = 18.0f;
      for (size_t fi = 0; fi < fences_.size(); ++fi) {
        if (fences_[fi].counterCash <= 0)
          continue;
        const float d = Vector3Distance(b.position, fences_[fi].position);
        if (d < bestDist) {
          bestDist = d;
          targetFence = static_cast<int>(fi);
        }
      }

      if (targetFence >= 0) {
        auto &f = fences_[static_cast<size_t>(targetFence)];
        const Vector3 toFence = Vector3Subtract(f.position, b.position);
        const float d = Vector3Length(toFence);
        if (d > 1.3f) {
          b.position = Vector3Add(
              b.position, Vector3Scale(Vector3Normalize(toFence), 4.2f * dt));
          b.yawDeg = std::atan2(toFence.x, toFence.z) * RAD2DEG;
        } else if (f.counterCash > 0) {
          const int64_t stolen = f.counterCash;
          f.counterCash = 0;
          b.contrabandValue += stolen;
          outEvents.push_back(b.name + " roubou $" + std::to_string(stolen) +
                              " deixados no balcao da " + f.name + "!");
        }
      } else {
        const float phase = simClock_ * 0.6f + static_cast<float>(i) * 2.1f;
        Vector3 goal = b.patrolHome;
        goal.x += std::cos(phase) * 4.5f;
        goal.z += std::sin(phase) * 3.5f;
        const Vector3 toGoal = Vector3Subtract(goal, b.position);
        if (Vector3Length(toGoal) > 0.3f) {
          b.position = Vector3Add(
              b.position, Vector3Scale(Vector3Normalize(toGoal), 2.8f * dt));
          b.yawDeg = std::atan2(toGoal.x, toGoal.z) * RAD2DEG;
        }
      }
    }
  }
}

SimActionOutcome LootyBaySim::ChannelHeistTarget(int targetIdx, float dt,
                                                 const RoleSystem &roleSys,
                                                 PlayerInventoryState &inv,
                                                 const GameDatabase &db,
                                                 int64_t &dirtyCash) {
  if (targetIdx < 0 || targetIdx >= static_cast<int>(targets_.size()))
    return {false, "Alvo invalido.", RED};

  auto &t = targets_[static_cast<size_t>(targetIdx)];
  if (t.looted)
    return {false, t.name + " ja foi assaltado.", GRAY};
  if (!roleSys.CanCommitHeist()) {
    return {false, "Vista a mascara ([J]) para assaltar " + t.name + "!",
            Color{250, 195, 80, 255}};
  }
  if (t.requiresJammer && !HasItemInBag(inv, "signal_jammer")) {
    return {false, t.name + " exige Signal Jammer na mochila!",
            Color{245, 95, 110, 255}};
  }

  const float speedMult = HasItemInBag(inv, "lockpick_set") ? 1.25f : 1.0f;
  t.progress = std::min(1.0f, t.progress + (dt * speedMult) / t.durationSec);
  if (t.progress < 1.0f) {
    return {false, "", WHITE};
  }

  // Assalto concluido!
  t.looted = true;
  dirtyCash += t.dirtyCashReward;
  if (t.triggersGlobalAlarm || t.silentAlarm) {
    globalAlarmActive_ = true;
  }

  if (!t.bonusItemId.empty()) {
    if (const ItemDef *def = db.FindItem(t.bonusItemId)) {
      inv.bag.TryAddItem(*def, t.bonusItemCount);
    }
  }
  if (t.grantsCargo) {
    if (const ItemDef *cargoDef = db.FindItem("cargo_crate")) {
      if (!inv.vehicleCargo.TryAddItem(*cargoDef, 1)) {
        inv.bag.TryAddItem(*cargoDef, 1);
      }
    }
  }

  std::string msg = "ASSALTO CONCLUIDO: " + t.name + " (+$" +
                    std::to_string(t.dirtyCashReward) + " sujo)!";
  if (t.triggersGlobalAlarm) {
    msg += " ALERTA GLOBAL ATIVO!";
  }
  return {true, msg, Color{250, 215, 80, 255}};
}

SimActionOutcome LootyBaySim::SellBagToFence(int fenceIdx,
                                             PlayerInventoryState &inv,
                                             const GameDatabase &db) {
  if (fenceIdx < 0 || fenceIdx >= static_cast<int>(fences_.size()))
    return {false, "Fence invalido.", RED};

  int64_t totalPayout = 0;
  int itemsSold = 0;
  for (size_t i = inv.bag.Items().size(); i > 0; --i) {
    const auto &inst = inv.bag.Items()[i - 1];
    if (!IsSellableLoot(inst.itemId))
      continue;
    if (const ItemDef *def = db.FindItem(inst.itemId)) {
      totalPayout += static_cast<int64_t>(def->valueEther) * inst.count;
      inv.bag.RemoveIndex(i - 1);
      ++itemsSold;
    }
  }

  if (itemsSold == 0 || totalPayout <= 0) {
    return {false, "Nenhum item roubado na mochila para vender no Fence.",
            Color{235, 185, 95, 255}};
  }

  // Regra inviolavel: dinheiro vivo sujo surge fisicamente no balcao!
  auto &f = fences_[static_cast<size_t>(fenceIdx)];
  f.counterCash += totalPayout;
  return {true,
          "Vendido no Fence! $" + std::to_string(f.counterCash) +
              " colocados no BALCAO - colete antes que rivais roubem!",
          Color{120, 240, 150, 255}};
}

SimActionOutcome LootyBaySim::CollectFenceCounterCash(int fenceIdx,
                                                      int64_t &dirtyCash) {
  if (fenceIdx < 0 || fenceIdx >= static_cast<int>(fences_.size()))
    return {false, "Fence invalido.", RED};
  auto &f = fences_[static_cast<size_t>(fenceIdx)];
  if (f.counterCash <= 0)
    return {false, "Balcao vazio.", GRAY};
  const int64_t amt = f.counterCash;
  f.counterCash = 0;
  dirtyCash += amt;
  return {true, "Coletou $" + std::to_string(amt) + " sujos do balcao!",
          Color{95, 245, 145, 255}};
}

SimActionOutcome LootyBaySim::OpenBankAccount(const RoleSystem &roleSys,
                                              SaveProfileV3 &profile) const {
  if (profile.hasBankAccount) {
    return {false, "Sua conta no Looty Bay Bank ja esta aberta.",
            Color{165, 205, 245, 255}};
  }
  if (!roleSys.CanOpenBankAccount()) {
    return {false,
            "Apenas CIVIS podem abrir conta presencialmente no Looty Bay Bank!",
            Color{245, 95, 110, 255}};
  }
  profile.hasBankAccount = true;
  return {true,
          "Conta aberta no Looty Bay Bank! Dinheiro limpo depositado fica "
          "100% protegido.",
          Color{95, 240, 150, 255}};
}

SimActionOutcome LootyBaySim::DepositCleanCash(SaveProfileV3 &profile,
                                               int64_t amount) const {
  if (!profile.hasBankAccount) {
    return {false, "Abra uma conta no Looty Bay Bank como Civil primeiro!",
            Color{245, 125, 105, 255}};
  }
  const int64_t amt = std::min(std::max<int64_t>(0, amount), profile.cleanCash);
  if (amt <= 0) {
    return {false, "Sem dinheiro limpo para depositar (lave o sujo primeiro).",
            Color{245, 185, 95, 255}};
  }
  profile.cleanCash -= amt;
  profile.bankBalance += amt;
  return {true, "Depositado $" + std::to_string(amt) + " no Looty Bay Bank.",
          Color{95, 240, 150, 255}};
}

SimActionOutcome LootyBaySim::WithdrawBankCash(SaveProfileV3 &profile,
                                               int64_t amount) const {
  if (!profile.hasBankAccount) {
    return {false, "Voce nao possui conta bancaria aberta.",
            Color{245, 125, 105, 255}};
  }
  const int64_t amt =
      std::min(std::max<int64_t>(0, amount), profile.bankBalance);
  if (amt <= 0) {
    return {false, "Saldo insuficiente no banco.", Color{245, 185, 95, 255}};
  }
  profile.bankBalance -= amt;
  profile.cleanCash += amt;
  return {true, "Sacou $" + std::to_string(amt) + " do banco.",
          Color{120, 215, 255, 255}};
}

SimActionOutcome LootyBaySim::WithdrawAtm(SaveProfileV3 &profile,
                                          int64_t amount) const {
  return WithdrawBankCash(profile, amount);
}

SimActionOutcome LootyBaySim::HackAtm(int atmIdx, const RoleSystem &roleSys,
                                      const PlayerInventoryState &inv,
                                      int64_t &dirtyCash) {
  if (atmIdx < 0 || atmIdx >= static_cast<int>(atms_.size()))
    return {false, "ATM invalido.", RED};
  auto &a = atms_[static_cast<size_t>(atmIdx)];
  if (a.hacked)
    return {false, "ATM ja foi arrombado.", GRAY};
  if (!roleSys.CanCommitHeist()) {
    return {false, "Vista a mascara ([J]) para arrombar o ATM!",
            Color{245, 195, 85, 255}};
  }
  if (!HasItemInBag(inv, "lockpick_set") &&
      !HasItemInBag(inv, "signal_jammer")) {
    return {false, "Precisa de Kit Lockpick ou Signal Jammer!",
            Color{245, 95, 110, 255}};
  }
  a.hacked = true;
  dirtyCash += 6500;
  globalAlarmActive_ = true;
  return {true, "ATM arrombado! +$6.500 sujos (Alerta Policial acionado)!",
          Color{250, 215, 80, 255}};
}

SimActionOutcome LootyBaySim::SellCargoToSmuggler(PlayerInventoryState &inv,
                                                  const GameDatabase &db,
                                                  int64_t &dirtyCash) const {
  int64_t payout = 0;
  int crates = 0;
  auto sellFrom = [&](GridInventory &grid) {
    for (size_t i = grid.Items().size(); i > 0; --i) {
      const auto &inst = grid.Items()[i - 1];
      if (inst.itemId != "cargo_crate")
        continue;
      if (const ItemDef *def = db.FindItem(inst.itemId)) {
        payout += static_cast<int64_t>(def->valueEther) * inst.count;
        crates += inst.count;
        grid.RemoveIndex(i - 1);
      }
    }
  };
  sellFrom(inv.bag);
  sellFrom(inv.vehicleCargo);

  if (crates == 0) {
    return {false, "Nenhuma Caixa de Contrabando (Cargo) para vender.",
            Color{235, 185, 95, 255}};
  }
  dirtyCash += payout;
  return {true,
          "Smuggler comprou " + std::to_string(crates) + " Cargo por $" +
              std::to_string(payout) + " sujos!",
          Color{120, 240, 155, 255}};
}

SimActionOutcome LootyBaySim::FirePlayerWeapon(Vector3 origin, Vector3 dir,
                                               RoleSystem &roleSys,
                                               SaveProfileV3 &profile) {
  if (!roleSys.CanUseWeaponsOrHeistTools()) {
    return {false, "Civis nao podem sacar armas em Looty Bay! Vista a mascara ([J]).",
            Color{250, 195, 85, 255}};
  }

  const Vector3 ndir = Vector3Normalize(dir);
  constexpr float kMaxRange = 48.0f;
  int hitIdx = -1;
  float bestT = kMaxRange;

  for (size_t i = 0; i < bots_.size(); ++i) {
    const auto &b = bots_[i];
    if (!b.alive)
      continue;
    const Vector3 center{b.position.x, b.position.y + 1.0f, b.position.z};
    const Vector3 toCenter = Vector3Subtract(center, origin);
    const float proj = Vector3DotProduct(toCenter, ndir);
    if (proj < 0.0f || proj > bestT)
      continue;
    const Vector3 closest = Vector3Add(origin, Vector3Scale(ndir, proj));
    if (Vector3Distance(closest, center) <= 0.85f) {
      bestT = proj;
      hitIdx = static_cast<int>(i);
    }
  }

  const Vector3 endPt = Vector3Add(origin, Vector3Scale(ndir, bestT));
  tracers_.push_back({origin, endPt, {255, 230, 120, 255}, 0.12f});

  if (hitIdx < 0) {
    return {true, "", WHITE};
  }

  auto &target = bots_[static_cast<size_t>(hitIdx)];
  if (target.kind == BotKind::Civilian) {
    const auto res = roleSys.OnAttackCivilian();
    if (!res.ok) {
      return {false, res.message, Color{245, 95, 110, 255}};
    }
    target.hp -= 40.0f;
    if (target.hp <= 0.0f)
      target.alive = false;
    return {true, res.message, Color{245, 85, 95, 255}};
  }

  if (target.kind == BotKind::Police && roleSys.Role() == PlayerRole::Cop) {
    return {false, "Fogo amigo contra policial bloqueado.",
            Color{140, 190, 245, 255}};
  }

  target.hp -= 45.0f;
  if (target.kind == BotKind::Police) {
    globalAlarmActive_ = true;
  }

  if (target.hp <= 0.0f) {
    target.alive = false;
    if (target.kind == BotKind::RivalCriminal &&
        roleSys.Role() == PlayerRole::Cop) {
      const int64_t bonus = std::max<int64_t>(2000, target.contrabandValue / 4);
      profile.cleanCash += bonus;
      return {true,
              "Contrabando confiscado de " + target.name + "! Comissao: +$" +
                  std::to_string(bonus) + " limpos.",
              Color{95, 200, 255, 255}};
    }
    return {true, target.name + " neutralizado!", Color{250, 190, 90, 255}};
  }

  return {true, "Acertou " + target.name + "!", Color{250, 220, 120, 255}};
}

} // namespace grimor
