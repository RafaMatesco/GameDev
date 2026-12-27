#include "support_nodes_sim.h"

#include "looty_bay_sim.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>

namespace grimor {

std::vector<BlackMarketItem> SupportNodesSim::BlackMarketCatalog() {
  return {
      {"pistol_9mm", "Pistola 9mm Tatica", BlackMarketTab::Gear, 2500, true,
       false, 0},
      {"smg_compact", "Submetralhadora Compacta", BlackMarketTab::Gear, 8500,
       true, false, 1},
      {"lockpick_set", "Kit Lockpick", BlackMarketTab::Gear, 600, false, true,
       0},
      {"signal_jammer", "Signal Jammer (Grand Hotel/Bank)",
       BlackMarketTab::Gear, 25000, false, true, 0},
      {"breach_decoder", "Breach Decoder (Raid = 5)", BlackMarketTab::Gear,
       200000, false, true, 0},
      {"medkit_tactical", "Kit Medico Tatico", BlackMarketTab::Gear, 800, false,
       true, 0},
      {"free_sedan", "Seda Basico Gratuito (Hobo)", BlackMarketTab::Vehicles,
       0, false, false, 0},
      {"tactical_suv", "SUV Blindado de Deserto", BlackMarketTab::Vehicles,
       45000, false, true, 2},
      {"mod_laundering", "Mesa de Lavagem (Base 5%)",
       BlackMarketTab::Construction, 55000, false, true, 0},
      {"mod_cargo_bench", "Bancada de Cargo (Base)",
       BlackMarketTab::Construction, 40000, false, true, 0},
  };
}

int64_t SupportNodesSim::EffectiveBlackMarketPrice(const BlackMarketItem &entry,
                                                   const OverworldGrid &grid,
                                                   const SaveProfileV3 &profile) {
  if (entry.basePrice <= 0)
    return 0;
  double mult = 1.0;
  if (profile.rentedPlot.IsValid()) {
    const auto mod =
        DesertMacroSim::ComputeAdjacencyModifiers(grid, profile.rentedPlot.hexId);
    if (entry.isWeapon)
      mult *= mod.weaponCostMult;
    if (entry.isGearOrTool)
      mult *= mod.gearCostMult;
  }
  return std::max<int64_t>(0, static_cast<int64_t>(std::round(entry.basePrice * mult)));
}

MacroOutcome SupportNodesSim::BuyBlackMarketItem(const BlackMarketItem &entry,
                                                 const OverworldGrid &grid,
                                                 SaveProfileV3 &profile,
                                                 PlayerInventoryState &inv,
                                                 const GameDatabase &db) {
  if (profile.jailYears < entry.requiredJailYears) {
    return {false,
            "Requer " + std::to_string(entry.requiredJailYears) +
                " anos de Prisao permanentes!",
            Color{245, 115, 105, 255}};
  }
  const int64_t price = EffectiveBlackMarketPrice(entry, grid, profile);
  if (profile.cleanCash + profile.bankBalance < price) {
    return {false, "Fundos insuficientes ($" + std::to_string(price) + ").",
            Color{245, 95, 110, 255}};
  }

  if (entry.tab == BlackMarketTab::Gear) {
    const ItemDef *def = db.FindItem(entry.itemId);
    if (!def)
      return {false, "Item invalido no catalogo.", RED};
    if (!inv.bag.TryAddItem(*def, 1)) {
      return {false, "Mochila cheia! Libere espaco WxH.",
              Color{245, 165, 85, 255}};
    }
  }

  if (profile.cleanCash >= price) {
    profile.cleanCash -= price;
  } else {
    const int64_t rem = price - profile.cleanCash;
    profile.cleanCash = 0;
    profile.bankBalance -= rem;
  }

  return {true,
          "Comprado no Black Market: " + entry.displayName + " ($" +
              std::to_string(price) + ")!",
          Color{95, 240, 150, 255}};
}

MacroOutcome SupportNodesSim::LaunderAtHub(int64_t dirtyAmount,
                                           SaveProfileV3 &profile) {
  const int64_t amt =
      std::min(std::max<int64_t>(0, dirtyAmount), profile.dirtyCash);
  if (amt <= 0) {
    return {false, "Sem dinheiro sujo para lavar no HUB.",
            Color{245, 185, 95, 255}};
  }
  const int64_t fee =
      static_cast<int64_t>(std::round(static_cast<double>(amt) * kHubLaunderingFee));
  const int64_t cleanGained = amt - fee;
  profile.dirtyCash -= amt;
  profile.cleanCash += cleanGained;
  return {true,
          "Lavado no HUB (taxa 15%): +$" + std::to_string(cleanGained) +
              " limpos!",
          Color{95, 245, 150, 255}};
}

MacroOutcome SupportNodesSim::DepositHubCashSafe(int64_t amount,
                                                 SaveProfileV3 &profile) {
  const int64_t amt =
      std::min(std::max<int64_t>(0, amount), profile.cleanCash);
  if (amt <= 0) {
    return {false, "Sem dinheiro vivo limpo para guardar no Cofre do HUB.",
            Color{245, 185, 95, 255}};
  }
  profile.cleanCash -= amt;
  profile.hubCashSafe += amt;
  return {true,
          "Guardou $" + std::to_string(amt) +
              " no Cofre do HUB (restrito a dinheiro vivo).",
          Color{120, 235, 165, 255}};
}

MacroOutcome SupportNodesSim::WithdrawHubCashSafe(int64_t amount,
                                                  SaveProfileV3 &profile) {
  const int64_t amt =
      std::min(std::max<int64_t>(0, amount), profile.hubCashSafe);
  if (amt <= 0) {
    return {false, "Cofre do HUB vazio.", Color{245, 185, 95, 255}};
  }
  profile.hubCashSafe -= amt;
  profile.cleanCash += amt;
  return {true, "Retirou $" + std::to_string(amt) + " do Cofre do HUB.",
          Color{120, 215, 255, 255}};
}

MacroOutcome SupportNodesSim::PlayRoulette(int64_t bet, bool betRed,
                                           SaveProfileV3 &profile,
                                           int forceRollOverride) {
  if (bet <= 0 || profile.cleanCash < bet) {
    return {false, "Dinheiro limpo insuficiente para apostar na Roleta.",
            Color{245, 115, 105, 255}};
  }
  const int roll =
      (forceRollOverride >= 0) ? (forceRollOverride % 37) : (std::rand() % 37);
  const bool isRed = (roll > 0 && (roll % 2 == 1));
  const bool won = (roll != 0) && (betRed == isRed);

  if (won) {
    profile.cleanCash += bet;
    return {true,
            "ROLETA (" + std::to_string(roll) + "): VITORIA! +$" +
                std::to_string(bet) + " limpos!",
            Color{95, 245, 145, 255}};
  }
  profile.cleanCash -= bet;
  return {true,
          "ROLETA (" + std::to_string(roll) + "): Perdeu $" +
              std::to_string(bet) + ".",
          Color{245, 105, 110, 255}};
}

int SupportNodesSim::ComputeSalesCenterBonusPct(const OverworldGrid &grid,
                                                const SaveProfileV3 &profile) {
  if (!profile.rentedPlot.IsValid())
    return 0; // Hobo nao recebe bonus territorial
  const SettlementNode *s = grid.FindSettlement(profile.rentedPlot.hexId);
  if (!s)
    return 0;
  const DistrictDef *d = grid.FindDistrict(s->districtId);
  return d ? d->fenceBonusPct : 0;
}

MacroOutcome SupportNodesSim::SellLootAtSalesCenter(PlayerInventoryState &inv,
                                                    const GameDatabase &db,
                                                    const OverworldGrid &grid,
                                                    SaveProfileV3 &profile) {
  int64_t baseTotal = 0;
  int sold = 0;
  for (size_t i = inv.bag.Items().size(); i > 0; --i) {
    const auto &inst = inv.bag.Items()[i - 1];
    if (!LootyBaySim::IsSellableLoot(inst.itemId))
      continue;
    if (const ItemDef *def = db.FindItem(inst.itemId)) {
      baseTotal += static_cast<int64_t>(def->valueEther) * inst.count;
      inv.bag.RemoveIndex(i - 1);
      ++sold;
    }
  }

  if (sold == 0 || baseTotal <= 0) {
    return {false, "Sem itens roubados na mochila para vender no Sales Center.",
            Color{245, 185, 95, 255}};
  }

  const int bonusPct = ComputeSalesCenterBonusPct(grid, profile);
  const int64_t finalPayout =
      baseTotal + (baseTotal * static_cast<int64_t>(bonusPct)) / 100;
  profile.dirtyCash += finalPayout;

  return {true,
          "Sales Center (+ " + std::to_string(bonusPct) + "% bonus): +$" +
              std::to_string(finalPayout) + " sujos!",
          Color{120, 245, 155, 255}};
}

std::vector<std::string>
SupportNodesSim::QueryInformants(const OverworldGrid &grid) {
  int unlocked = 0;
  for (const auto &s : grid.Settlements()) {
    if (s.IsUnlocked())
      ++unlocked;
  }
  return {
      "Informante: Grand Hotel (Recanto do Sol) exige Signal Jammer - carro de "
      "exposicao ativo.",
      "Informante: " + std::to_string(unlocked) +
          " assentamento(s) ativo(s) no Deserto com Vans de Impostos vulneraveis.",
      "Informante: Alugar lote em Highlands garante +30% de bonus no Sales Center.",
  };
}

int64_t SupportNodesSim::ComputeTotalWealth(const SaveProfileV3 &profile,
                                            const PlayerInventoryState &inv,
                                            const GameDatabase &db,
                                            const OverworldGrid &grid) {
  int64_t wealth = profile.dirtyCash + profile.cleanCash + profile.bankBalance +
                   profile.hubCashSafe;
  wealth += inv.bag.TotalValue(db) + inv.vehicleTrunk.TotalValue(db) +
            inv.vehicleCargo.TotalValue(db) + inv.nightstandSafe.TotalValue(db);

  for (int hexId : profile.ownedSettlements) {
    if (const SettlementNode *s = grid.FindSettlement(hexId)) {
      if (const DistrictDef *d = grid.FindDistrict(s->districtId)) {
        wealth += d->settlementCost;
      }
    }
  }
  if (profile.rentedPlot.IsValid()) {
    if (const SettlementNode *s = grid.FindSettlement(profile.rentedPlot.hexId)) {
      if (const DistrictDef *d = grid.FindDistrict(s->districtId)) {
        wealth += d->plotCost;
      }
    }
  }
  wealth += static_cast<int64_t>(profile.baseModules.size()) * 35000;
  return std::max<int64_t>(0, wealth);
}

int SupportNodesSim::CalculateJailYearsFromWealth(int64_t totalWealth) {
  return std::max(1, static_cast<int>(totalWealth / kWealthPerJailYear));
}

std::vector<std::string>
SupportNodesSim::SyncPermanentJailUnlocks(SaveProfileV3 &profile) {
  struct Milestone {
    int years;
    const char *id;
  };
  const Milestone kMilestones[4] = {
      {1, "tattoo_rookie_barcode"},
      {5, "tattoo_desert_viper"},
      {15, "tattoo_highlands_crown"},
      {30, "tattoo_federal_legend"},
  };

  std::vector<std::string> newlyAdded;
  for (const auto &m : kMilestones) {
    if (profile.jailYears >= m.years) {
      if (std::find(profile.unlockedTattoos.begin(),
                    profile.unlockedTattoos.end(),
                    m.id) == profile.unlockedTattoos.end()) {
        profile.unlockedTattoos.push_back(m.id);
        newlyAdded.push_back(m.id);
      }
    }
  }
  return newlyAdded;
}

FederalRaidReport SupportNodesSim::TriggerFederalRaid(SaveProfileV3 &profile,
                                                      PlayerInventoryState &inv,
                                                      const GameDatabase &db,
                                                      OverworldGrid &grid) {
  FederalRaidReport rep{};
  rep.confiscatedWealth = ComputeTotalWealth(profile, inv, db, grid);
  rep.jailYearsAdded = CalculateJailYearsFromWealth(rep.confiscatedWealth);

  // Reset completo de bens temporarios, terrenos, bases, inventarios e banco
  profile.dirtyCash = 0;
  profile.cleanCash = 15000; // Recomeço limpo como Hobo
  profile.bankBalance = 0;
  profile.hubCashSafe = 0;
  profile.hasBankAccount = false;
  profile.ownedSettlements.clear();
  profile.rentedPlot = RentedPlotRef{};
  profile.baseModules.clear();

  inv.bag.Clear();
  inv.vehicleTrunk.Clear();
  inv.vehicleCargo.Clear();
  inv.nightstandSafe.Clear();

  // Preserva e soma Jail Years permanentes + tatuagens/desbloqueios
  profile.jailYears += rep.jailYearsAdded;
  rep.totalJailYears = profile.jailYears;
  rep.newlyUnlockedTattoos = SyncPermanentJailUnlocks(profile);

  // Reinicia ciclo de 7 dias e reseta propriedade territorial no grid
  profile.wipeDeadline = static_cast<int64_t>(std::time(nullptr)) +
                         SaveProfileV3::kDefaultWipeDurationSec;
  grid.ResetDefaultLayout();
  return rep;
}

FederalRaidReport
SupportNodesSim::SurrenderToFederals(SaveProfileV3 &profile,
                                     PlayerInventoryState &inv,
                                     const GameDatabase &db,
                                     OverworldGrid &grid) {
  return TriggerFederalRaid(profile, inv, db, grid);
}

} // namespace grimor
