#include "overworld_grid.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace grimor {

namespace {

constexpr int kRingOffsets[7][2] = {
    {0, 0},   // centro
    {1, 0},   // E
    {1, -1},  // NE
    {0, -1},  // NW
    {-1, 0},  // W
    {-1, 1},  // SW
    {0, 1}    // SE
};

} // namespace

OverworldGrid::OverworldGrid() { ResetDefaultLayout(); }

int OverworldGrid::HexDistance(int q1, int r1, int q2, int r2) {
  const int dq = q1 - q2;
  const int dr = r1 - r2;
  const int ds = (-q1 - r1) - (-q2 - r2);
  return (std::abs(dq) + std::abs(dr) + std::abs(ds)) / 2;
}

Vector2 OverworldGrid::AxialToPixel(int q, int r, float hexRadius,
                                    Vector2 origin) {
  // Pointy-top hex axial to pixel
  constexpr float kSqrt3 = 1.7320508f;
  const float x = hexRadius * kSqrt3 * (static_cast<float>(q) + static_cast<float>(r) * 0.5f);
  const float y = hexRadius * 1.5f * static_cast<float>(r);
  return {origin.x + x, origin.y + y};
}

void OverworldGrid::ResetDefaultLayout() {
  districts_.clear();
  settlements_.clear();
  structures_.clear();

  // 10 Distritos Oficiais em layout hexagonal condensado sem sobreposicao:
  // Centro (Tier III): Highlands (0,0)
  // Anel Intermediario (Tier II): Fallrock, Rivertown, El Peso
  // Anel Periferico (Tier I): Rustvale, Fairfield, Dustbowl, Redstone, Loneford, Cascadas
  struct RawDistrict {
    const char *name;
    const char *prefix;
    DistrictTier tier;
    int plotCost;
    int settlementCost;
    int fenceBonusPct;
    bool isHighlands;
    int cq;
    int cr;
  };

  const RawDistrict kDefs[kDistrictCount] = {
      {"Highlands", "HL", DistrictTier::Tier3, 2000000, 6000000, 30, true, 0, 0},
      {"Fallrock", "FR", DistrictTier::Tier2, 800000, 2000000, 20, false, 3, -1},
      {"Rivertown", "RT", DistrictTier::Tier2, 800000, 2000000, 20, false, -2, 3},
      {"El Peso", "EP", DistrictTier::Tier2, 800000, 2000000, 20, false, -1, -2},
      {"Rustvale", "RV", DistrictTier::Tier1, 100000, 200000, 10, false, -4, 0},
      {"Fairfield", "FF", DistrictTier::Tier1, 100000, 200000, 10, false, 2, -4},
      {"Dustbowl", "DB", DistrictTier::Tier1, 100000, 200000, 10, false, 6, -3},
      {"Redstone", "RS", DistrictTier::Tier1, 100000, 200000, 10, false, 3, 2},
      {"Loneford", "LF", DistrictTier::Tier1, 100000, 200000, 10, false, -5, 3},
      {"Cascadas", "CS", DistrictTier::Tier1, 100000, 200000, 10, false, 0, 4},
  };

  // Estruturas especiais de adjacencia no grid (7 tipos oficiais)
  structures_ = {
      {AdjacencyType::ArmsFactory, -2, 0, "ARM"},
      {AdjacencyType::GearFactory, 2, -2, "GER"},
      {AdjacencyType::Bunker, 1, 2, "BNK"},
      {AdjacencyType::Laboratory, -3, 2, "LAB"},
      {AdjacencyType::Reservoir, 4, 0, "RES"},
      {AdjacencyType::AbandonedCheckpoint, 0, -4, "CHK"},
      {AdjacencyType::BlackMarketHub, -1, 2, "BMH"},
  };

  districts_.reserve(kDistrictCount);
  settlements_.reserve(kTotalSettlements);

  int nextHexId = 0;
  for (int d = 0; d < kDistrictCount; ++d) {
    const auto &rd = kDefs[d];
    DistrictDef dd;
    dd.id = d;
    dd.name = rd.name;
    dd.tier = rd.tier;
    dd.plotCost = rd.plotCost;
    dd.settlementCost = rd.settlementCost;
    dd.fenceBonusPct = rd.fenceBonusPct;
    dd.isHighlands = rd.isHighlands;
    dd.centerQ = rd.cq;
    dd.centerR = rd.cr;
    districts_.push_back(dd);

    for (int i = 0; i < kHexesPerDistrict; ++i) {
      SettlementNode node;
      node.hexId = nextHexId++;
      node.districtId = d;
      node.localIndex = i;
      node.q = rd.cq + kRingOffsets[i][0];
      node.r = rd.cr + kRingOffsets[i][1];

      char codeBuf[16];
      std::snprintf(codeBuf, sizeof(codeBuf), "%s-%02d", rd.prefix, i + 1);
      node.code = codeBuf;

      // Calcula bonus de adjacencia cumulativos (distancia hexagonal <= 1 da estrutura)
      for (const auto &st : structures_) {
        if (HexDistance(node.q, node.r, st.q, st.r) <= 1) {
          if (std::find(node.adjacencyBonuses.begin(),
                        node.adjacencyBonuses.end(),
                        st.type) == node.adjacencyBonuses.end()) {
            node.adjacencyBonuses.push_back(st.type);
          }
        }
      }

      // Semente inicial de clas IA no Deserto (M1) para permitir testar entrada
      // em assentamentos destrancados mantendo a maioria dos hexes trancados.
      if (d == 4 && i == 0) {
        // Rustvale centro (Tier I) aberto por um cla inicial
        node.ownerId = "CLAN_COYOTE";
        node.ownerName = "Cla Coyote (IA)";
        node.occupiedPlots = 2;
      } else if (d == 1 && i == 0) {
        // Fallrock centro (Tier II)
        node.ownerId = "CLAN_VIPER";
        node.ownerName = "Cla Viper (IA)";
        node.occupiedPlots = 3;
      } else if (d == 0 && i == 0) {
        // Highlands centro (Tier III)
        node.ownerId = "CLAN_APEX";
        node.ownerName = "Cla Apex (IA)";
        node.occupiedPlots = 4;
      }

      settlements_.push_back(std::move(node));
    }
  }
}

