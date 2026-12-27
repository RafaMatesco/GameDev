#include "save_system.h"

#include "engine/platform/file_io.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <ctime>

namespace grimor {

namespace {

nlohmann::json SerializeGrid(const GridInventory &grid) {
  nlohmann::json arr = nlohmann::json::array();
  for (const auto &it : grid.Items()) {
    arr.push_back({
        {"id", it.itemId},
        {"x", it.x},
        {"y", it.y},
        {"w", it.w},
        {"h", it.h},
        {"count", it.count},
    });
  }
  return arr;
}

void DeserializeGrid(const nlohmann::json &j, const char *key,
                     GridInventory &grid, const GameDatabase &db) {
  grid.Clear();
  if (!j.contains(key) || !j[key].is_array())
    return;
  for (const auto &itemJ : j[key]) {
    if (!itemJ.is_object())
      continue;
    const std::string id = itemJ.value("id", "");
    const int x = itemJ.value("x", -1);
    const int y = itemJ.value("y", -1);
    const int count = std::max(1, itemJ.value("count", 1));
    const ItemDef *def = db.FindItem(id);
    if (!def)
      continue;
    if (x >= 0 && y >= 0) {
      if (!grid.TryPlaceExact(x, y, *def, count)) {
        grid.TryAddItem(*def, count);
      }
    } else {
      grid.TryAddItem(*def, count);
    }
  }
}

} // namespace

bool SaveProfileV3::Save(const std::filesystem::path &path,
                         const PlayerInventoryState &inv) const {
  nlohmann::json j;
  j["version"] = kSchemaVersion;
  j["dirtyCash"] = std::max<int64_t>(0, dirtyCash);
  j["cleanCash"] = std::max<int64_t>(0, cleanCash);
  j["bankBalance"] = std::max<int64_t>(0, bankBalance);
  j["hubCashSafe"] = std::max<int64_t>(0, hubCashSafe);
  j["hasBankAccount"] = hasBankAccount;
  j["jailYears"] = std::max(0, jailYears);
  j["unlockedTattoos"] = unlockedTattoos;

  nlohmann::json ownedArr = nlohmann::json::array();
  for (size_t i = 0; i < ownedSettlements.size() &&
                     static_cast<int>(i) < kMaxOwnedSettlements;
       ++i) {
    const int h = ownedSettlements[i];
    if (h >= 0 && h < 70)
      ownedArr.push_back(h);
  }
  j["ownedSettlements"] = std::move(ownedArr);

  j["rentedPlot"] = {
      {"hexId", rentedPlot.hexId},
      {"plotIndex", rentedPlot.plotIndex},
  };

  nlohmann::json modArr = nlohmann::json::array();
  for (const auto &m : baseModules) {
    modArr.push_back({
        {"hexId", m.hexId},
        {"moduleType", m.moduleType},
        {"level", m.level},
        {"posX", m.posX},
        {"posZ", m.posZ},
    });
  }
  j["baseModules"] = std::move(modArr);

  const int64_t deadline =
      (wipeDeadline > 0) ? wipeDeadline
                         : (static_cast<int64_t>(std::time(nullptr)) +
                            kDefaultWipeDurationSec);
  j["wipeDeadline"] = deadline;
  j["activeZone"] = static_cast<int>(activeZone);
  j["activeHexId"] = activeHexId;
  j["tutorialCompleted"] = tutorialCompleted;

  j["inventory"] = {
      {"bag", SerializeGrid(inv.bag)},
      {"vehicleTrunk", SerializeGrid(inv.vehicleTrunk)},
      {"vehicleCargo", SerializeGrid(inv.vehicleCargo)},
      {"nightstandSafe", SerializeGrid(inv.nightstandSafe)},
      {"equipment",
       {
           {"maskId", inv.equipment.maskId},
           {"primaryWeapon", inv.equipment.primaryWeapon},
           {"armorVest", inv.equipment.armorVest},
           {"backpack", inv.equipment.backpack},
       }},
  };

  return engine::WriteFileAtomic(path, j.dump(2));
}

bool SaveProfileV3::Load(const std::filesystem::path &path,
                         PlayerInventoryState &inv, const GameDatabase &db) {
  std::string text;
  if (!engine::ReadFileToString(path, text))
    return false;
  nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
  if (j.is_discarded() || !j.is_object())
    return false;
  if (j.value("version", 0) != kSchemaVersion)
    return false;

  dirtyCash = std::max<int64_t>(0, j.value("dirtyCash", int64_t{0}));
  cleanCash = std::max<int64_t>(0, j.value("cleanCash", int64_t{15000}));
  bankBalance = std::max<int64_t>(0, j.value("bankBalance", int64_t{0}));
  hubCashSafe = std::max<int64_t>(0, j.value("hubCashSafe", int64_t{0}));
  hasBankAccount = j.value("hasBankAccount", false);
  jailYears = std::max(0, j.value("jailYears", 0));
  unlockedTattoos.clear();
  if (j.contains("unlockedTattoos") && j["unlockedTattoos"].is_array()) {
    for (const auto &tv : j["unlockedTattoos"]) {
      if (tv.is_string())
        unlockedTattoos.push_back(tv.get<std::string>());
    }
  }

  ownedSettlements.clear();
  if (j.contains("ownedSettlements") && j["ownedSettlements"].is_array()) {
    for (const auto &v : j["ownedSettlements"]) {
      if (!v.is_number_integer())
        continue;
      const int h = v.get<int>();
      if (h >= 0 && h < 70 &&
          std::find(ownedSettlements.begin(), ownedSettlements.end(), h) ==
              ownedSettlements.end() &&
          static_cast<int>(ownedSettlements.size()) < kMaxOwnedSettlements) {
        ownedSettlements.push_back(h);
      }
    }
  }

  rentedPlot = RentedPlotRef{};
  if (j.contains("rentedPlot") && j["rentedPlot"].is_object()) {
    const int hx = j["rentedPlot"].value("hexId", -1);
    const int pi = j["rentedPlot"].value("plotIndex", -1);
    if (hx >= 0 && hx < 70 && pi >= 0 && pi < 4) {
      rentedPlot.hexId = hx;
      rentedPlot.plotIndex = pi;
    }
  }

  baseModules.clear();
  if (j.contains("baseModules") && j["baseModules"].is_array()) {
    for (const auto &mj : j["baseModules"]) {
      if (!mj.is_object())
        continue;
      BaseModuleRecord rec;
      rec.hexId = mj.value("hexId", -1);
      rec.moduleType = mj.value("moduleType", "");
      rec.level = std::max(1, mj.value("level", 1));
      rec.posX = mj.value("posX", 0.0f);
      rec.posZ = mj.value("posZ", 0.0f);
      if (rec.hexId >= 0 && rec.hexId < 70 && !rec.moduleType.empty()) {
        baseModules.push_back(std::move(rec));
      }
    }
  }

  wipeDeadline = j.value("wipeDeadline", int64_t{0});
  if (wipeDeadline <= 0) {
    wipeDeadline =
        static_cast<int64_t>(std::time(nullptr)) + kDefaultWipeDurationSec;
  }

  const int zRaw = j.value("activeZone", 0);
  if (zRaw >= 0 && zRaw <= static_cast<int>(ZoneId::SalesCenter)) {
    activeZone = static_cast<ZoneId>(zRaw);
  } else {
    activeZone = ZoneId::Overworld;
  }
  activeHexId = j.value("activeHexId", -1);
  tutorialCompleted = j.value("tutorialCompleted", false);

  if (j.contains("inventory") && j["inventory"].is_object()) {
    const auto &invJ = j["inventory"];
    DeserializeGrid(invJ, "bag", inv.bag, db);
    DeserializeGrid(invJ, "vehicleTrunk", inv.vehicleTrunk, db);
    DeserializeGrid(invJ, "vehicleCargo", inv.vehicleCargo, db);
    DeserializeGrid(invJ, "nightstandSafe", inv.nightstandSafe, db);
    if (invJ.contains("equipment") && invJ["equipment"].is_object()) {
      const auto &eq = invJ["equipment"];
      inv.equipment.maskId = eq.value("maskId", std::string("ski_mask"));
      inv.equipment.primaryWeapon =
          eq.value("primaryWeapon", std::string("pistol_9mm"));
      inv.equipment.armorVest = eq.value("armorVest", std::string("Colete Leve"));
      inv.equipment.backpack =
          eq.value("backpack", std::string("Mochila Tatica"));
    }
  }

  return true;
}

} // namespace grimor
