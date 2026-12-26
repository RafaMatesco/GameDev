#pragma once

#include "vespera_world.h"

#include "engine/servers/asset_manager.h"
#include "engine/servers/rendering_server.h"

#include <filesystem>
#include <vector>

namespace grimor {

// Gerencia todos os modelos 3D do mundo (cenário gótico modular, móveis,
// veículo Fukurou Runic, Grimório aberto flutuante, cilindros de mana,
// postes góticos, obelisco abissal e portais rúnicos).
// Zero alocações no hot path: todas as instâncias estáticas são pré-calculadas.
class WorldAssetsManager {
public:
  bool Init(const std::filesystem::path &assetsRoot,
            engine::AssetManager &assets, engine::RenderingServer &renderer);
  void Shutdown(engine::AssetManager &assets);
  bool IsReady() const { return ready_; }

  void SubmitZoneScenery(engine::RenderingServer &renderer,
                         engine::AssetManager &assets, WorldZone zone) const;

  void SubmitVehicle(engine::RenderingServer &renderer,
                     engine::AssetManager &assets, Vector3 pos,
                     float yawDeg) const;

  void SubmitFloatingGrimoire(engine::RenderingServer &renderer,
                              engine::AssetManager &assets, Vector3 pos,
                              float yawDeg, float timeSec,
                              Color emissiveColor) const;

  void SubmitManaCanister(engine::RenderingServer &renderer,
                          engine::AssetManager &assets, Vector3 pos) const;

  void SubmitLamp(engine::RenderingServer &renderer,
                  engine::AssetManager &assets, Vector3 pos,
                  Color lightColor) const;

  void SubmitAbyssalVault(engine::RenderingServer &renderer,
                          engine::AssetManager &assets, Vector3 pos,
                          bool sealed, bool looted) const;

  void SubmitPortal(engine::RenderingServer &renderer,
                    engine::AssetManager &assets, Vector3 pos, float yawDeg,
                    Color trimColor) const;

private:
  struct StaticInstance {
    engine::ModelHandle model{};
    Vector3 pos{};
    float yawDeg = 0.0f;
    Vector3 scale{1.0f, 1.0f, 1.0f};
    Color tint{255, 255, 255, 255};
    float cullRadius = 12.0f;
  };

  engine::ModelHandle LoadModel(const std::filesystem::path &path,
                                engine::RenderingServer &renderer);
  void BuildVesperaLayout();
  void BuildCloisterLayout();
  void BuildTowerLayout();
  void BuildHideoutLayout();

  // Modelos customizados (.glb)
  engine::ModelHandle vehicle_{};
  engine::ModelHandle openGrimoire_{};
  engine::ModelHandle manaCanister_{};
  engine::ModelHandle gothicLamp_{};
  engine::ModelHandle abyssalObelisk_{};
  engine::ModelHandle runicPortal_{};

  // Cenário e props góticos (.gltf)
  engine::ModelHandle floorUnevenBrick_{};
  engine::ModelHandle floorBrick_{};
  engine::ModelHandle floorWoodDark_{};
  engine::ModelHandle wallBrick_{};
  engine::ModelHandle wallDoor_{};
  engine::ModelHandle wallArch_{};
  engine::ModelHandle roofTiles_{};
  engine::ModelHandle roofTower_{};
  engine::ModelHandle pillar_{};
  engine::ModelHandle column_{};
  engine::ModelHandle metalFence_{};
  engine::ModelHandle chimney_{};
  engine::ModelHandle bookStand_{};
  engine::ModelHandle chestGold_{};
  engine::ModelHandle chestWood_{};
  engine::ModelHandle cauldron_{};
  engine::ModelHandle tableLarge_{};
  engine::ModelHandle stool_{};
  engine::ModelHandle stall_{};
  engine::ModelHandle banner1_{};
  engine::ModelHandle banner2_{};
  engine::ModelHandle torchLit_{};
  engine::ModelHandle barrel_{};
  engine::ModelHandle crate_{};
  engine::ModelHandle bag_{};
  engine::ModelHandle coinPile_{};
  engine::ModelHandle shelfBottles_{};
  engine::ModelHandle weaponStand_{};
  engine::ModelHandle chainCoil_{};
  engine::ModelHandle twistedTree_{};

  std::vector<engine::ModelHandle> loadedHandles_;
  std::vector<StaticInstance> vesperaProps_;
  std::vector<StaticInstance> cloisterProps_;
  std::vector<StaticInstance> towerProps_;
  std::vector<StaticInstance> hideoutProps_;
  bool ready_ = false;
};

} // namespace grimor
