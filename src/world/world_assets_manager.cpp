#include "world_assets_manager.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace grimor {

engine::ModelHandle
WorldAssetsManager::LoadModel(const std::filesystem::path &path,
                              engine::RenderingServer &renderer) {
  if (!std::filesystem::exists(path))
    return {};
  const std::string pStr = path.string();
  engine::ModelHandle h = renderer.LoadStaticModel(pStr.c_str());
  if (h.IsValid()) {
    loadedHandles_.push_back(h);
    return h;
  }
  return {};
}

bool WorldAssetsManager::Init(const std::filesystem::path &assetsRoot,
                              engine::AssetManager &,
                              engine::RenderingServer &renderer) {
  const auto customDir = assetsRoot / "custom";
  const auto sceneryDir = assetsRoot / "scenery";

  vehicle_ = LoadModel(customDir / "fukurou_runic.glb", renderer);
  openGrimoire_ = LoadModel(customDir / "open_grimoire.glb", renderer);
  manaCanister_ = LoadModel(customDir / "mana_canister.glb", renderer);
  gothicLamp_ = LoadModel(customDir / "gothic_lamp.glb", renderer);
  abyssalObelisk_ = LoadModel(customDir / "abyssal_obelisk.glb", renderer);
  runicPortal_ = LoadModel(customDir / "runic_portal.glb", renderer);

  floorUnevenBrick_ =
      LoadModel(sceneryDir / "Floor_UnevenBrick.gltf", renderer);
  floorBrick_ = LoadModel(sceneryDir / "Floor_Brick.gltf", renderer);
  floorWoodDark_ = LoadModel(sceneryDir / "Floor_WoodDark.gltf", renderer);
  wallBrick_ =
      LoadModel(sceneryDir / "Wall_UnevenBrick_Straight.gltf", renderer);
  wallDoor_ =
      LoadModel(sceneryDir / "Wall_UnevenBrick_Door_Round.gltf", renderer);
  wallArch_ = LoadModel(sceneryDir / "Wall_Arch.gltf", renderer);
  roofTiles_ = LoadModel(sceneryDir / "Roof_RoundTiles_4x4.gltf", renderer);
  roofTower_ = LoadModel(sceneryDir / "Roof_Tower_RoundTiles.gltf", renderer);
  pillar_ = LoadModel(sceneryDir / "pillar_decorated.gltf", renderer);
  column_ = LoadModel(sceneryDir / "column.gltf", renderer);
  metalFence_ =
      LoadModel(sceneryDir / "Prop_MetalFence_Ornament.gltf", renderer);
  chimney_ = LoadModel(sceneryDir / "Prop_Chimney.gltf", renderer);
  bookStand_ = LoadModel(sceneryDir / "BookStand.gltf", renderer);
  chestGold_ = LoadModel(sceneryDir / "chest_gold.gltf", renderer);
  chestWood_ = LoadModel(sceneryDir / "Chest_Wood.gltf", renderer);
  cauldron_ = LoadModel(sceneryDir / "Cauldron.gltf", renderer);
  tableLarge_ = LoadModel(sceneryDir / "Table_Large.gltf", renderer);
  stool_ = LoadModel(sceneryDir / "Stool.gltf", renderer);
  stall_ = LoadModel(sceneryDir / "Stall_Empty.gltf", renderer);
  banner1_ = LoadModel(sceneryDir / "Banner_1.gltf", renderer);
  banner2_ = LoadModel(sceneryDir / "Banner_2.gltf", renderer);
  torchLit_ = LoadModel(sceneryDir / "torch_lit.gltf", renderer);
  barrel_ = LoadModel(sceneryDir / "Barrel.gltf", renderer);
  crate_ = LoadModel(sceneryDir / "Crate_Wooden.gltf", renderer);
  bag_ = LoadModel(sceneryDir / "Bag.gltf", renderer);
  coinPile_ = LoadModel(sceneryDir / "Coin_Pile_2.gltf", renderer);
  shelfBottles_ = LoadModel(sceneryDir / "Shelf_Small_Bottles.gltf", renderer);
  weaponStand_ = LoadModel(sceneryDir / "WeaponStand.gltf", renderer);
  chainCoil_ = LoadModel(sceneryDir / "Chain_Coil.gltf", renderer);
  twistedTree_ = LoadModel(sceneryDir / "TwistedTree_1.gltf", renderer);

  ready_ = !loadedHandles_.empty();
  if (ready_) {
    BuildVesperaLayout();
    BuildCloisterLayout();
    BuildTowerLayout();
    BuildHideoutLayout();
    std::printf("[WorldAssets] %zu modelos 3D de cenário/mundo carregados.\n",
                loadedHandles_.size());
  }
  return ready_;
}

