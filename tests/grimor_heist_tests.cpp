#include "audio/audio_manager.h"
#include "data/game_database.h"
#include "gameplay/desert_macro_sim.h"
#include "gameplay/looty_bay_sim.h"
#include "gameplay/role_system.h"
#include "gameplay/support_nodes_sim.h"
#include "inventory/inventory_system.h"
#include "progression/save_system.h"
#include "ui/tactical_map_ui.h"
#include "world/overworld_grid.h"
#include "world/zone_manager.h"

#include <cstdio>
#include <filesystem>
#include <set>
#include <utility>

namespace fs = std::filesystem;
using namespace grimor;

static int g_failures = 0;
#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::printf("FALHOU %s:%d  %s\n", __FILE__, __LINE__, #cond);            \
      ++g_failures;                                                            \
    }                                                                          \
  } while (0)

int main() {
  fs::path root = fs::current_path();
  for (int up = 0; up < 4; ++up) {
    if (fs::exists(root / "assets"))
      break;
    if (!root.has_parent_path())
      break;
    root = root.parent_path();
  }

  // 1. Database de itens ROB RUN (sem dependencia de MagicSystem)
  GameDatabase db;
  CHECK(db.LoadFromDirectory(root / "assets" / "data"));
  const ItemDef *pistol = db.FindItem("pistol_9mm");
  const ItemDef *jammer = db.FindItem("signal_jammer");
  const ItemDef *decoder = db.FindItem("breach_decoder");
  const ItemDef *cargo = db.FindItem("cargo_crate");
  const ItemDef *watch = db.FindItem("stolen_watch");
  CHECK(pistol && jammer && decoder && cargo && watch);

  // 2. OverworldGrid: 10 distritos, 70 assentamentos, zero sobreposicao axial,
  // Highlands Tier III e 7 estruturas de adjacencia
  OverworldGrid grid;
  CHECK(grid.Districts().size() == 10);
  CHECK(grid.Settlements().size() == 70);
  CHECK(grid.Structures().size() == 7);

  std::set<std::pair<int, int>> uniqueCoords;
  for (const auto &s : grid.Settlements()) {
    uniqueCoords.insert({s.q, s.r});
  }
  CHECK(uniqueCoords.size() == 70);

  int tier1Count = 0, tier2Count = 0, tier3Count = 0;
  for (const auto &d : grid.Districts()) {
    if (d.tier == DistrictTier::Tier1) ++tier1Count;
    if (d.tier == DistrictTier::Tier2) ++tier2Count;
    if (d.tier == DistrictTier::Tier3) {
      ++tier3Count;
      CHECK(d.isHighlands);
      CHECK(d.name == "Highlands");
      CHECK(d.plotCost == 2000000);
      CHECK(d.settlementCost == 6000000);
      CHECK(d.fenceBonusPct == 30);
    }
  }
  CHECK(tier1Count == 6 && tier2Count == 3 && tier3Count == 1);

  int withAdjacency = 0;
  for (const auto &s : grid.Settlements()) {
    if (!s.adjacencyBonuses.empty())
      ++withAdjacency;
  }
  CHECK(withAdjacency > 0);

  // Hex trancado vs destrancado
  CHECK(!grid.IsSettlementUnlocked(5)); // Highlands anel inicialmente trancado
  CHECK(grid.IsSettlementUnlocked(28)); // Rustvale RV-01 inicialmente destrancado
  grid.ApplyOwnership({5});
  CHECK(grid.IsSettlementUnlocked(5));

  // 3. ZoneManager: transicoes limpas, bloqueio de hex trancado, triggers de borda
  // e regra de extracao Criminal -> Civilian ao cruzar borda de Looty Bay
  ZoneManager zm;
  engine::Scene scene;
  engine::Entity pEnt{}, vEnt{};
  PlayerRole role = PlayerRole::Criminal;
  bool extracted = false;

  // Bloqueia entrada em hex trancado
  CHECK(!zm.TransitionTo(ZoneId::DesertSettlement, 6, grid, scene, nullptr,
                         pEnt, vEnt, role, extracted));

  // Entrada em Looty Bay sempre inicia como Civilian
  CHECK(zm.TransitionTo(ZoneId::LootyBay, -1, grid, scene, nullptr, pEnt, vEnt,
                        role, extracted));
  CHECK(zm.ActiveZone() == ZoneId::LootyBay);
  CHECK(role == PlayerRole::Civilian);
  CHECK(!zm.BorderTriggers().empty());

  // Verifica trigger de borda em Looty Bay
  std::string trigLabel;
  CHECK(!zm.CheckBorderExit({0.0f, 0.5f, 0.0f}, trigLabel));
  CHECK(zm.CheckBorderExit(zm.BorderTriggers()[0].Center(), trigLabel));

  // Simula vestir mascara (Criminal) e cruzar borda para o Overworld -> extracao limpa!
  role = PlayerRole::Criminal;
  CHECK(zm.TransitionTo(ZoneId::Overworld, -1, grid, scene, nullptr, pEnt, vEnt,
                        role, extracted));
  CHECK(extracted);
  CHECK(role == PlayerRole::Civilian);

  // Navega por todas as demais zonas placeholder e valida triggers de borda
  CHECK(zm.TransitionTo(ZoneId::DesertSettlement, 28, grid, scene, nullptr,
                        pEnt, vEnt, role, extracted));
  CHECK(zm.ActiveZone() == ZoneId::DesertSettlement && zm.ActiveHexId() == 28);
  CHECK(!zm.BorderTriggers().empty());
  CHECK(zm.CheckBorderExit(zm.BorderTriggers()[0].Center(), trigLabel));

  CHECK(zm.TransitionTo(ZoneId::HubMotel, -1, grid, scene, nullptr, pEnt, vEnt,
                        role, extracted));
  CHECK(zm.ActiveZone() == ZoneId::HubMotel && !zm.BorderTriggers().empty());

  CHECK(zm.TransitionTo(ZoneId::SalesCenter, -1, grid, scene, nullptr, pEnt,
                        vEnt, role, extracted));
  CHECK(zm.ActiveZone() == ZoneId::SalesCenter && !zm.BorderTriggers().empty());

  CHECK(zm.TransitionTo(ZoneId::Prison, -1, grid, scene, nullptr, pEnt, vEnt,
                        role, extracted));
  CHECK(zm.ActiveZone() == ZoneId::Prison && !zm.BorderTriggers().empty());

  // 4. Inventario multi-celula WxH + transferencia + morte
  PlayerInventoryState inv;
  CHECK(inv.bag.TryPlaceExact(1, 2, *jammer, 1));  // 2x2 em (1,2)
  CHECK(!inv.bag.TryPlaceExact(2, 3, *pistol, 1)); // colisao esperada!
  CHECK(inv.bag.TryAddItem(*watch, 3));
  CHECK(inv.vehicleCargo.TryAddItem(*cargo, 1));
  CHECK(inv.vehicleTrunk.TryAddItem(*decoder, 1));
  CHECK(inv.nightstandSafe.TryAddItem(*pistol, 1));
  CHECK(inv.TakeAll(inv.vehicleCargo, inv.bag, db) == 1);
  CHECK(inv.vehicleCargo.Items().empty());

  // 5. SaveSystem v3 atomico (save_v3.json)
  SaveProfileV3 prof;
  prof.dirtyCash = 42500;
  prof.cleanCash = 18000;
  prof.bankBalance = 250000;
  prof.hasBankAccount = true;
  prof.jailYears = 4;
  prof.ownedSettlements = {5, 14, 28, 35, 42, 60}; // 6o deve ser truncado (max 5)
  prof.rentedPlot = {28, 2};
  prof.baseModules = {
      {28, "house", 1, -22.0f, -20.0f},
      {28, "laundering_desk", 2, -20.0f, -18.0f},
  };
  prof.wipeDeadline = 1893456000;
  prof.activeZone = ZoneId::DesertSettlement;
  prof.activeHexId = 28;
  prof.tutorialCompleted = true;

  const fs::path tmpSave = fs::temp_directory_path() / "rob_run_m1_save_v3.json";
  CHECK(prof.Save(tmpSave, inv));

  SaveProfileV3 loaded;
  PlayerInventoryState invLoaded;
  CHECK(loaded.Load(tmpSave, invLoaded, db));
  CHECK(loaded.dirtyCash == 42500);
  CHECK(loaded.cleanCash == 18000);
  CHECK(loaded.bankBalance == 250000);
  CHECK(loaded.hasBankAccount);
  CHECK(loaded.jailYears == 4);
  CHECK(loaded.ownedSettlements.size() == 5);
  CHECK(loaded.rentedPlot.hexId == 28 && loaded.rentedPlot.plotIndex == 2);
  CHECK(!loaded.IsHobo());
  CHECK(loaded.baseModules.size() == 2);
  CHECK(loaded.baseModules[1].moduleType == "laundering_desk" &&
        loaded.baseModules[1].level == 2);
  CHECK(loaded.wipeDeadline == 1893456000);
  CHECK(loaded.activeZone == ZoneId::DesertSettlement &&
        loaded.activeHexId == 28);
  CHECK(loaded.tutorialCompleted);

  // Verifica preservacao exata das posicoes WxH no inventario
  CHECK(invLoaded.bag.Items().size() == inv.bag.Items().size());
  CHECK(invLoaded.bag.Items()[0].itemId == "signal_jammer" &&
        invLoaded.bag.Items()[0].x == 1 && invLoaded.bag.Items()[0].y == 2);
  CHECK(invLoaded.vehicleTrunk.Items().size() == 1);
  CHECK(invLoaded.nightstandSafe.Items().size() == 1);

  std::error_code ec;
  fs::remove(tmpSave, ec);

  // 6. M2: Maquina de Estados RoleSystem (regras inviolaveis)
  RoleSystem rs;
  rs.EnterLootyBay();
  CHECK(rs.Role() == PlayerRole::Civilian);
  CHECK(rs.CanOpenBankAccount());
  CHECK(!rs.CanUseWeaponsOrHeistTools());

  // Vestir mascara -> Criminal; remover mascara NAO limpa status Criminal!
  CHECK(rs.ToggleMask().ok);
  CHECK(rs.Role() == PlayerRole::Criminal && rs.IsMaskVisible());
  CHECK(rs.CanUseWeaponsOrHeistTools());
  CHECK(!rs.CanOpenBankAccount());

  CHECK(rs.ToggleMask().ok);
  CHECK(rs.Role() == PlayerRole::Criminal && !rs.IsMaskVisible());

  // Atacar Civil gera bounty e revela no mapa
  CHECK(rs.OnAttackCivilian().ok);
  CHECK(rs.Bounty() == RoleSystem::kCivilianAttackBounty);
  CHECK(rs.IsRevealedOnMap());

  // Cruzar borda de Looty Bay conclui extracao e limpa Criminal -> Civilian
  CHECK(rs.CrossLootyBayBorder());
  CHECK(rs.Role() == PlayerRole::Civilian && rs.Bounty() == 0 &&
        !rs.IsRevealedOnMap());

  // Alistamento na Delegacia guarda itens pessoais e devolve ao encerrar turno
  PlayerInventoryState copInv;
  copInv.bag.TryAddItem(*jammer, 1);
  CHECK(rs.EnlistAsCop(copInv, db).ok);
  CHECK(rs.Role() == PlayerRole::Cop && rs.HasCopLockerBackup());
  CHECK(!LootyBaySim::HasItemInBag(copInv, "signal_jammer"));
  CHECK(!rs.OnAttackCivilian().ok); // Policial proibido de abater Civil!
  CHECK(rs.EndCopShift(copInv).ok);
  CHECK(rs.Role() == PlayerRole::Civilian &&
        LootyBaySim::HasItemInBag(copInv, "signal_jammer"));

  // Morte em Looty Bay: Civil preserva mochila; Criminal perde tudo
  int64_t testDirty = 9000;
  CHECK(!rs.OnDeathInLootyBay(copInv, testDirty));
  CHECK(testDirty == 9000 && !copInv.bag.Items().empty());
  rs.ToggleMask();
  CHECK(rs.OnDeathInLootyBay(copInv, testDirty));
  CHECK(testDirty == 0 && copInv.bag.Items().empty() &&
        rs.Role() == PlayerRole::Civilian);

  // RoleLock de esquadrao (ate 3 no mesmo papel)
  CHECK(RoleSystem::ValidateSquadRoleLock(
      {PlayerRole::Criminal, PlayerRole::Criminal, PlayerRole::Criminal}));
  CHECK(!RoleSystem::ValidateSquadRoleLock(
      {PlayerRole::Criminal, PlayerRole::Civilian}));
  CHECK(!RoleSystem::ValidateSquadRoleLock(
      {PlayerRole::Cop, PlayerRole::Cop, PlayerRole::Cop, PlayerRole::Cop}));

  // 7. M2: Loop Micro completo de Looty Bay (Banco, Grand Hotel + Jammer,
  // Bloqueio Policial nas Pontes, Fence no balcao, Smuggler e ATM)
  LootyBaySim sim;
  sim.Reset();
  SaveProfileV3 m2Prof;
  m2Prof.cleanCash = 10000;
  m2Prof.dirtyCash = 0;
  m2Prof.hasBankAccount = false;

  // Civil abre conta presencial no Looty Bay Bank e deposita dinheiro limpo
  rs.EnterLootyBay();
  CHECK(sim.OpenBankAccount(rs, m2Prof).ok);
  CHECK(m2Prof.hasBankAccount);
  CHECK(sim.DepositCleanCash(m2Prof, 6000).ok);
  CHECK(m2Prof.bankBalance == 6000 && m2Prof.cleanCash == 4000);
  CHECK(sim.WithdrawAtm(m2Prof, 1000).ok);
  CHECK(m2Prof.bankBalance == 5000 && m2Prof.cleanCash == 5000);

  // Veste mascara -> tenta Grand Hotel sem Jammer (deve bloquear)
  rs.ToggleMask();
  PlayerInventoryState heistInv;
  heistInv.bag.TryAddItem(*db.FindItem("lockpick_set"), 1);
  CHECK(!sim.ChannelHeistTarget(2, 5.0f, rs, heistInv, db, m2Prof.dirtyCash).ok);

  // Adiciona Signal Jammer -> assalta Grand Hotel -> Alerta Global + Bloqueio Pontes
  heistInv.bag.TryAddItem(*jammer, 1);
  CHECK(sim.ChannelHeistTarget(2, 5.0f, rs, heistInv, db, m2Prof.dirtyCash).ok);
  CHECK(sim.IsGlobalAlarmActive());
  CHECK(m2Prof.dirtyCash == 45000);

  float simDmg = 0.0f;
  std::vector<std::string> simEv;
  sim.Step(0.1f, {0, 0, 0}, rs, simDmg, simEv);
  CHECK(sim.AreBridgeRoadblocksActive());

  // Vende saque no Fence -> dinheiro surge fisicamente no balcao (nao direto na carteira)
  const int64_t dirtyBeforeFence = m2Prof.dirtyCash;
  CHECK(sim.SellBagToFence(0, heistInv, db).ok);
  CHECK(sim.Fences()[0].counterCash > 0);
  CHECK(m2Prof.dirtyCash == dirtyBeforeFence);
  CHECK(sim.CollectFenceCounterCash(0, m2Prof.dirtyCash).ok);
  CHECK(sim.Fences()[0].counterCash == 0 &&
        m2Prof.dirtyCash > dirtyBeforeFence);

  // Vende Cargo ao Smuggler e arromba ATM
  CHECK(sim.SellCargoToSmuggler(heistInv, db, m2Prof.dirtyCash).ok);
  CHECK(sim.HackAtm(0, rs, heistInv, m2Prof.dirtyCash).ok);

  // Extrai pela borda -> limpa status Criminal
  CHECK(rs.CrossLootyBayBorder());
  CHECK(rs.Role() == PlayerRole::Civilian);

  // 8. M3: Deserto Hexagonal (Settlement Title max 5, Plot, 5% Imposto, Van
  // Fisica com Alerta Global, 7 Bonus de Adjacencia, Breach Decoder Raids)
  OverworldGrid m3Grid;
  SaveProfileV3 m3Prof;
  m3Prof.cleanCash = 2500000;
  m3Prof.dirtyCash = 100000;

  // Compra Settlement Title em Rustvale (hexId 29 -> Tier I, $200.000)
  CHECK(DesertMacroSim::PurchaseSettlementTitle(29, m3Grid, m3Prof).ok);
  CHECK(m3Prof.ownedSettlements.size() == 1 && m3Prof.cleanCash == 2300000);

  // Aluga Plot #1 em hexId 29 ($100.000) -> deixa de ser Hobo!
  CHECK(m3Prof.IsHobo());
  CHECK(DesertMacroSim::RentPlot(29, 0, m3Grid, m3Prof).ok);
  CHECK(!m3Prof.IsHobo() && m3Prof.cleanCash == 2200000);

  // Constroi modulo na base
  CHECK(DesertMacroSim::BuildBaseModule(29, "laundering_desk", m3Grid, m3Prof).ok);
  CHECK(m3Prof.baseModules.size() == 1);

  // Lavagem na base (5% imposto vai para a Van de Impostos fisica)
  DesertMacroSim dsim;
  dsim.InitForSettlement(29, m3Grid, m3Prof);
  const int64_t vanBefore = dsim.GetTaxVanBalance(29);
  CHECK(dsim.LaunderAtBase(29, 20000, m3Grid, m3Prof).ok);
  CHECK(m3Prof.dirtyCash == 80000);
  CHECK(dsim.GetTaxVanBalance(29) == vanBefore + 1000); // 5% de 20.000 = 1.000

  // Coleta fisica na Van de Impostos (dispara Alerta Global + invasores + 30s)
  CHECK(dsim.StartTaxVanCollection(29, m3Grid, m3Prof).ok);
  CHECK(dsim.ActiveTaxVan().globalAlertActive && !dsim.Bots().empty());
  const int64_t cleanBeforeVan = m3Prof.cleanCash;
  CHECK(dsim.StepTaxVanCollection(30.5f, m3Grid, m3Prof).ok);
  CHECK(!dsim.ActiveTaxVan().collecting && m3Prof.cleanCash > cleanBeforeVan);

  // Verifica 7 bonus de adjacencia cumulativos (ex: Bunker -> +3 defesa)
  int bunkerHex = -1;
  for (const auto &s : m3Grid.Settlements()) {
    for (AdjacencyType at : s.adjacencyBonuses) {
      if (at == AdjacencyType::Bunker) {
        bunkerHex = s.hexId;
        break;
      }
    }
    if (bunkerHex >= 0)
      break;
  }
  CHECK(bunkerHex >= 0);
  CHECK(DesertMacroSim::ComputeAdjacencyModifiers(m3Grid, bunkerHex).bonusDefense >= 3);
  CHECK(DesertMacroSim::ComputeBaseDefense(1, m3Grid, bunkerHex) >= 8); // 3 + 2 + 3

  // Raid de base rival com Breach Decoders (Breaching = 5, 10s, Breached 180s)
  PlayerInventoryState raidInv;
  raidInv.bag.TryAddItem(*decoder, 1);
  CHECK(dsim.ChannelBreachDecoder(10.5f, raidInv).ok);
  CHECK(dsim.ActiveRivalBase().breached);
  const int64_t dirtyBeforeRaid = m3Prof.dirtyCash;
  CHECK(dsim.LootBreachedBase(m3Prof, raidInv, db).ok);
  CHECK(m3Prof.dirtyCash > dirtyBeforeRaid);

  // 9. M3: Nos de Suporte (HUB 15%, Cofre Dinheiro Vivo, Roleta, Sales Center
  // +10/+20/+30%, Federal Raid Wipe -> Jail Years permanentes)
  const int64_t cleanBeforeHub = m3Prof.cleanCash;
  CHECK(SupportNodesSim::LaunderAtHub(10000, m3Prof).ok);
  CHECK(m3Prof.cleanCash == cleanBeforeHub + 8500); // taxa 15% no HUB

  CHECK(SupportNodesSim::DepositHubCashSafe(5000, m3Prof).ok);
  CHECK(m3Prof.hubCashSafe == 5000);
  CHECK(SupportNodesSim::WithdrawHubCashSafe(2000, m3Prof).ok);
  CHECK(m3Prof.hubCashSafe == 3000);

  // Sales Center: Tier I rented plot -> +10% bonus!
  CHECK(SupportNodesSim::ComputeSalesCenterBonusPct(m3Grid, m3Prof) == 10);
  PlayerInventoryState salesInv;
  salesInv.bag.TryAddItem(*db.FindItem("gold_bar"), 1); // $12.000 base -> +10% = $13.200
  const int64_t dirtyBeforeSales = m3Prof.dirtyCash;
  CHECK(SupportNodesSim::SellLootAtSalesCenter(salesInv, db, m3Grid, m3Prof).ok);
  CHECK(m3Prof.dirtyCash == dirtyBeforeSales + 13200);
  CHECK(!SupportNodesSim::QueryInformants(m3Grid).empty());

  // Federal Raid (Wipe de 7 Dias): reseta bens/terrenos/banco e converte em jailYears permanentes
  const auto raidRep =
      SupportNodesSim::TriggerFederalRaid(m3Prof, raidInv, db, m3Grid);
  CHECK(raidRep.confiscatedWealth > 2000000);
  CHECK(raidRep.jailYearsAdded >= 10);
  CHECK(m3Prof.jailYears == raidRep.totalJailYears);
  CHECK(!m3Prof.unlockedTattoos.empty()); // Tatuagens permanentes desbloqueadas!
  CHECK(m3Prof.ownedSettlements.empty() && m3Prof.IsHobo() &&
        m3Prof.baseModules.empty() && m3Prof.bankBalance == 0 &&
        m3Prof.hubCashSafe == 0 && raidInv.bag.Items().empty());

  // 10. M5: AudioManager + audio_manifest.json (fallback silencioso seguro)
  // e Clustering Automatico do Mapa Tatico 2D
  AudioManager audioMgr;
  CHECK(audioMgr.Init(root, nullptr));
  CHECK(audioMgr.SlotCount() == 29);
  CHECK(audioMgr.HasSlot("music_looty_bay") &&
        audioMgr.HasSlot("sfx_federal_raid_wipe") &&
        audioMgr.HasSlot("ui_purchase"));
  CHECK(audioMgr.PlaySlot("sfx_mask_equip")); // fallback silencioso sem crash!
  CHECK(!audioMgr.PlaySlot("slot_inexistente"));
  audioMgr.SetBusVolume("master", 0.5f);
  audioMgr.SetBusVolume("sfx", 0.8f);
  CHECK(audioMgr.EffectiveVolume("sfx") > 0.39f &&
        audioMgr.EffectiveVolume("sfx") < 0.41f);
  audioMgr.SetZoneMusic(ZoneId::LootyBay, true);
  CHECK(audioMgr.ActiveMusicSlot() == "music_heist_alert");

  std::vector<MapPin> samplePins = {
      {"Alvo A", {100.0f, 100.0f}, MapPinCategory::HeistTarget, RED},
      {"Alvo B", {112.0f, 108.0f}, MapPinCategory::HeistTarget, RED},
      {"Banco", {105.0f, 102.0f}, MapPinCategory::Service, GREEN},
      {"Alvo C", {300.0f, 300.0f}, MapPinCategory::HeistTarget, RED},
  };
  const auto clusters = TacticalMapUi::ClusterPins(samplePins, 30.0f);
  CHECK(clusters.size() == 3); // A+B agrupados, Banco separado por categoria, C distante!

  // 11. M6: Auditoria Anti-Exploit (valores negativos, duplicacao, softlock Hobo,
  // burla de Criminal no Banco e limite de 5 Settlement Titles)
  SaveProfileV3 antiProf;
  antiProf.cleanCash = 0;
  antiProf.dirtyCash = 50000;
  antiProf.bankBalance = 0;
  antiProf.hasBankAccount = true;
  // Nao permite depositar dinheiro negativo nem dinheiro sujo diretamente
  CHECK(!sim.DepositCleanCash(antiProf, -1000).ok);
  CHECK(!sim.DepositCleanCash(antiProf, 5000).ok);
  CHECK(!sim.WithdrawBankCash(antiProf, -500).ok);
  CHECK(!SupportNodesSim::PlayRoulette(-100, true, antiProf).ok);
  CHECK(!SupportNodesSim::PlayRoulette(100, true, antiProf).ok);
  // Sem softlock de Hobo: Seda Basico Gratuito sempre disponivel por $0
  const auto bmCat = SupportNodesSim::BlackMarketCatalog();
  bool foundFreeCar = false;
  for (const auto &e : bmCat) {
    if (e.itemId == "free_sedan" && e.basePrice == 0) {
      foundFreeCar = true;
      PlayerInventoryState emptyInv;
      CHECK(SupportNodesSim::BuyBlackMarketItem(e, m3Grid, antiProf, emptyInv, db).ok);
    }
  }
  CHECK(foundFreeCar);
  // Limite estrito de 5 Settlement Titles
  SaveProfileV3 richProf;
  richProf.cleanCash = 50000000;
  OverworldGrid limitGrid;
  int bought = 0;
  for (int h = 1; h < 20; ++h) {
    if (DesertMacroSim::PurchaseSettlementTitle(h, limitGrid, richProf).ok)
      ++bought;
  }
  CHECK(bought == 5 && richProf.ownedSettlements.size() == 5);

  std::printf(g_failures == 0 ? "OK: rob_run M1..M6 release tests passaram\n"
                              : "%d falha(s)\n",
              g_failures);
  return g_failures == 0 ? 0 : 1;
}
