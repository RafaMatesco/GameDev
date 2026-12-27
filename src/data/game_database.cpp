#include "game_database.h"

#include "engine/platform/file_io.h"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace fs = std::filesystem;

namespace grimor {

namespace {

MagicAttribute ParseAttribute(const std::string &s) {
  if (s == "Fire") return MagicAttribute::Fire;
  if (s == "Wind") return MagicAttribute::Wind;
  if (s == "Gravity") return MagicAttribute::Gravity;
  if (s == "AntiMagic") return MagicAttribute::AntiMagic;
  if (s == "Water") return MagicAttribute::Water;
  if (s == "Paint") return MagicAttribute::Paint;
  if (s == "Spatial") return MagicAttribute::Spatial;
  if (s == "Darkness") return MagicAttribute::Darkness;
  if (s == "Chains") return MagicAttribute::Chains;
  if (s == "Light") return MagicAttribute::Light;
  return MagicAttribute::Fire;
}

SpellForm ParseForm(const std::string &s) {
  if (s == "Attack") return SpellForm::Attack;
  if (s == "Creation") return SpellForm::Creation;
  if (s == "Trap") return SpellForm::Trap;
  if (s == "Reinforcement") return SpellForm::Reinforcement;
  if (s == "SealingSupport") return SpellForm::SealingSupport;
  return SpellForm::Attack;
}

Color ParseColor(const nlohmann::json &j, Color fallback) {
  if (!j.is_array() || j.size() < 4)
    return fallback;
  return Color{
      static_cast<unsigned char>(std::clamp(j[0].get<int>(), 0, 255)),
      static_cast<unsigned char>(std::clamp(j[1].get<int>(), 0, 255)),
      static_cast<unsigned char>(std::clamp(j[2].get<int>(), 0, 255)),
      static_cast<unsigned char>(std::clamp(j[3].get<int>(), 0, 255)),
  };
}

} // namespace

void GameDatabase::PopulateBuiltinItems() {
  items_.clear();
  itemIdx_.clear();
  auto add = [&](ItemDef def) {
    itemIdx_[def.id] = items_.size();
    items_.push_back(std::move(def));
  };

  // Itens oficiais ROB RUN (Crime/Heist Moderno)
  add({"pistol_9mm", "Pistola 9mm Tatica", ItemRarity::Uncommon, 2, 1, 2500,
       false, false, {145, 160, 185, 255}});
  add({"smg_compact", "Submetralhadora Compacta", ItemRarity::Rare, 3, 2, 8500,
       false, false, {75, 165, 245, 255}});
  add({"lockpick_set", "Kit Lockpick", ItemRarity::Common, 1, 1, 600,
       false, true, {210, 185, 110, 255}});
  add({"signal_jammer", "Signal Jammer", ItemRarity::Epic, 2, 2, 25000,
       false, true, {190, 95, 255, 255}});
  add({"breach_decoder", "Breach Decoder", ItemRarity::Abyssal, 2, 2, 200000,
       false, true, {235, 65, 85, 255}});
  add({"cargo_crate", "Caixa de Contrabando", ItemRarity::Epic, 2, 2, 18000,
       true, false, {245, 165, 65, 255}});
  add({"gold_bar", "Barra de Ouro", ItemRarity::Rare, 2, 1, 12000,
       false, false, {250, 210, 75, 255}});
  add({"stolen_watch", "Relogio de Luxo", ItemRarity::Uncommon, 1, 1, 3500,
       false, false, {80, 225, 165, 255}});
  add({"medkit_tactical", "Kit Medico Tatico", ItemRarity::Common, 1, 1, 800,
       false, true, {235, 95, 105, 255}});
  add({"ski_mask", "Mascara Tatica", ItemRarity::Common, 1, 1, 500,
       false, false, {120, 130, 150, 255}});
}

bool GameDatabase::LoadFromDirectory(const fs::path &dataRoot) {
  grimoires_.clear();
  grimoireIdx_.clear();
  spells_.clear();
  runes_.clear();
  runeIdx_.clear();
  PopulateBuiltinItems();

  std::error_code ec;
  const fs::path spellsDir = dataRoot / "spells";
  if (fs::is_directory(spellsDir, ec)) {
    for (const auto &entry : fs::directory_iterator(spellsDir, ec)) {
      if (!entry.is_regular_file(ec) || entry.path().extension() != ".json")
        continue;
      std::string text;
      if (!engine::ReadFileToString(entry.path(), text))
        continue;
      nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
      if (j.is_discarded() || !j.contains("spells") || !j["spells"].is_array())
        continue;
      for (const auto &sj : j["spells"]) {
        if (!sj.is_object() || !sj.contains("id"))
          continue;
        SpellDef sd;
        sd.id = sj.value("id", "");
        sd.displayName = sj.value("displayName", sd.id);
        sd.attribute = ParseAttribute(sj.value("attribute", "Fire"));
        sd.form = ParseForm(sj.value("form", "Attack"));
        sd.manaCost = sj.value("manaCost", 10.0f);
        sd.cooldownSec = sj.value("cooldownSec", 0.5f);
        sd.speed = sj.value("speed", 30.0f);
        sd.range = sj.value("range", 40.0f);
        sd.radius = sj.value("radius", 0.5f);
        sd.damage = sj.value("damage", 20.0f);
        sd.durationSec = sj.value("durationSec", 2.0f);
        sd.nullifiable = sj.value("nullifiable", true);
        sd.antiMagicNullifier = sj.value("antiMagicNullifier", false);
        if (sj.contains("emissiveColor"))
          sd.emissiveColor = ParseColor(sj["emissiveColor"], sd.emissiveColor);
        if (!sd.id.empty())
          spells_[sd.id] = std::move(sd);
      }
    }
  }

  const fs::path grimDir = dataRoot / "grimoires";
  if (fs::is_directory(grimDir, ec)) {
    std::vector<fs::path> files;
    for (const auto &entry : fs::directory_iterator(grimDir, ec)) {
      if (entry.is_regular_file(ec) && entry.path().extension() == ".json")
        files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    for (const auto &fp : files) {
      std::string text;
      if (!engine::ReadFileToString(fp, text))
        continue;
      nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
      if (j.is_discarded() || !j.is_object() || !j.contains("id"))
        continue;
      GrimoireDef gd;
      gd.id = j.value("id", "");
      gd.displayName = j.value("displayName", gd.id);
      gd.attribute = ParseAttribute(j.value("attribute", "Fire"));
      gd.seals = j.value("seals", 3);
      gd.isArcaneStage = j.value("isArcaneStage", false);
      gd.soulbound = j.value("soulbound", true);
      gd.maxMana = j.value("maxMana", 100.0f);
      gd.allowsManaSkin = j.value("allowsManaSkin", true);
      if (j.contains("emissiveColor"))
        gd.emissiveColor = ParseColor(j["emissiveColor"], gd.emissiveColor);
      if (j.contains("pages") && j["pages"].is_array()) {
        for (size_t i = 0; i < std::min<size_t>(4, j["pages"].size()); ++i) {
          if (j["pages"][i].is_string())
            gd.pages[i] = j["pages"][i].get<std::string>();
        }
      }
      if (!gd.id.empty()) {
        grimoireIdx_[gd.id] = grimoires_.size();
        grimoires_.push_back(std::move(gd));
      }
    }
  }

  const fs::path runesDir = dataRoot / "runes";
  if (fs::is_directory(runesDir, ec)) {
    for (const auto &entry : fs::directory_iterator(runesDir, ec)) {
      if (!entry.is_regular_file(ec) || entry.path().extension() != ".json")
        continue;
      std::string text;
      if (!engine::ReadFileToString(entry.path(), text))
        continue;
      nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
      if (j.is_discarded() || !j.contains("runes") || !j["runes"].is_array())
        continue;
      for (const auto &rj : j["runes"]) {
        if (!rj.is_object() || !rj.contains("id"))
          continue;
        ManaMethodRuneDef rd;
        rd.id = rj.value("id", "");
        rd.displayName = rj.value("displayName", rd.id);
        rd.description = rj.value("description", "");
        rd.manaMult = rj.value("manaMult", 1.0f);
        rd.radiusMult = rj.value("radiusMult", 1.0f);
        rd.damageMult = rj.value("damageMult", 1.0f);
        rd.homing = rj.value("homing", false);
        rd.pierce = rj.value("pierce", false);
        rd.delayed = rj.value("delayed", false);
        if (!rd.id.empty()) {
          runeIdx_[rd.id] = runes_.size();
          runes_.push_back(std::move(rd));
        }
      }
    }
  }

  return !items_.empty();
}

const ManaMethodRuneDef *GameDatabase::FindRune(const std::string &id) const {
  auto it = runeIdx_.find(id);
  return (it != runeIdx_.end()) ? &runes_[it->second] : nullptr;
}

const GrimoireDef *GameDatabase::FindGrimoire(const std::string &id) const {
  auto it = grimoireIdx_.find(id);
  return (it != grimoireIdx_.end()) ? &grimoires_[it->second] : nullptr;
}

const SpellDef *GameDatabase::FindSpell(const std::string &id) const {
  auto it = spells_.find(id);
  return (it != spells_.end()) ? &it->second : nullptr;
}

const ItemDef *GameDatabase::FindItem(const std::string &id) const {
  auto it = itemIdx_.find(id);
  return (it != itemIdx_.end()) ? &items_[it->second] : nullptr;
}

} // namespace grimor
