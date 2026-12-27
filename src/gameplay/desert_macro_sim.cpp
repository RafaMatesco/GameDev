#include "desert_macro_sim.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>

namespace grimor {

bool DesertMacroSim::DeductFunds(SaveProfileV3 &profile, int64_t cost) {
  if (cost <= 0)
    return true;
  if (profile.cleanCash + profile.bankBalance < cost)
    return false;
  if (profile.cleanCash >= cost) {
    profile.cleanCash -= cost;
  } else {
    const int64_t rem = cost - profile.cleanCash;
    profile.cleanCash = 0;
    profile.bankBalance -= rem;
  }
  return true;
}

AdjacencyModifiers
DesertMacroSim::ComputeAdjacencyModifiers(const OverworldGrid &grid,
                                          int hexId) {
  AdjacencyModifiers mod{};
  const SettlementNode *s = grid.FindSettlement(hexId);
  if (!s)
    return mod;

  for (AdjacencyType t : s->adjacencyBonuses) {
    switch (t) {
    case AdjacencyType::ArmsFactory:
      mod.weaponCostMult *= 0.85f;
      break;
    case AdjacencyType::GearFactory:
      mod.gearCostMult *= 0.90f;
      break;
    case AdjacencyType::Bunker:
      mod.bonusDefense += 3;
      break;
    case AdjacencyType::Laboratory:
      mod.benchSpeedMult += 0.20f;
      break;
    case AdjacencyType::Reservoir:
      mod.extraYieldChance = std::min(1.0f, mod.extraYieldChance + 0.50f);
      break;
    case AdjacencyType::AbandonedCheckpoint:
      mod.hasAlliedGuards = true;
      break;
    case AdjacencyType::BlackMarketHub:
      mod.cargoValueMult *= 1.12f;
      break;
    case AdjacencyType::None:
      break;
    }
  }
  return mod;
}

bool DesertMacroSim::IsDistrictOwner(const OverworldGrid &grid, int districtId,
                                     const std::string &ownerId) {
  if (ownerId.empty())
    return false;
  int count = 0;
  for (const auto &s : grid.Settlements()) {
    if (s.districtId == districtId && s.ownerId == ownerId) {
      ++count;
    }
  }
  return count >= kDistrictMajorityThreshold;
}

bool DesertMacroSim::IsShadowGovernor(const OverworldGrid &grid,
                                      const std::string &ownerId) {
  for (const auto &d : grid.Districts()) {
    if (d.isHighlands) {
      return IsDistrictOwner(grid, d.id, ownerId);
    }
  }
  return false;
}

MacroOutcome DesertMacroSim::PurchaseSettlementTitle(int hexId,
                                                     OverworldGrid &grid,
                                                     SaveProfileV3 &profile) {
  SettlementNode *s = grid.FindSettlementMut(hexId);
  if (!s)
    return {false, "Hexagono invalido.", RED};
  if (s->IsUnlocked())
    return {false, "Este assentamento ja possui dono (" + s->ownerName + ").",
            Color{245, 185, 90, 255}};
  if (static_cast<int>(profile.ownedSettlements.size()) >=
      SaveProfileV3::kMaxOwnedSettlements) {
    return {false,
            "Limite maximo atingido (5 Settlement Titles por jogador).",
            Color{245, 95, 110, 255}};
  }
  const DistrictDef *d = grid.FindDistrict(s->districtId);
  if (!d)
    return {false, "Distrito invalido.", RED};

  if (!DeductFunds(profile, d->settlementCost)) {
    return {false,
            "Fundos limpos/banco insuficientes! Necessario $" +
                std::to_string(d->settlementCost),
            Color{245, 95, 110, 255}};
  }

  s->ownerId = "PLAYER";
  s->ownerName = "Voce";
  profile.ownedSettlements.push_back(hexId);
  return {true,
          "Settlement Title comprado: " + s->code + " (" + d->name + ")!",
          Color{95, 245, 145, 255}};
}

MacroOutcome DesertMacroSim::RentPlot(int hexId, int plotIndex,
                                      const OverworldGrid &grid,
                                      SaveProfileV3 &profile) {
  const SettlementNode *s = grid.FindSettlement(hexId);
  if (!s || !s->IsUnlocked()) {
    return {false, "Assentamento trancado! Compre o Settlement Title primeiro.",
            Color{245, 105, 110, 255}};
  }
  if (plotIndex < 0 || plotIndex >= 4)
    return {false, "Indice de lote invalido.", RED};
  const DistrictDef *d = grid.FindDistrict(s->districtId);
  if (!d)
    return {false, "Distrito invalido.", RED};

  if (!DeductFunds(profile, d->plotCost)) {
    return {false,
            "Fundos insuficientes para alugar lote ($" +
                std::to_string(d->plotCost) + ").",
            Color{245, 95, 110, 255}};
  }

  profile.rentedPlot = {hexId, plotIndex};
  return {true,
          "Lote #" + std::to_string(plotIndex + 1) + " alugado em " + s->code +
              "! Botao HOME liberado no Overworld.",
          Color{95, 245, 145, 255}};
}

MacroOutcome DesertMacroSim::BuildBaseModule(int hexId,
                                             const std::string &moduleType,
                                             const OverworldGrid &grid,
                                             SaveProfileV3 &profile) {
  if (profile.rentedPlot.hexId != hexId || !profile.rentedPlot.IsValid()) {
    return {false, "Voce precisa ter um lote alugado neste assentamento!",
            Color{245, 165, 85, 255}};
  }

  int64_t baseCost = 25000;
  if (moduleType == "house") baseCost = 35000;
  else if (moduleType == "garage") baseCost = 30000;
  else if (moduleType == "cargo_bench") baseCost = 40000;
  else if (moduleType == "laundering_desk") baseCost = 55000;
  else if (moduleType == "defense_turret") baseCost = 45000;

  const auto mod = ComputeAdjacencyModifiers(grid, hexId);
  const int64_t finalCost =
      static_cast<int64_t>(std::round(static_cast<double>(baseCost) * mod.gearCostMult));
  if (!DeductFunds(profile, finalCost)) {
    return {false,
            "Fundos insuficientes para construir " + moduleType + " ($" +
                std::to_string(finalCost) + ").",
            Color{245, 95, 110, 255}};
  }

  profile.baseModules.push_back({hexId, moduleType, 1, -22.0f, -20.0f});
  return {true,
          "Modulo construido na base: " + moduleType + " ($" +
              std::to_string(finalCost) + ")!",
          Color{95, 240, 155, 255}};
}

MacroOutcome DesertMacroSim::LaunderAtBase(int hexId, int64_t dirtyAmount,
                                           const OverworldGrid &grid,
                                           SaveProfileV3 &profile) {
  const int64_t amt = std::min(std::max<int64_t>(0, dirtyAmount), profile.dirtyCash);
  if (amt <= 0) {
    return {false, "Sem dinheiro sujo para lavar.", Color{245, 185, 95, 255}};
  }

  const SettlementNode *s = grid.FindSettlement(hexId);
  float taxRate = kSettlementTaxRate; // 5% imposto padrao do assentamento
  if (s && IsDistrictOwner(grid, s->districtId, "PLAYER")) {
    // District Owner recebe fatia adicional (+2%) e +15% velocidade
    taxLedger_[hexId] +=
        static_cast<int64_t>(std::round(static_cast<double>(amt) * kDistrictOwnerBonusRate));
  }

  const int64_t tax =
      static_cast<int64_t>(std::round(static_cast<double>(amt) * taxRate));
  const int64_t cleanGained = amt - tax;

  profile.dirtyCash -= amt;
  profile.cleanCash += cleanGained;
  taxLedger_[hexId] += tax;
  if (activeVan_.hexId == hexId) {
    activeVan_.accumulatedTax = taxLedger_[hexId];
  }

  return {true,
          "Lavado na Base (5% imposto): +$" + std::to_string(cleanGained) +
              " limpos ($" + std::to_string(tax) + " para a Van de Impostos).",
          Color{95, 245, 150, 255}};
}

MacroOutcome DesertMacroSim::ProcessCargoAtBench(PlayerInventoryState &inv,
                                                 const GameDatabase &db,
                                                 const OverworldGrid &grid,
                                                 int hexId, int64_t &dirtyCash,
                                                 bool forceExtraYieldForTest) {
  int crates = 0;
  int64_t baseValue = 0;
  auto consumeFrom = [&](GridInventory &g) {
    for (size_t i = g.Items().size(); i > 0; --i) {
      const auto &inst = g.Items()[i - 1];
      if (inst.itemId != "cargo_crate")
        continue;
      if (const ItemDef *def = db.FindItem(inst.itemId)) {
        // Bancada da base rende 1.4x o valor base do Smuggler
        baseValue += static_cast<int64_t>(def->valueEther * 1.4) * inst.count;
        crates += inst.count;
        g.RemoveIndex(i - 1);
      }
    }
  };
  consumeFrom(inv.bag);
  consumeFrom(inv.vehicleCargo);

  if (crates == 0) {
    return {false, "Nenhuma Caixa de Contrabando (Cargo) para processar.",
            Color{245, 185, 95, 255}};
  }

  const auto mod = ComputeAdjacencyModifiers(grid, hexId);
  double total = static_cast<double>(baseValue) * mod.cargoValueMult;
  bool bonusYield = false;
  if (mod.extraYieldChance > 0.0f &&
      (forceExtraYieldForTest || (std::rand() % 100) <
                                     static_cast<int>(mod.extraYieldChance * 100.0f))) {
    total *= 1.50;
    bonusYield = true;
  }

  const int64_t payout = static_cast<int64_t>(std::round(total));
  dirtyCash += payout;
  return {true,
          "Cargo processado na bancada: +$" + std::to_string(payout) +
              " sujos" + (bonusYield ? " (RENDIMENTO EXTRA RESERVATORIO!)" : ""),
          Color{120, 245, 165, 255}};
}

void DesertMacroSim::AccrueSimulatedResidentTaxes(int hexId, int64_t taxAmount) {
  if (taxAmount <= 0)
    return;
  taxLedger_[hexId] += taxAmount;
  if (activeVan_.hexId == hexId) {
    activeVan_.accumulatedTax = taxLedger_[hexId];
  }
}

int64_t DesertMacroSim::GetTaxVanBalance(int hexId) const {
  auto it = taxLedger_.find(hexId);
  return (it != taxLedger_.end()) ? it->second : 0;
}

int DesertMacroSim::ComputeBaseDefense(int baseLevel, const OverworldGrid &grid,
                                       int hexId) {
  const auto mod = ComputeAdjacencyModifiers(grid, hexId);
  return 3 + std::max(0, baseLevel) * 2 + mod.bonusDefense;
}

void DesertMacroSim::InitForSettlement(int hexId, const OverworldGrid &grid,
                                       const SaveProfileV3 &profile) {
  bots_.clear();
  const SettlementNode *s = grid.FindSettlement(hexId);

  // Semente inicial de imposto acumulado na van para o dono poder testar coleta
  if (taxLedger_.find(hexId) == taxLedger_.end()) {
    taxLedger_[hexId] = (s && s->ownerId == "PLAYER") ? 18500 : 12000;
  }

  activeVan_ = TaxVanState{};
  activeVan_.hexId = hexId;
  activeVan_.accumulatedTax = taxLedger_[hexId];

  // Base rival raidavel com Breach Decoders
  rivalBase_ = RivalBaseState{};
  rivalBase_.hexId = hexId;
  rivalBase_.clanName = (s && !s->ownerName.empty()) ? s->ownerName : "Cla Rival";
  rivalBase_.maxDefenseScore = ComputeBaseDefense(1, grid, hexId);
  rivalBase_.defenseScore = rivalBase_.maxDefenseScore;
  rivalBase_.vaultDirtyCash = 75000;

  // Guardas aliados se houver AbandonedCheckpoint adjacente!
  const auto mod = ComputeAdjacencyModifiers(grid, hexId);
  if (mod.hasAlliedGuards) {
    bots_.push_back({"Guarda Aliado 1", true, {-12.0f, 0.0f, -8.0f}, 100.0f, true});
    bots_.push_back({"Guarda Aliado 2", true, {12.0f, 0.0f, -8.0f}, 100.0f, true});
  }
  (void)profile;
}

MacroOutcome DesertMacroSim::StartTaxVanCollection(int hexId,
                                                   const OverworldGrid &grid,
                                                   const SaveProfileV3 &profile) {
  const SettlementNode *s = grid.FindSettlement(hexId);
  if (!s || s->ownerId != "PLAYER") {
    return {false, "Apenas o dono do assentamento pode coletar a Van de Impostos!",
            Color{245, 115, 105, 255}};
  }
  if (activeVan_.hexId != hexId) {
    InitForSettlement(hexId, grid, profile);
  }
  if (activeVan_.accumulatedTax <= 0) {
    return {false, "A Van de Impostos esta vazia no momento.",
            Color{235, 195, 105, 255}};
  }
  activeVan_.collecting = true;
  activeVan_.globalAlertActive = true;
  activeVan_.collectProgressSec = 0.0f;

  // Spawna onda de bots invasores atraidos pelo Alerta Global da van!
  bots_.push_back({"Invasor Cla 1", false, {-26.0f, 0.0f, -14.0f}, 80.0f, true});
  bots_.push_back({"Invasor Cla 2", false, {26.0f, 0.0f, -14.0f}, 80.0f, true});

  return {true,
          "ALERTA GLOBAL! Coletando Van de Impostos (30s) - defenda contra "
          "invasores!",
          Color{250, 200, 70, 255}};
}

MacroOutcome DesertMacroSim::StepTaxVanCollection(float dt,
                                                  const OverworldGrid &grid,
                                                  SaveProfileV3 &profile) {
  if (!activeVan_.collecting)
    return {false, "", WHITE};

  activeVan_.collectProgressSec += dt;
  if (activeVan_.collectProgressSec < TaxVanState::kCollectDurationSec) {
    return {false, "", WHITE};
  }

  int64_t payout = activeVan_.accumulatedTax;
  if (IsShadowGovernor(grid, "PLAYER")) {
    // 1% de tributo global sobre receita dos demais distritos
    payout += static_cast<int64_t>(
        std::round(static_cast<double>(simulatedGlobalDistrictRevenue_) *
                   kShadowGovernorGlobalRate));
  }

  taxLedger_[activeVan_.hexId] = 0;
  activeVan_.accumulatedTax = 0;
  activeVan_.collecting = false;
  activeVan_.globalAlertActive = false;
  activeVan_.collectProgressSec = 0.0f;
  profile.cleanCash += payout;

  return {true,
          "VAN DE IMPOSTOS COLETADA! +$" + std::to_string(payout) +
              " limpos resgatados!",
          Color{95, 245, 145, 255}};
}

MacroOutcome DesertMacroSim::ChannelBreachDecoder(float dt,
                                                  PlayerInventoryState &inv) {
  if (rivalBase_.breached) {
    return {false, "Base ja esta em estado BREACHED! Saqueie o cofre.",
            Color{120, 235, 165, 255}};
  }

  // Procura Breach Decoder na mochila
  int decoderIdx = -1;
  for (size_t i = 0; i < inv.bag.Items().size(); ++i) {
    if (inv.bag.Items()[i].itemId == "breach_decoder") {
      decoderIdx = static_cast<int>(i);
      break;
    }
  }
  if (!rivalBase_.decoderActive) {
    if (decoderIdx < 0) {
      return {false, "Necessario Breach Decoder ($200.000) na mochila para raid!",
              Color{245, 95, 110, 255}};
    }
    inv.bag.RemoveIndex(static_cast<size_t>(decoderIdx));
    rivalBase_.decoderActive = true;
    rivalBase_.decoderChannelSec = 0.0f;
  }

  rivalBase_.decoderChannelSec += dt;
  if (rivalBase_.decoderChannelSec < RivalBaseState::kDecoderChannelDurationSec) {
    return {false, "", WHITE};
  }

  // Decoder concluiu: reduz defenseScore em 5!
  rivalBase_.decoderActive = false;
  rivalBase_.decoderChannelSec = 0.0f;
  rivalBase_.defenseScore =
      std::max(0, rivalBase_.defenseScore - RivalBaseState::kDecoderPower);

  if (rivalBase_.defenseScore <= 0) {
    rivalBase_.breached = true;
    rivalBase_.breachTimerSec = RivalBaseState::kBreachOpenDurationSec;
    return {true,
            "BASE RIVAL BREACHED (180s)! Cofre liberado para saque!",
            Color{250, 215, 75, 255}};
  }

  return {true,
          "Breach Decoder concluido (-5 Defesa). Defesa restante: " +
              std::to_string(rivalBase_.defenseScore),
          Color{250, 175, 80, 255}};
}

MacroOutcome DesertMacroSim::LootBreachedBase(SaveProfileV3 &profile,
                                              PlayerInventoryState &inv,
                                              const GameDatabase &db) {
  if (!rivalBase_.breached) {
    return {false, "A base ainda esta trancada! Use Breach Decoders primeiro.",
            Color{245, 115, 105, 255}};
  }
  if (rivalBase_.looted) {
    return {false, "Cofre da base rival ja foi saqueado.", GRAY};
  }
  rivalBase_.looted = true;
  profile.dirtyCash += rivalBase_.vaultDirtyCash;
  if (const ItemDef *gold = db.FindItem("gold_bar")) {
    inv.bag.TryAddItem(*gold, 2);
  }
  return {true,
          "RAID CONCLUIDO! Saqueou $" +
              std::to_string(rivalBase_.vaultDirtyCash) +
              " sujos + 2x Barra de Ouro!",
          Color{95, 245, 150, 255}};
}

void DesertMacroSim::OnDeathInDesert(PlayerInventoryState &inv,
                                     int64_t &dirtyCash) {
  inv.OnDeathClearVulnerable();
  dirtyCash = 0;
}

void DesertMacroSim::Step(float dt, Vector3 playerPos,
                          const OverworldGrid &grid, SaveProfileV3 &profile,
                          std::vector<std::string> &outEvents) {
  if (activeVan_.collecting) {
    const auto res = StepTaxVanCollection(dt, grid, profile);
    if (res.ok) {
      outEvents.push_back(res.message);
    }
  }
  if (rivalBase_.breached) {
    rivalBase_.breachTimerSec = std::max(0.0f, rivalBase_.breachTimerSec - dt);
    if (rivalBase_.breachTimerSec <= 0.0f) {
      rivalBase_.breached = false;
      rivalBase_.defenseScore = rivalBase_.maxDefenseScore;
      outEvents.push_back("Seguranca da base rival foi restaurada!");
    }
  }

  // Move bots invasores em direcao a van durante coleta
  for (auto &b : bots_) {
    if (!b.alive || b.allied)
      continue;
    const Vector3 goal = activeVan_.collecting ? TaxVanPos() : playerPos;
    const Vector3 toGoal = Vector3Subtract(goal, b.position);
    if (Vector3Length(toGoal) > 2.5f) {
      b.position = Vector3Add(b.position,
                              Vector3Scale(Vector3Normalize(toGoal), 3.2f * dt));
    }
  }
}

} // namespace grimor