void WorldAssetsManager::Shutdown(engine::AssetManager &assets) {
  for (auto h : loadedHandles_) {
    assets.Release(h);
  }
  loadedHandles_.clear();
  vesperaProps_.clear();
  cloisterProps_.clear();
  towerProps_.clear();
  hideoutProps_.clear();
  ready_ = false;
}

void WorldAssetsManager::BuildVesperaLayout() {
  vesperaProps_.clear();
  auto add = [&](engine::ModelHandle h, Vector3 pos, float yaw, Vector3 scale,
                 Color tint = WHITE, float cull = 16.0f) {
    if (h.IsValid())
      vesperaProps_.push_back({h, pos, yaw, scale, tint, cull});
  };

  // 1. Pavimentação gótica de pedra ao longo da avenida central e praças
  const Color streetTint{120, 128, 152, 255};
  for (int ix = -4; ix <= 4; ++ix) {
    for (int iz = -4; iz <= 4; ++iz) {
      add(floorUnevenBrick_,
          {static_cast<float>(ix) * 8.0f, 0.02f, static_cast<float>(iz) * 8.0f},
          0.0f, {4.0f, 1.0f, 4.0f}, streetTint, 12.0f);
    }
  }

  // 2. Fachada gótica do Empório do Selo (norte, z = -28)
  const Color gothicStone{145, 148, 170, 255};
  add(wallArch_, {0.0f, 0.0f, -27.7f}, 0.0f, {2.8f, 2.2f, 2.0f}, gothicStone,
      18.0f);
  add(pillar_, {-5.8f, 0.0f, -27.5f}, 0.0f, {1.1f, 2.4f, 1.1f}, gothicStone,
      18.0f);
  add(pillar_, {5.8f, 0.0f, -27.5f}, 0.0f, {1.1f, 2.4f, 1.1f}, gothicStone,
      18.0f);
  add(banner2_, {-5.8f, 3.8f, -26.5f}, 0.0f, {1.4f, 1.4f, 1.4f},
      {210, 110, 255, 255});
  add(banner2_, {5.8f, 3.8f, -26.5f}, 0.0f, {1.4f, 1.4f, 1.4f},
      {210, 110, 255, 255});
  add(roofTiles_, {-5.5f, 10.0f, -34.0f}, 0.0f, {2.1f, 1.4f, 2.3f},
      {115, 120, 145, 255}, 24.0f);
  add(roofTiles_, {5.5f, 10.0f, -34.0f}, 0.0f, {2.1f, 1.4f, 2.3f},
      {115, 120, 145, 255}, 24.0f);
  add(chestGold_, {0.0f, 0.0f, -25.8f}, 0.0f, {1.15f, 1.15f, 1.15f}, WHITE);

  // 3. Telhados pontiagudos nas Torres Oeste e Leste + chaminés industriais
  add(roofTower_, {-26.0f, 16.0f, -12.0f}, 0.0f, {3.0f, 2.5f, 3.8f},
      {110, 125, 160, 255}, 28.0f);
  add(roofTower_, {28.0f, 14.0f, -10.0f}, 0.0f, {3.0f, 2.4f, 3.6f},
      {135, 115, 130, 255}, 28.0f);
  add(chimney_, {-22.0f, 15.5f, -6.0f}, 0.0f, {1.8f, 2.2f, 1.8f}, gothicStone,
      20.0f);
  add(chimney_, {24.0f, 13.5f, -4.0f}, 0.0f, {1.8f, 2.2f, 1.8f}, gothicStone,
      20.0f);

  // Colunas e grades de ferro ornamentadas margeando a avenida
  for (float z : {-20.0f, -10.0f, 0.0f, 10.0f}) {
    add(metalFence_, {-18.5f, 0.0f, z}, 90.0f, {1.8f, 1.2f, 1.2f},
        {130, 140, 165, 255});
    add(metalFence_, {19.5f, 0.0f, z}, 90.0f, {1.8f, 1.2f, 1.2f},
        {130, 140, 165, 255});
  }
  add(pillar_, {-18.5f, 0.0f, -15.0f}, 0.0f, {0.9f, 1.8f, 0.9f}, gothicStone);
  add(pillar_, {19.5f, 0.0f, -15.0f}, 0.0f, {0.9f, 1.8f, 0.9f}, gothicStone);

  // 4. Receptadores ($) — barracas sombrias com sacos, caixas e ouro
  for (Vector3 fp :
       {Vector3{24.0f, 0.0f, 16.0f}, Vector3{-22.0f, 0.0f, 12.0f}}) {
    const float yaw = (fp.x > 0.0f) ? -90.0f : 90.0f;
    add(stall_, fp, yaw, {1.25f, 1.25f, 1.25f}, {165, 185, 175, 255});
    add(chestWood_, {fp.x + (fp.x > 0 ? -1.4f : 1.4f), 0.0f, fp.z + 1.1f}, yaw,
        {1.0f, 1.0f, 1.0f});
    add(bag_, {fp.x + (fp.x > 0 ? -1.2f : 1.2f), 0.0f, fp.z - 1.0f}, yaw,
        {1.2f, 1.2f, 1.2f});
    add(coinPile_, {fp.x, 0.92f, fp.z}, yaw, {1.4f, 1.4f, 1.4f});
  }

  // 5. Detalhes de rua urbana gótica
  add(twistedTree_, {-17.0f, 0.0f, 4.0f}, 25.0f, {0.48f, 0.48f, 0.48f},
      {125, 130, 150, 255}, 18.0f);
  add(twistedTree_, {18.0f, 0.0f, -24.0f}, 140.0f, {0.52f, 0.52f, 0.52f},
      {125, 130, 150, 255}, 18.0f);
  add(crate_, {-13.0f, 0.0f, -8.0f}, 15.0f, {1.1f, 1.1f, 1.1f}, gothicStone);
  add(barrel_, {-14.2f, 0.0f, -7.2f}, 0.0f, {1.1f, 1.1f, 1.1f}, gothicStone);
  add(crate_, {14.5f, 0.0f, 9.0f}, -20.0f, {1.1f, 1.1f, 1.1f}, gothicStone);
  add(barrel_, {15.6f, 0.0f, 8.1f}, 0.0f, {1.1f, 1.1f, 1.1f}, gothicStone);
  add(chainCoil_, {-18.0f, 0.0f, -23.5f}, 0.0f, {1.4f, 1.4f, 1.4f},
      {180, 120, 135, 255});
}

