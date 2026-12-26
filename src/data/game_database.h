#pragma once

#include "grimoire_types.h"

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace grimor {

class GameDatabase {
public:
  bool LoadFromDirectory(const std::filesystem::path &dataRoot);

  const GrimoireDef *FindGrimoire(const std::string &id) const;
  const SpellDef *FindSpell(const std::string &id) const;
  const ManaMethodRuneDef *FindRune(const std::string &id) const;
  const ItemDef *FindItem(const std::string &id) const;

  const std::vector<GrimoireDef> &Grimoires() const { return grimoires_; }
  const std::vector<ManaMethodRuneDef> &Runes() const { return runes_; }
  const std::vector<ItemDef> &Items() const { return items_; }

private:
  void PopulateBuiltinItems();

  std::vector<GrimoireDef> grimoires_;
  std::unordered_map<std::string, size_t> grimoireIdx_;
  std::unordered_map<std::string, SpellDef> spells_;
  std::vector<ManaMethodRuneDef> runes_;
  std::unordered_map<std::string, size_t> runeIdx_;
  std::vector<ItemDef> items_;
  std::unordered_map<std::string, size_t> itemIdx_;
};

} // namespace grimor
