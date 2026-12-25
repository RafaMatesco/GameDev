#include "app/grimor_heist_app.h"

#include "engine/core/engine_loop.h"

#include <filesystem>

namespace fs = std::filesystem;

int main() {
  fs::path root = fs::current_path();
  for (int up = 0; up < 4; ++up) {
    if (fs::exists(root / "assets" / "data" / "grimoires"))
      break;
    if (!root.has_parent_path())
      break;
    root = root.parent_path();
  }

  engine::LoopConfig cfg;
  cfg.window.width = 1280;
  cfg.window.height = 720;
  cfg.window.title = "Grimor Heist — Vespera (Marco 1)";
  cfg.window.resizable = true;

  grimor::GrimorHeistApp app(root);
  engine::EngineLoop loop;
  return loop.Run(app, cfg);
}