void WorldAssetsManager::BuildCloisterLayout() {
  cloisterProps_.clear();
  auto add = [&](engine::ModelHandle h, Vector3 pos, float yaw, Vector3 scale,
                 Color tint = WHITE) {
    if (h.IsValid())
      cloisterProps_.push_back({h, pos, yaw, scale, tint, 14.0f});
  };

  for (int ix = -2; ix <= 2; ++ix) {
    for (int iz = -2; iz <= 2; ++iz) {
      add(floorBrick_,
          {static_cast<float>(ix) * 7.2f, 0.02f, static_cast<float>(iz) * 7.2f},
          0.0f, {3.6f, 1.0f, 3.6f}, {130, 135, 155, 255});
    }
  }
  add(pillar_, {0.0f, 0.0f, -10.0f}, 0.0f, {1.1f, 1.55f, 1.1f},
      {175, 145, 185, 255});
  add(chainCoil_, {-1.4f, 0.0f, -8.8f}, 30.0f, {1.3f, 1.3f, 1.3f});
  add(chainCoil_, {1.4f, 0.0f, -8.8f}, -30.0f, {1.3f, 1.3f, 1.3f});

  for (float tz : {-2.0f, 4.0f}) {
    add(tableLarge_, {5.5f, 0.0f, tz}, 0.0f, {1.5f, 1.1f, 1.3f},
        {170, 175, 190, 255});
    add(stool_, {4.2f, 0.0f, tz - 1.2f}, 0.0f, {1.1f, 1.1f, 1.1f});
    add(stool_, {6.8f, 0.0f, tz - 1.2f}, 0.0f, {1.1f, 1.1f, 1.1f});
    add(stool_, {4.2f, 0.0f, tz + 1.2f}, 0.0f, {1.1f, 1.1f, 1.1f});
    add(stool_, {6.8f, 0.0f, tz + 1.2f}, 0.0f, {1.1f, 1.1f, 1.1f});
  }

  add(shelfBottles_, {-11.0f, 0.0f, -4.0f}, 90.0f, {1.3f, 1.3f, 1.3f});
  add(banner1_, {-11.5f, 4.6f, -13.5f}, 0.0f, {1.4f, 1.4f, 1.4f},
      {235, 95, 115, 255});
  add(banner1_, {11.5f, 4.6f, -13.5f}, 0.0f, {1.4f, 1.4f, 1.4f},
      {235, 95, 115, 255});
  add(torchLit_, {-9.0f, 2.2f, -17.2f}, 0.0f, {1.3f, 1.3f, 1.3f});
  add(torchLit_, {9.0f, 2.2f, -17.2f}, 0.0f, {1.3f, 1.3f, 1.3f});
}

