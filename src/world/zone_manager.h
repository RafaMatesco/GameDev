#pragma once

#include "../gameplay/desert_macro_sim.h"
#include "../gameplay/looty_bay_sim.h"
#include "overworld_grid.h"
#include "rob_run_assets.h"
#include "rob_run_world_types.h"

#include "engine/scene/components.h"
#include "engine/servers/physics_server.h"
#include "engine/servers/rendering_server.h"

#include <string>
#include <vector>

namespace grimor {

struct ZoneBlockVisual {
  Vector3 center{};
  Vector3 size{};
  Color color{180, 180, 180, 255};
  bool emissiveTrim = false;
  Color trimColor{80, 180, 255, 255};
};

struct ZoneLandmark {
  std::string label;
  Vector3 position{};
  Color color{255, 255, 255, 255};
};

struct ZoneAtmospherePreset {
  Color clearColor{135, 195, 235, 255};
  engine::AtmosphereConfig atmosphere{};
  engine::DirectionalLightData sun{};
};

class ZoneManager {
public:
  bool TransitionTo(ZoneId target, int hexId, const OverworldGrid &grid,
                    engine::Scene &scene, engine::PhysicsServer *physics,
                    engine::Entity &outPlayer, engine::Entity &outVehicle,
                    PlayerRole &role, bool &outExtractedFromCriminal);

  ZoneId ActiveZone() const { return activeZone_; }
  int ActiveHexId() const { return activeHexId_; }
  const std::string &ActiveSubtitle() const { return activeSubtitle_; }
  bool HasVehicle() const { return hasVehicle_; }

  const std::vector<BorderTrigger> &BorderTriggers() const {
    return borderTriggers_;
  }
  const std::vector<ZoneLandmark> &Landmarks() const { return landmarks_; }
  const ZoneAtmospherePreset &Atmosphere() const { return atmosphere_; }

  bool CheckBorderExit(Vector3 playerPos, std::string &outTriggerLabel) const;

  void SubmitVisuals(engine::RenderingServer &renderer,
                     const engine::Scene &scene, engine::Entity playerEnt,
                     engine::Entity vehicleEnt, bool inVehicle,
                     bool firstPerson, PlayerRole role,
                     const RobRunAssets *assets = nullptr) const;

  void SubmitLootyBayEntities(engine::RenderingServer &renderer,
                              const LootyBaySim &sim,
                              const RobRunAssets *assets = nullptr) const;

  void SubmitDesertEntities(engine::RenderingServer &renderer,
                            const DesertMacroSim &sim,
                            const RobRunAssets *assets = nullptr) const;

private:
  void AddSolid(engine::Scene &scene, const char *name, Vector3 center,
                Vector3 size, Color col, bool trim = false,
                Color trimCol = {80, 180, 255, 255});
  void AddVisualOnly(Vector3 center, Vector3 size, Color col,
                     bool trim = false, Color trimCol = {80, 180, 255, 255});
  void SpawnPlayer(engine::Scene &scene, Vector3 pos, float yawDeg,
                   engine::Entity &outPlayer);
  void SpawnVehicle(engine::Scene &scene, Vector3 pos, float yawDeg,
                    engine::Entity &outVehicle);

  void BuildLootyBay(engine::Scene &scene, engine::Entity &outPlayer,
                     engine::Entity &outVehicle);
  void BuildDesertSettlement(engine::Scene &scene, int hexId,
                             const OverworldGrid &grid,
                             engine::Entity &outPlayer,
                             engine::Entity &outVehicle);
  void BuildPrison(engine::Scene &scene, engine::Entity &outPlayer);
  void BuildHubMotel(engine::Scene &scene, engine::Entity &outPlayer,
                     engine::Entity &outVehicle);
  void BuildSalesCenter(engine::Scene &scene, engine::Entity &outPlayer,
                        engine::Entity &outVehicle);

  ZoneId activeZone_ = ZoneId::Overworld;
  int activeHexId_ = -1;
  std::string activeSubtitle_;
  bool hasVehicle_ = false;

  std::vector<ZoneBlockVisual> blocks_;
  std::vector<ZoneLandmark> landmarks_;
  std::vector<BorderTrigger> borderTriggers_;
  ZoneAtmospherePreset atmosphere_{};
};

} // namespace grimor
