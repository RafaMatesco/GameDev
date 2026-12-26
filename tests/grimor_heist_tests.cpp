#include "data/game_database.h"
#include "inventory/inventory_system.h"
#include "magic/magic_system.h"
#include "net/game_session_net.h"
#include "progression/save_system.h"
#include "world/vespera_world.h"

#include <cmath>
#include <cstdio>
#include <filesystem>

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
    if (fs::exists(root / "assets" / "data" / "grimoires"))
      break;
    if (!root.has_parent_path())
      break;
    root = root.parent_path();
  }

  // 1. Carregamento data-driven dos 9 Grimórios (incluindo 3 Arcanos) e 5 Runas
  GameDatabase db;
  CHECK(db.LoadFromDirectory(root / "assets" / "data"));
  CHECK(db.Grimoires().size() == 9);
  CHECK(db.Runes().size() == 5);
  CHECK(db.FindGrimoire("grimoire_fire") != nullptr);
  CHECK(db.FindGrimoire("grimoire_wind") != nullptr);
  CHECK(db.FindGrimoire("grimoire_gravity") != nullptr);
  CHECK(db.FindGrimoire("grimoire_paint") != nullptr);
  CHECK(db.FindGrimoire("grimoire_water") != nullptr);
  CHECK(db.FindGrimoire("grimoire_spatial") != nullptr);
  CHECK(db.FindGrimoire("grimoire_chains") != nullptr);
  const GrimoireDef *dark = db.FindGrimoire("grimoire_darkness");
  CHECK(dark != nullptr && dark->isArcaneStage);
  const GrimoireDef *anti = db.FindGrimoire("grimoire_antimagic");
  CHECK(anti != nullptr && anti->seals == 5 && anti->isArcaneStage &&
        anti->maxMana == 0.0f && !anti->allowsManaSkin);

  // 2. Sistema de Magia + Anulação de Anti-Magia
  MagicSystem magic;
  magic.Init(db);
  PlayerMagicState state{};

  // Equipa Grimório de Anti-Magia (índice onde id == grimoire_antimagic)
  int antiIdx = 0;
  for (size_t i = 0; i < db.Grimoires().size(); ++i) {
    if (db.Grimoires()[i].id == "grimoire_antimagic")
      antiIdx = static_cast<int>(i);
  }
  magic.EquipGrimoire(state, antiIdx);
  CHECK(state.maxMana == 0.0f);
  magic.ToggleManaSkin(state);
  CHECK(!state.manaSkinActive); // Anti-Magia não permite Mana Skin!

  // Spawna projétil inimigo próximo ao jogador e corta com Anti-Magia
  magic.SpawnEnemySpell({0, 1.5f, 2.0f}, {0, 0, -1}, RED, 15.0f);
  CHECK(magic.ActiveMagicCount() == 1);
  MagicStepReport rep{};
  CHECK(magic.CastPlayerSlot(state, 0, {0, 1.5f, 0.0f}, {0, 0, 1}, {0, 0, 0},
                             rep));
  CHECK(rep.nullifiedCount == 1); // Projétil inimigo anulado no ar!

  // 3. Inventário multi-célula 6x8 + Transferência Rápida + Bolso Selado + Morte
  PlayerInventoryState inv;
  const ItemDef *canister = db.FindItem("mana_canister"); // 2x2
  const ItemDef *page = db.FindItem("forbidden_page");    // 2x2
  const ItemDef *ring = db.FindItem("runic_ring");        // 1x1
  CHECK(canister && page && ring);

  CHECK(inv.bag.TryAddItem(*canister, 1));
  CHECK(inv.bag.TryAddItem(*ring, 2));
  CHECK(inv.sealedPouch.TryAddItem(*page, 1));
  CHECK(!inv.sealedPouch.TryAddItem(*ring, 1)); // Bolso Selado 2x2 já cheio!

  CHECK(inv.QuickTransfer(inv.bag, 0, inv.vehicleCargo, db));
  CHECK(inv.vehicleCargo.Items().size() == 1);
  CHECK(inv.TakeAll(inv.vehicleCargo, inv.bag, db) == 1);

  inv.OnDeathClearVulnerable();
  CHECK(inv.bag.Items().empty());
  CHECK(inv.sealedPouch.Items().size() == 1); // Bolso Selado intacto!
  CHECK(!inv.equipment.boundGrimoireId.empty()); // Grimório vinculado intacto!

  // 4. Marco 2: Spatial Blink + Mana Method (rune_efficient)
  int spatialIdx = 0;
  for (size_t i = 0; i < db.Grimoires().size(); ++i) {
    if (db.Grimoires()[i].id == "grimoire_spatial")
      spatialIdx = static_cast<int>(i);
  }
  magic.EquipGrimoire(state, spatialIdx);
  state.slotRunes[3] = "rune_efficient"; // -25% custo de mana (20 -> 15)
  const float manaBefore = state.mana;
  MagicStepReport blinkRep{};
  CHECK(magic.CastPlayerSlot(state, 3, {0, 1.5f, 0}, {0, 0, 1}, {0, 0, 0},
                             blinkRep));
  CHECK(blinkRep.spatialTeleported && blinkRep.teleportTarget.z > 8.0f);
  CHECK(std::fabs((manaBefore - state.mana) - 15.0f) < 0.05f);

  // 5. Marco 2: Progressão Estágios 9->0 + Save/Load atômico (save.json)
  PersistentProfile prof;
  CHECK(prof.magicStage == 9);
  CHECK(prof.AddEssence(400) == 1);
  CHECK(prof.magicStage == 8);
  prof.bankEther = 5500;
  prof.boundGrimoireId = "grimoire_spatial";
  prof.slotRunes[0] = "rune_homing";
  prof.cloakStyleIdx = 2;

  const fs::path tmpSave = fs::temp_directory_path() / "grimor_m2_save.json";
  CHECK(prof.Save(tmpSave, inv));

  PersistentProfile loaded;
  PlayerInventoryState invLoaded;
  CHECK(loaded.Load(tmpSave, invLoaded, db));
  CHECK(loaded.magicStage == 8 && loaded.bankEther == 5500);
  CHECK(loaded.boundGrimoireId == "grimoire_spatial");
  CHECK(loaded.slotRunes[0] == "rune_homing");
  CHECK(loaded.cloakStyleIdx == 2);
  CHECK(invLoaded.sealedPouch.Items().size() == 1);
  std::error_code ec;
  fs::remove(tmpSave, ec);

  // 6. Marco 2: Claustro de Contenção (Selo Grau II -> 4 runas necessárias)
  VesperaWorld world;
  engine::Scene scene;
  engine::Entity pEnt{};
  world.BuildContainmentCloister(scene, pEnt, 2);
  CHECK(world.ActiveZone() == WorldZone::ContainmentCloister);
  CHECK(world.Cloister().sealGrade == 2 &&
        world.Cloister().runesRequired == 4 &&
        world.Cloister().fragments.size() == 5);

  // 7. Marco 3: Mana Zone, Esconderijo, Patentes da Ordem e Multiplayer UDP Loopback
  MagicStepReport mzRep{};
  CHECK(magic.ActivateManaZone(state, {0, 0, 0}, mzRep));
  CHECK(state.manaZoneActive && state.manaZoneTimer > 0.0f);

  world.BuildHideout(scene, pEnt, 3);
  CHECK(world.ActiveZone() == WorldZone::Hideout &&
        world.Hideout().defensiveTraps.size() == 3);

  CHECK(prof.AddInquisitorXp(350) == 1);
  CHECK(std::string(prof.InquisitorRankName()) == "Sentinela");

  GameSessionNet hostNet, clientNet;
  CHECK(hostNet.StartHost(0));
  const uint16_t netPort = hostNet.LocalPort();
  CHECK(clientNet.JoinHost("127.0.0.1", netPort));

  std::vector<ChatMessage> hostChat, clientChat;
  clientNet.SendChat("Aliado", "Iniciando assalto!");
  for (int i = 0; i < 6; ++i) {
    clientNet.Tick(0.05f, "Aliado", {3, 0, -5}, 90.0f, 90.0f, 100.0f,
                   PlayerRole::Outlaw, MagicAttribute::Wind, false, clientChat);
    hostNet.Tick(0.05f, "Lider", {0, 0, 0}, 0.0f, 100.0f, 100.0f,
                 PlayerRole::Outlaw, MagicAttribute::Fire, true, hostChat);
  }
  CHECK(hostNet.RemotePlayers().size() == 1);
  CHECK(hostNet.BuildSquadList("Lider", 100, 100).size() == 2);
  CHECK(!hostChat.empty());
  clientNet.Stop();
  hostNet.Stop();

  // 8. Marco 4: Eclipse do Conselho (converte estoque físico em Essência,
  // preservando Grimório, Estágio, Banco e Bolso Selado)
  inv.bag.TryAddItem(*canister, 1);
  inv.markedEther = 2000;
  const int prevStage = prof.magicStage;
  const int eclipseBonus = prof.TriggerCouncilEclipse(inv, db);
  CHECK(eclipseBonus >= 150 && prof.eclipseCount == 1);
  CHECK(inv.bag.Items().empty() && inv.markedEther == 0);
  CHECK(prof.magicStage <= prevStage); // Estágio preservado ou evoluído!
  CHECK(inv.sealedPouch.Items().size() == 1); // Bolso Selado intacto!
  CHECK(prof.bankEther == 5500);              // Banco intacto!

  std::printf(g_failures == 0 ? "OK: grimor_heist_tests passaram\n"
                              : "%d falha(s)\n",
              g_failures);
  return g_failures == 0 ? 0 : 1;
}