void WorldAssetsManager::BuildTowerLayout() {
  towerProps_.clear();
  auto add = [&](engine::ModelHandle h, Vector3 pos, float yaw, Vector3 scale,
                 Color tint = WHITE) {
    if (h.IsValid())
      towerProps_.push_back({h, pos, yaw, scale, tint, 14.0f});
  };

  for (int ix = -2; ix <= 2; ++ix) {
    for (int iz = -2; iz <= 2; ++iz) {
      add(floorWoodDark_,
          {static_cast<float>(ix) * 5.6f, 0.02f, static_cast<float>(iz) * 5.6f},
          0.0f, {2.8f, 1.0f, 2.8f}, {165, 160, 185, 255});
    }
  }
  add(bookStand_, {0.0f, 0.0f, -10.0f}, 0.0f, {1.35f, 1.35f, 1.35f});
  add(chestGold_, {-6.0f, 0.0f, -8.0f}, 25.0f, {1.25f, 1.25f, 1.25f});
  add(coinPile_, {-4.5f, 0.0f, -7.2f}, 0.0f, {1.6f, 1.6f, 1.6f});
  add(shelfBottles_, {7.5f, 0.0f, -8.5f}, -45.0f, {1.35f, 1.35f, 1.35f});
  add(tableLarge_, {6.0f, 0.0f, -10.2f}, 0.0f, {1.1f, 1.1f, 1.1f});

  for (float cx : {-9.5f, 9.5f}) {
    for (float cz : {-6.0f, 4.0f}) {
      add(column_, {cx, 0.0f, cz}, 0.0f, {1.0f, 1.8f, 1.0f},
          {165, 160, 200, 255});
    }
  }
  add(banner2_, {-3.5f, 3.6f, -13.2f}, 0.0f, {1.4f, 1.4f, 1.4f},
      {185, 130, 255, 255});
  add(banner2_, {3.5f, 3.6f, -13.2f}, 0.0f, {1.4f, 1.4f, 1.4f},
      {185, 130, 255, 255});
}

