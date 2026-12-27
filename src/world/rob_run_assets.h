#pragma once

#include "engine/servers/asset_manager.h"
#include "engine/servers/rendering_server.h"

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace grimor {

class RobRunAssets {
public:
  bool Init(const std::filesystem::path &assetsRoot,
            engine::RenderingServer &renderer);
  void Shutdown(engine::AssetManager &assets);
  bool IsReady() const { return ready_; }

  engine::ModelHandle Get(const std::string &relPath) const;

  void Submit(engine::RenderingServer &renderer, const std::string &relPath,
              Vector3 pos, float yawDeg = 0.0f, Vector3 scale = {1, 1, 1},
              Color tint = WHITE, float cullRadius = 18.0f) const;

private:
  std::unordered_map<std::string, engine::ModelHandle> models_;
  std::vector<engine::ModelHandle> handles_;
  bool ready_ = false;
};

} // namespace grimor
