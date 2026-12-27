#include "rob_run_assets.h"

namespace grimor {

bool RobRunAssets::Init(const std::filesystem::path &assetsRoot,
                        engine::RenderingServer &renderer) {
  models_.clear();
  handles_.clear();
  ready_ = false;

  const auto meshRoot = assetsRoot / "meshes";
  if (!std::filesystem::exists(meshRoot))
    return false;

  const char *kCoreMeshes[] = {
      "city/grand_hotel.glb",
      "city/looty_bay_bank.glb",
      "city/police_station.glb",
      "city/hospital.glb",
      "city/art_gallery.glb",
      "city/house_loraine.glb",
      "city/shop_commercial.glb",
      "city/palm_tree.glb",
      "city/street_lamp_modern.glb",
      "desert/plot_foundation.glb",
      "desert/base_house.glb",
      "desert/desert_rock_01.glb",
      "desert/cactus_01.glb",
      "hubs/prison_hall.glb",
      "hubs/lennys_motel_interior.glb",
      "hubs/sales_hangar.glb",
      "vehicles/sedan_starter.glb",
      "vehicles/sports_showroom.glb",
      "vehicles/police_interceptor.glb",
      "vehicles/fence_van.glb",
      "vehicles/tax_van.glb",
      "chars/char_civilian.glb",
      "chars/char_criminal_masked.glb",
      "chars/char_cop.glb",
      "chars/char_prisoner.glb",
      "props/atm_terminal.glb",
      "props/laundering_desk.glb",
      "props/cargo_crate.glb",
      "props/cash_stack.glb",
      "props/roulette_table.glb",
      "props/nightstand_safe.glb",
  };

  for (const char *rel : kCoreMeshes) {
    const auto full = meshRoot / rel;
    if (!std::filesystem::exists(full))
      continue;
    engine::ModelHandle h = renderer.LoadStaticModel(full.string().c_str());
    if (h.IsValid()) {
      models_[rel] = h;
      handles_.push_back(h);
    }
  }

  ready_ = !handles_.empty();
  return ready_;
}

void RobRunAssets::Shutdown(engine::AssetManager &assets) {
  for (auto h : handles_) {
    assets.Release(h);
  }
  handles_.clear();
  models_.clear();
  ready_ = false;
}

engine::ModelHandle RobRunAssets::Get(const std::string &relPath) const {
  auto it = models_.find(relPath);
  return (it != models_.end()) ? it->second : engine::ModelHandle{};
}

void RobRunAssets::Submit(engine::RenderingServer &renderer,
                          const std::string &relPath, Vector3 pos, float yawDeg,
                          Vector3 scale, Color tint, float cullRadius) const {
  const engine::ModelHandle h = Get(relPath);
  if (!h.IsValid())
    return;
  engine::StaticMeshCmd cmd;
  cmd.model = h;
  cmd.position = pos;
  cmd.rotationAxis = {0.0f, 1.0f, 0.0f};
  cmd.rotationDeg = yawDeg;
  cmd.scale = scale;
  cmd.tint = tint;
  cmd.cullRadius = cullRadius;
  cmd.maxDrawDist = 220.0f;
  renderer.SubmitStaticMesh(cmd);
}

} // namespace grimor
