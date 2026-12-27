#pragma once

#include "rob_run_world_types.h"

#include <string>
#include <vector>

namespace grimor {

struct DistrictDef {
  int id = 0; // 0..9
  std::string name;
  DistrictTier tier = DistrictTier::Tier1;
  int plotCost = 100000;
  int settlementCost = 200000;
  int fenceBonusPct = 10;
  bool isHighlands = false;
  int centerQ = 0;
  int centerR = 0;
};

struct AdjacencyStructure {
  AdjacencyType type = AdjacencyType::None;
  int q = 0;
  int r = 0;
  std::string shortCode;
};

struct SettlementNode {
  int hexId = 0;      // 0..69
  int districtId = 0; // 0..9
  int localIndex = 0; // 0 = centro do distrito, 1..6 = anel vizinho
  int q = 0;
  int r = 0;
  std::string code; // ex: "RV-01", "HL-01"
  std::string ownerId; // vazio = trancado
  std::string ownerName;
  int occupiedPlots = 0;
  int maxPlots = 4;
  std::vector<AdjacencyType> adjacencyBonuses;

  bool IsUnlocked() const { return !ownerId.empty(); }
};

class OverworldGrid {
public:
  static constexpr int kDistrictCount = 10;
  static constexpr int kHexesPerDistrict = 7;
  static constexpr int kTotalSettlements = kDistrictCount * kHexesPerDistrict; // 70

  OverworldGrid();

  void ResetDefaultLayout();
  void ApplyOwnership(const std::vector<int> &playerOwnedHexIds,
                      const std::string &playerOwnerId = "PLAYER",
                      const std::string &playerOwnerName = "Voce");

  const std::vector<DistrictDef> &Districts() const { return districts_; }
  const std::vector<SettlementNode> &Settlements() const { return settlements_; }
  std::vector<SettlementNode> &Settlements() { return settlements_; }
  const std::vector<AdjacencyStructure> &Structures() const { return structures_; }

  const DistrictDef *FindDistrict(int districtId) const;
  const SettlementNode *FindSettlement(int hexId) const;
  SettlementNode *FindSettlementMut(int hexId);
  bool IsSettlementUnlocked(int hexId) const;

  static int HexDistance(int q1, int r1, int q2, int r2);
  static Vector2 AxialToPixel(int q, int r, float hexRadius, Vector2 origin);

  int HitTestSettlement(Vector2 mousePos, float hexRadius, Vector2 origin) const;

private:
  std::vector<DistrictDef> districts_;
  std::vector<SettlementNode> settlements_;
  std::vector<AdjacencyStructure> structures_;
};

} // namespace grimor
