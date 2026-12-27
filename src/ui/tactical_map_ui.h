#pragma once

#include "../gameplay/looty_bay_sim.h"
#include "ui_font.h"

#include "raylib.h"

#include <filesystem>
#include <string>
#include <vector>

namespace grimor {

enum class MapPinCategory : uint8_t {
  HeistTarget = 0,
  Service = 1,
  Roadblock = 2,
  Bot = 3
};

struct MapPin {
  std::string label;
  Vector2 screenPos{};
  MapPinCategory category = MapPinCategory::HeistTarget;
  Color color{255, 255, 255, 255};
};

struct MapPinCluster {
  Vector2 center{};
  MapPinCategory category = MapPinCategory::HeistTarget;
  Color color{255, 255, 255, 255};
  std::vector<std::string> labels;
};

class TacticalMapUi {
public:
  void Init(const std::filesystem::path &assetsRoot);
  void Shutdown();

  // Funcao pura e testavel de clustering automatico de pins 2D
  static std::vector<MapPinCluster>
  ClusterPins(const std::vector<MapPin> &pins, float clusterRadiusPx);

  // Retorna true se o usuario clicou em Fechar
  bool Render(int screenW, int screenH, const UiFont &font,
              const LootyBaySim &sim, Vector3 playerPos, bool revealedOnMap);

private:
  Texture2D mapTex_{};
  float zoom_ = 1.0f;
  bool filterHeists_ = true;
  bool filterServices_ = true;
  bool filterRoadblocks_ = true;
  bool filterBots_ = true;
};

} // namespace grimor
