#pragma once

#include "raylib.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace grimor {

enum class MagicAttribute : uint8_t {
  Fire = 0,
  Wind,
  Gravity,
  AntiMagic,
  Water,
  Paint,
  Spatial,
  Darkness,
  Chains,
  Light
};

enum class SpellForm : uint8_t {
  Attack = 0,
  Creation,
  Trap,
  Reinforcement,
  SealingSupport
};

enum class ItemRarity : uint8_t {
  Common = 0,
  Uncommon,
  Rare,
  Epic,
  Abyssal
};

struct SpellDef {
  std::string id;
  std::string displayName;
  MagicAttribute attribute = MagicAttribute::Fire;
  SpellForm form = SpellForm::Attack;
  float manaCost = 10.0f;
  float cooldownSec = 0.5f;
  float speed = 30.0f;
  float range = 40.0f;
  float radius = 0.5f;
  float damage = 20.0f;
  float durationSec = 2.0f;
  bool nullifiable = true;
  bool antiMagicNullifier = false;
  Color emissiveColor{255, 120, 40, 255};
};

struct GrimoireDef {
  std::string id;
  std::string displayName;
  MagicAttribute attribute = MagicAttribute::Fire;
  int seals = 3; // 3 = Padrão, 4 = Raro, 5 = Corrompido/Anomalia
  bool isArcaneStage = false;
  bool soulbound = true;
  float maxMana = 100.0f;
  bool allowsManaSkin = true;
  Color emissiveColor{255, 120, 40, 255};
  std::array<std::string, 4> pages{}; // Slots 1..4 da hotbar
};

struct ManaMethodRuneDef {
  std::string id;
  std::string displayName;
  std::string description;
  float manaMult = 1.0f;
  float radiusMult = 1.0f;
  float damageMult = 1.0f;
  bool homing = false;
  bool pierce = false;
  bool delayed = false;
};

struct ItemDef {
  std::string id;
  std::string displayName;
  ItemRarity rarity = ItemRarity::Common;
  int gridW = 1;
  int gridH = 1;
  int valueEther = 100;
  bool isCargo = false; // Cilindros de Mana Bruta (vão na aba CARGA do veículo)
  bool isConsumable = false;
  Color accentColor{140, 150, 170, 255};
};

inline const char *AttributeName(MagicAttribute a) {
  switch (a) {
  case MagicAttribute::Fire: return "Fogo";
  case MagicAttribute::Wind: return "Vento";
  case MagicAttribute::Gravity: return "Gravidade";
  case MagicAttribute::AntiMagic: return "Anti-Magia";
  case MagicAttribute::Water: return "Água";
  case MagicAttribute::Paint: return "Pintura";
  case MagicAttribute::Spatial: return "Espacial";
  case MagicAttribute::Darkness: return "Escuridão";
  case MagicAttribute::Chains: return "Correntes";
  case MagicAttribute::Light: return "Luz";
  }
  return "Desconhecido";
}

inline const char *FormName(SpellForm f) {
  switch (f) {
  case SpellForm::Attack: return "Ataque";
  case SpellForm::Creation: return "Criação";
  case SpellForm::Trap: return "Armadilha";
  case SpellForm::Reinforcement: return "Reforço";
  case SpellForm::SealingSupport: return "Selamento";
  }
  return "Outro";
}

inline Color RarityColor(ItemRarity r) {
  switch (r) {
  case ItemRarity::Common:   return Color{120, 128, 145, 255};
  case ItemRarity::Uncommon: return Color{60, 190, 110, 255};
  case ItemRarity::Rare:     return Color{65, 145, 245, 255};
  case ItemRarity::Epic:     return Color{175, 75, 240, 255};
  case ItemRarity::Abyssal:  return Color{225, 45, 65, 255};
  }
  return WHITE;
}

} // namespace grimor
