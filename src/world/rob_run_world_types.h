#pragma once

#include "raylib.h"

#include <cstdint>
#include <string>
#include <vector>

namespace grimor {

enum class ZoneId : uint8_t {
  Overworld = 0,
  LootyBay = 1,
  DesertSettlement = 2,
  Prison = 3,
  HubMotel = 4,
  SalesCenter = 5
};

enum class PlayerRole : uint8_t {
  Civilian = 0,
  Criminal = 1,
  Cop = 2
};

enum class DistrictTier : uint8_t {
  Tier1 = 1,
  Tier2 = 2,
  Tier3 = 3
};

enum class AdjacencyType : uint8_t {
  None = 0,
  ArmsFactory,
  GearFactory,
  Bunker,
  Laboratory,
  Reservoir,
  AbandonedCheckpoint,
  BlackMarketHub
};

inline const char *ZoneDisplayName(ZoneId z) {
  switch (z) {
  case ZoneId::Overworld: return "OVERWORLD - MAPA GLOBAL";
  case ZoneId::LootyBay: return "LOOTY BAY";
  case ZoneId::DesertSettlement: return "DESERTO HEXAGONAL";
  case ZoneId::Prison: return "PRISAO FEDERAL";
  case ZoneId::HubMotel: return "LENNY'S MOTEL (HUB)";
  case ZoneId::SalesCenter: return "SALES CENTER";
  }
  return "DESCONHECIDO";
}

inline const char *RoleDisplayName(PlayerRole r) {
  switch (r) {
  case PlayerRole::Civilian: return "CIVIL";
  case PlayerRole::Criminal: return "CRIMINOSO";
  case PlayerRole::Cop: return "POLICIAL";
  }
  return "CIVIL";
}

inline const char *AdjacencyName(AdjacencyType t) {
  switch (t) {
  case AdjacencyType::None: return "Nenhum";
  case AdjacencyType::ArmsFactory: return "Fabrica de Armas (-15% Armas/Municao)";
  case AdjacencyType::GearFactory: return "Fabrica de Gear (-10% Ferramentas/Coletes)";
  case AdjacencyType::Bunker: return "Bunker (+3 Defesa na Base)";
  case AdjacencyType::Laboratory: return "Laboratorio (+20% Vel. Bancada)";
  case AdjacencyType::Reservoir: return "Reservatorio (+50% Rendimento Extra)";
  case AdjacencyType::AbandonedCheckpoint: return "Posto Abandonado (Guardas IA)";
  case AdjacencyType::BlackMarketHub: return "Hub Black Market (+12% Valor Cargo)";
  }
  return "Nenhum";
}

struct BorderTrigger {
  std::string label;
  Vector3 minBounds{};
  Vector3 maxBounds{};

  bool Contains(Vector3 p) const {
    return p.x >= minBounds.x && p.x <= maxBounds.x &&
           p.z >= minBounds.z && p.z <= maxBounds.z;
  }

  Vector3 Center() const {
    return {(minBounds.x + maxBounds.x) * 0.5f,
            (minBounds.y + maxBounds.y) * 0.5f,
            (minBounds.z + maxBounds.z) * 0.5f};
  }

  Vector3 Size() const {
    return {maxBounds.x - minBounds.x,
            maxBounds.y - minBounds.y,
            maxBounds.z - minBounds.z};
  }
};

struct FloatingRewardPopup {
  std::string text;
  Color color;
  float life = 2.5f;
};

struct ChatMessage {
  std::string timestamp;
  std::string text;
  Color color;
};

} // namespace grimor