void WorldAssetsManager::BuildHideoutLayout() {
  hideoutProps_.clear();
  auto add = [&](engine::ModelHandle h, Vector3 pos, float yaw, Vector3 scale,
                 Color tint = WHITE) {
    if (h.IsValid())
      hideoutProps_.push_back({h, pos, yaw, scale, tint, 14.0f});
  };

  for (int ix = -2; ix <= 2; ++ix) {
    for (int iz = -2; iz <= 2; ++iz) {
      add(floorWoodDark_,
          {static_cast<float>(ix) * 4.8f, 0.02f, static_cast<float>(iz) * 4.8f},
          0.0f, {2.4f, 1.0f, 2.4f}, {140, 155, 155, 255});
    }
  }
  add(cauldron_, {0.0f, 1.28f, -8.0f}, 0.0f, {1.25f, 1.25f, 1.25f},
      {140, 245, 215, 255});
  add(weaponStand_, {-8.5f, 0.0f, -6.0f}, 90.0f, {1.25f, 1.25f, 1.25f});
  add(chestWood_, {7.5f, 0.0f, -6.5f}, -35.0f, {1.2f, 1.2f, 1.2f});
  add(crate_, {8.5f, 0.0f, -4.5f}, 15.0f, {1.1f, 1.1f, 1.1f});
  add(torchLit_, {-5.5f, 2.2f, -11.2f}, 0.0f, {1.2f, 1.2f, 1.2f});
  add(torchLit_, {5.5f, 2.2f, -11.2f}, 0.0f, {1.2f, 1.2f, 1.2f});
}

void WorldAssetsManager::SubmitZoneScenery(engine::RenderingServer &renderer,
                                           engine::AssetManager &,
                                           WorldZone zone) const {
  if (!ready_)
    return;
  const std::vector<StaticInstance> *list = &vesperaProps_;
  if (zone == WorldZone::ContainmentCloister)
    list = &cloisterProps_;
  else if (zone == WorldZone::GrimoireTower)
    list = &towerProps_;
  else if (zone == WorldZone::Hideout)
    list = &hideoutProps_;

  for (const auto &inst : *list) {
    engine::StaticMeshCmd cmd;
    cmd.model = inst.model;
    cmd.position = inst.pos;
    cmd.rotationAxis = {0.0f, 1.0f, 0.0f};
    cmd.rotationDeg = inst.yawDeg;
    cmd.scale = inst.scale;
    cmd.tint = inst.tint;
    cmd.cullRadius = inst.cullRadius;
    renderer.SubmitStaticMesh(cmd);
  }
}

void WorldAssetsManager::SubmitVehicle(engine::RenderingServer &renderer,
                                       engine::AssetManager &, Vector3 pos,
                                       float yawDeg) const {
  if (vehicle_.IsValid()) {
    engine::StaticMeshCmd cmd;
    cmd.model = vehicle_;
    cmd.position = pos;
    cmd.rotationAxis = {0.0f, 1.0f, 0.0f};
    cmd.rotationDeg = yawDeg;
    cmd.scale = {1.05f, 1.05f, 1.05f};
    cmd.tint = WHITE;
    cmd.cullRadius = 5.0f;
    renderer.SubmitStaticMesh(cmd);
    renderer.SubmitPointLight(
        {{pos.x, pos.y + 1.1f, pos.z}, {80, 195, 255, 255}, 10.0f, 1.1f});
  }
}

void WorldAssetsManager::SubmitFloatingGrimoire(
    engine::RenderingServer &renderer, engine::AssetManager &, Vector3 pos,
    float yawDeg, float timeSec, Color emissiveColor) const {
  if (openGrimoire_.IsValid()) {
    const float bob = std::sin(timeSec * 3.2f) * 0.06f;
    engine::StaticMeshCmd cmd;
    cmd.model = openGrimoire_;
    cmd.position = {pos.x, pos.y + bob, pos.z};
    cmd.rotationAxis = {0.0f, 1.0f, 0.0f};
    cmd.rotationDeg = yawDeg + std::sin(timeSec * 1.4f) * 10.0f;
    cmd.scale = {1.0f, 1.0f, 1.0f};
    cmd.tint = Color{
        static_cast<unsigned char>(155 + emissiveColor.r * 100 / 255),
        static_cast<unsigned char>(155 + emissiveColor.g * 100 / 255),
        static_cast<unsigned char>(155 + emissiveColor.b * 100 / 255), 255};
    cmd.cullRadius = 2.0f;
    renderer.SubmitStaticMesh(cmd);
  }
}