void OverworldGrid::ApplyOwnership(const std::vector<int> &playerOwnedHexIds,
                                   const std::string &playerOwnerId,
                                   const std::string &playerOwnerName) {
  for (int hexId : playerOwnedHexIds) {
    if (SettlementNode *s = FindSettlementMut(hexId)) {
      s->ownerId = playerOwnerId;
      s->ownerName = playerOwnerName;
    }
  }
}

const DistrictDef *OverworldGrid::FindDistrict(int districtId) const {
  if (districtId < 0 || districtId >= static_cast<int>(districts_.size()))
    return nullptr;
  return &districts_[static_cast<size_t>(districtId)];
}

const SettlementNode *OverworldGrid::FindSettlement(int hexId) const {
  if (hexId < 0 || hexId >= static_cast<int>(settlements_.size()))
    return nullptr;
  return &settlements_[static_cast<size_t>(hexId)];
}

SettlementNode *OverworldGrid::FindSettlementMut(int hexId) {
  if (hexId < 0 || hexId >= static_cast<int>(settlements_.size()))
    return nullptr;
  return &settlements_[static_cast<size_t>(hexId)];
}

bool OverworldGrid::IsSettlementUnlocked(int hexId) const {
  const SettlementNode *s = FindSettlement(hexId);
  return s && s->IsUnlocked();
}

int OverworldGrid::HitTestSettlement(Vector2 mousePos, float hexRadius,
                                     Vector2 origin) const {
  int bestId = -1;
  float bestDistSq = hexRadius * hexRadius * 0.86f;
  for (const auto &s : settlements_) {
    const Vector2 c = AxialToPixel(s.q, s.r, hexRadius, origin);
    const float dx = mousePos.x - c.x;
    const float dy = mousePos.y - c.y;
    const float d2 = dx * dx + dy * dy;
    if (d2 < bestDistSq) {
      bestDistSq = d2;
      bestId = s.hexId;
    }
  }
  return bestId;
}

} // namespace grimor
