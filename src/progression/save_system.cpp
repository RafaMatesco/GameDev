#include "save_system.h"

#include "engine/platform/file_io.h"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace grimor {

int PersistentProfile::AddEssence(int amount) {
  if (amount <= 0)
    return 0;
  essenceXp += amount;
  int levels = 0;
  while (magicStage > 0 && essenceXp >= EssenceForNextStage()) {
    essenceXp -= EssenceForNextStage();
    --magicStage;
    ++levels;
  }
  return levels;
}

int PersistentProfile::AddInquisitorXp(int amount) {
  if (amount <= 0)
    return 0;
  inquisitorXp += amount;
  int promos = 0;
  while (inquisitorRank < 3 && inquisitorXp >= 300 * (inquisitorRank + 1)) {
    inquisitorXp -= 300 * (inquisitorRank + 1);
    ++inquisitorRank;
    ++promos;
  }
  return promos;
}

int PersistentProfile::TriggerCouncilEclipse(PlayerInventoryState &inv,
                                             const GameDatabase &db) {
  const int physicalValue = inv.bag.TotalValue(db) +
                            inv.vehicleTrunk.TotalValue(db) +
                            inv.vehicleCargo.TotalValue(db) + inv.markedEther +
                            hideoutTrapsPlaced * 250;
  const int bonusEssence = std::max(150, physicalValue / 5);
  inv.bag.Clear();
  inv.vehicleTrunk.Clear();
  inv.vehicleCargo.Clear();
  inv.markedEther = 0;
  hideoutTrapsPlaced = 0;
  ++eclipseCount;
  AddEssence(bonusEssence);
  inv.magicStage = magicStage;
  inv.essenceXp = essenceXp;
  return bonusEssence;
}

bool PersistentProfile::Save(const std::filesystem::path &path,
                             const PlayerInventoryState &inv) const {
  nlohmann::json j;
  j["version"] = 2;
  j["magicStage"] = magicStage;
  j["essenceXp"] = essenceXp;
  j["purifiedEther"] = inv.purifiedEther;
  j["bankEther"] = bankEther;
  j["boundGrimoireId"] = boundGrimoireId;
  j["cloakStyleIdx"] = cloakStyleIdx;
  j["auraStyleIdx"] = auraStyleIdx;
  j["sealedBreaksCompleted"] = sealedBreaksCompleted;
  j["inquisitorRank"] = inquisitorRank;
  j["inquisitorXp"] = inquisitorXp;
  j["hideoutTrapsPlaced"] = hideoutTrapsPlaced;
  j["eclipseCount"] = eclipseCount;
  j["slotRunes"] = nlohmann::json::array(
      {slotRunes[0], slotRunes[1], slotRunes[2], slotRunes[3]});

  nlohmann::json pouch = nlohmann::json::array();
  for (const auto &it : inv.sealedPouch.Items()) {
    pouch.push_back({{"id", it.itemId}, {"count", it.count}});
  }
  j["sealedPouch"] = std::move(pouch);

  return engine::WriteFileAtomic(path, j.dump(2));
}

bool PersistentProfile::Load(const std::filesystem::path &path,
                             PlayerInventoryState &inv,
                             const GameDatabase &db) {
  std::string text;
  if (!engine::ReadFileToString(path, text))
    return false;
  nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
  if (j.is_discarded() || !j.is_object())
    return false;

  magicStage = std::clamp(j.value("magicStage", 9), 0, 9);
  essenceXp = std::max(0, j.value("essenceXp", 0));
  purifiedEther = std::max(0, j.value("purifiedEther", 12500));
  bankEther = std::max(0, j.value("bankEther", 0));
  boundGrimoireId = j.value("boundGrimoireId", std::string("grimoire_fire"));
  cloakStyleIdx = std::clamp(j.value("cloakStyleIdx", 0), 0, 4);
  auraStyleIdx = std::clamp(j.value("auraStyleIdx", 0), 0, 4);
  sealedBreaksCompleted = std::max(0, j.value("sealedBreaksCompleted", 0));
  inquisitorRank = std::clamp(j.value("inquisitorRank", 0), 0, 3);
  inquisitorXp = std::max(0, j.value("inquisitorXp", 0));
  hideoutTrapsPlaced = std::max(0, j.value("hideoutTrapsPlaced", 0));
  eclipseCount = std::max(0, j.value("eclipseCount", 0));

  inv.purifiedEther = purifiedEther;
  inv.magicStage = magicStage;
  inv.essenceXp = essenceXp;
  inv.equipment.boundGrimoireId = boundGrimoireId;

  if (j.contains("slotRunes") && j["slotRunes"].is_array()) {
    for (size_t i = 0; i < std::min<size_t>(4, j["slotRunes"].size()); ++i) {
      if (j["slotRunes"][i].is_string())
        slotRunes[i] = j["slotRunes"][i].get<std::string>();
    }
  }

  if (j.contains("sealedPouch") && j["sealedPouch"].is_array()) {
    inv.sealedPouch.Clear();
    for (const auto &pj : j["sealedPouch"]) {
      if (!pj.is_object())
        continue;
      const std::string id = pj.value("id", "");
      const int cnt = pj.value("count", 1);
      if (const ItemDef *def = db.FindItem(id)) {
        inv.sealedPouch.TryAddItem(*def, cnt);
      }
    }
  }
  return true;
}

} // namespace grimor
