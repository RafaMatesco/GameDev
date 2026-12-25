#include "data/game_database.h"
#include "inventory/inventory_system.h"
#include "magic/magic_system.h"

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

  // 1. Carregamento data-driven dos 4 Grimórios e 16 Feitiços do Marco 1
  GameDatabase db;
  CHECK(db.LoadFromDirectory(root / "assets" / "data"));
  CHECK(db.Grimoires().size() == 4);
  CHECK(db.FindGrimoire("grimoire_fire") != nullptr);
  CHECK(db.FindGrimoire("grimoire_wind") != nullptr);
  CHECK(db.FindGrimoire("grimoire_gravity") != nullptr);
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

  std::printf(g_failures == 0 ? "OK: grimor_heist_tests passaram\n"
                              : "%d falha(s)\n",
              g_failures);
  return g_failures == 0 ? 0 : 1;
}