void WorldAssetsManager::SubmitManaCanister(engine::RenderingServer &renderer,
                                            engine::AssetManager &,
                                            Vector3 pos) const {
  if (manaCanister_.IsValid()) {
    engine::StaticMeshCmd cmd;
    cmd.model = manaCanister_;
    cmd.position = pos;
    cmd.rotationAxis = {0.0f, 1.0f, 0.0f};
    cmd.rotationDeg = 0.0f;
    cmd.scale = {1.05f, 1.05f, 1.05f};
    cmd.tint = WHITE;
    cmd.cullRadius = 2.0f;
    renderer.SubmitStaticMesh(cmd);
  }
}

void WorldAssetsManager::SubmitLamp(engine::RenderingServer &renderer,
                                    engine::AssetManager &, Vector3 pos,
                                    Color lightColor) const {
  if (gothicLamp_.IsValid()) {
    engine::StaticMeshCmd cmd;
    cmd.model = gothicLamp_;
    cmd.position = {pos.x, 0.0f, pos.z};
    cmd.rotationAxis = {0.0f, 1.0f, 0.0f};
    cmd.rotationDeg = 0.0f;
    cmd.scale = {1.0f, 1.0f, 1.0f};
    cmd.tint = WHITE;
    cmd.cullRadius = 8.0f;
    renderer.SubmitStaticMesh(cmd);
  }
  renderer.SubmitVfxOrb({pos, 0.24f, lightColor, WHITE, 0.55f});
  renderer.SubmitPointLight({pos, lightColor, 18.0f, 1.35f});
}

void WorldAssetsManager::SubmitAbyssalVault(engine::RenderingServer &renderer,
                                            engine::AssetManager &, Vector3 pos,
                                            bool sealed, bool looted) const {
  if (abyssalObelisk_.IsValid()) {
    engine::StaticMeshCmd cmd;
    cmd.model = abyssalObelisk_;
    cmd.position = pos;
    cmd.rotationAxis = {0.0f, 1.0f, 0.0f};
    cmd.rotationDeg = 0.0f;
    cmd.scale = {1.0f, 1.0f, 1.0f};
    cmd.tint = sealed ? Color{255, 225, 235, 255} : Color{210, 175, 255, 255};
    cmd.cullRadius = 8.0f;
    renderer.SubmitStaticMesh(cmd);
  }
  if (!looted) {
    const Color abCol =
        sealed ? Color{235, 25, 65, 255} : Color{190, 95, 255, 255};
    renderer.SubmitPointLight(
        {{pos.x, pos.y + 3.8f, pos.z}, abCol, 13.0f, 1.6f});
  }
}

void WorldAssetsManager::SubmitPortal(engine::RenderingServer &renderer,
                                      engine::AssetManager &, Vector3 pos,
                                      float yawDeg, Color trimColor) const {
  if (runicPortal_.IsValid()) {
    engine::StaticMeshCmd cmd;
    cmd.model = runicPortal_;
    cmd.position = pos;
    cmd.rotationAxis = {0.0f, 1.0f, 0.0f};
    cmd.rotationDeg = yawDeg;
    cmd.scale = {1.0f, 1.0f, 1.0f};
    cmd.tint =
        Color{static_cast<unsigned char>(140 + trimColor.r * 115 / 255),
              static_cast<unsigned char>(140 + trimColor.g * 115 / 255),
              static_cast<unsigned char>(140 + trimColor.b * 115 / 255), 255};
    cmd.cullRadius = 8.0f;
    renderer.SubmitStaticMesh(cmd);
  }
  renderer.SubmitVfxRing({{pos.x, pos.y + 0.1f, pos.z}, 2.1f, trimColor, 28});
}

} // namespace grimor
