#include "tactical_map_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace grimor {

void TacticalMapUi::Init(const std::filesystem::path &assetsRoot) {
  Shutdown();
  const auto p = assetsRoot / "textures" / "looty_bay_tactical_map.png";
  if (std::filesystem::exists(p)) {
    mapTex_ = LoadTexture(p.string().c_str());
    if (mapTex_.id != 0)
      SetTextureFilter(mapTex_, TEXTURE_FILTER_BILINEAR);
  }
}

void TacticalMapUi::Shutdown() {
  if (mapTex_.id != 0) {
    UnloadTexture(mapTex_);
    mapTex_ = {};
  }
}

std::vector<MapPinCluster>
TacticalMapUi::ClusterPins(const std::vector<MapPin> &pins,
                           float clusterRadiusPx) {
  std::vector<MapPinCluster> clusters;
  const float r2 = clusterRadiusPx * clusterRadiusPx;

  for (const auto &pin : pins) {
    bool merged = false;
    for (auto &cl : clusters) {
      if (cl.category != pin.category)
        continue;
      const float dx = cl.center.x - pin.screenPos.x;
      const float dy = cl.center.y - pin.screenPos.y;
      if (dx * dx + dy * dy <= r2) {
        const float n = static_cast<float>(cl.labels.size());
        cl.center.x = (cl.center.x * n + pin.screenPos.x) / (n + 1.0f);
        cl.center.y = (cl.center.y * n + pin.screenPos.y) / (n + 1.0f);
        cl.labels.push_back(pin.label);
        merged = true;
        break;
      }
    }
    if (!merged) {
      MapPinCluster c;
      c.center = pin.screenPos;
      c.category = pin.category;
      c.color = pin.color;
      c.labels.push_back(pin.label);
      clusters.push_back(std::move(c));
    }
  }
  return clusters;
}

bool TacticalMapUi::Render(int screenW, int screenH, const UiFont &font,
                           const LootyBaySim &sim, Vector3 playerPos,
                           bool revealedOnMap) {
  DrawRectangle(0, 0, screenW, screenH, Color{10, 14, 22, 232});

  const float wheel = GetMouseWheelMove();
  if (wheel != 0.0f) {
    zoom_ = std::clamp(zoom_ + wheel * 0.2f, 1.0f, 2.5f);
  }

  const Vector2 mouse = GetMousePosition();
  const bool clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

  // Header
  DrawRectangle(0, 0, screenW, 56, Color{14, 20, 30, 245});
  DrawLine(0, 56, screenW, 56, Color{65, 84, 112, 255});
  font.Draw("MAPA TÁTICO 2D — LOOTY BAY (CLUSTERING AUTOMÁTICO)", 22, 16, 22,
            WHITE);

  // Botao Fechar
  const Rectangle closeBtn{static_cast<float>(screenW) - 140.0f, 12.0f, 120.0f,
                           32.0f};
  const bool closeHov = CheckCollisionPointRec(mouse, closeBtn);
  DrawRectangleRec(closeBtn, closeHov ? Color{190, 55, 68, 255}
                                      : Color{135, 42, 54, 240});
  font.Draw("FECHAR [T]", closeBtn.x + 20, closeBtn.y + 7, 16, WHITE);
  if (closeHov && clicked)
    return true;

  // Barra de Filtros & Zoom
  const float barY = 66.0f;
  auto drawFilter = [&](float x, const char *lbl, bool &state, Color col) {
    const Rectangle r{x, barY, 155.0f, 30.0f};
    const bool hov = CheckCollisionPointRec(mouse, r);
    DrawRectangleRec(r, state ? Color{32, 46, 66, 240}
                              : Color{20, 24, 34, 200});
    DrawRectangleLinesEx(r, hov ? 2.0f : 1.2f,
                         state ? col : Color{75, 82, 95, 180});
    font.Draw(lbl, r.x + 12, r.y + 6, 15, state ? col : Color{130, 138, 150, 200});
    if (hov && clicked)
      state = !state;
  };
  drawFilter(22, "ALVOS", filterHeists_, Color{250, 195, 70, 255});
  drawFilter(186, "SERVIÇOS", filterServices_, Color{80, 235, 145, 255});
  drawFilter(350, "BLOQUEIOS", filterRoadblocks_, Color{245, 75, 90, 255});
  drawFilter(514, "BOTS / IA", filterBots_, Color{95, 175, 255, 255});

  // Zoom controls
  char zBuf[32];
  std::snprintf(zBuf, sizeof(zBuf), "ZOOM: %.1fx", zoom_);
  font.Draw(zBuf, static_cast<float>(screenW) - 220.0f, barY + 6, 16,
            Color{215, 230, 248, 255});
  const Rectangle zMinus{static_cast<float>(screenW) - 110.0f, barY, 34.0f, 30.0f};
  const Rectangle zPlus{static_cast<float>(screenW) - 68.0f, barY, 34.0f, 30.0f};
  DrawRectangleRec(zMinus, Color{28, 38, 54, 240});
  DrawRectangleRec(zPlus, Color{28, 38, 54, 240});
  font.Draw("-", zMinus.x + 13, zMinus.y + 4, 20, WHITE);
  font.Draw("+", zPlus.x + 11, zPlus.y + 4, 20, WHITE);
  if (CheckCollisionPointRec(mouse, zMinus) && clicked)
    zoom_ = std::clamp(zoom_ - 0.3f, 1.0f, 2.5f);
  if (CheckCollisionPointRec(mouse, zPlus) && clicked)
    zoom_ = std::clamp(zoom_ + 0.3f, 1.0f, 2.5f);

  // Viewport do mapa
  const Rectangle vp{24.0f, 108.0f, static_cast<float>(screenW) - 48.0f,
                     static_cast<float>(screenH) - 132.0f};
  DrawRectangleRec(vp, Color{22, 62, 78, 255});

  const float mapW = vp.width * zoom_;
  const float mapH = vp.height * zoom_;
  const float mapX = vp.x + (vp.width - mapW) * 0.5f;
  const float mapY = vp.y + (vp.height - mapH) * 0.5f;

  BeginScissorMode(static_cast<int>(vp.x), static_cast<int>(vp.y),
                   static_cast<int>(vp.width), static_cast<int>(vp.height));

  if (mapTex_.id != 0) {
    DrawTexturePro(mapTex_,
                   {0, 0, static_cast<float>(mapTex_.width),
                    static_cast<float>(mapTex_.height)},
                   {mapX, mapY, mapW, mapH}, {0, 0}, 0.0f, WHITE);
  }

  auto worldToMap = [&](Vector3 wp) -> Vector2 {
    const float u = (wp.x + 95.0f) / 190.0f;
    const float v = (wp.z + 45.0f) / 90.0f;
    return {mapX + std::clamp(u, 0.02f, 0.98f) * mapW,
            mapY + std::clamp(v, 0.04f, 0.96f) * mapH};
  };

  // Coleta pins ativos conforme filtros
  std::vector<MapPin> pins;
  if (filterHeists_) {
    for (const auto &t : sim.Targets()) {
      pins.push_back({t.name, worldToMap(t.position),
                      MapPinCategory::HeistTarget,
                      t.looted ? GRAY
                               : (t.requiresJammer ? Color{245, 75, 115, 255}
                                                   : Color{250, 195, 70, 255})});
    }
  }
  if (filterServices_) {
    pins.push_back({"Looty Bay Bank (Presencial)",
                    worldToMap(sim.BankCounterPos()), MapPinCategory::Service,
                    Color{75, 235, 140, 255}});
    pins.push_back({"Delegacia de Palmside",
                    worldToMap(sim.PoliceStationPos()), MapPinCategory::Service,
                    Color{65, 155, 255, 255}});
    pins.push_back({"Smuggler (Cargo)", worldToMap(sim.SmugglerPos()),
                    MapPinCategory::Service, Color{250, 175, 70, 255}});
    for (const auto &f : sim.Fences()) {
      pins.push_back({f.name, worldToMap(f.position), MapPinCategory::Service,
                      Color{181, 242, 61, 255}});
    }
    for (const auto &a : sim.Atms()) {
      pins.push_back({a.name, worldToMap(a.position), MapPinCategory::Service,
                      Color{91, 192, 235, 255}});
    }
  }
  if (filterRoadblocks_) {
    for (const auto &rb : sim.Roadblocks()) {
      if (!rb.active)
        continue;
      pins.push_back({rb.name, worldToMap(rb.position),
                      MapPinCategory::Roadblock, Color{245, 55, 75, 255}});
    }
  }
  if (filterBots_) {
    for (const auto &b : sim.Bots()) {
      if (!b.alive)
        continue;
      Color col{200, 212, 224, 255};
      if (b.kind == BotKind::Police) col = Color{65, 145, 255, 255};
      else if (b.kind == BotKind::RivalCriminal) col = Color{240, 80, 95, 255};
      pins.push_back({b.name, worldToMap(b.position), MapPinCategory::Bot, col});
    }
  }

  // Clustering automatico inversamente proporcional ao zoom!
  const float clusterRadius = std::max(14.0f, 52.0f / zoom_);
  const auto clusters = ClusterPins(pins, clusterRadius);

  const MapPinCluster *hoveredCluster = nullptr;
  for (const auto &cl : clusters) {
    const float rad = (cl.labels.size() > 1) ? 14.0f : 8.5f;
    DrawCircleV(cl.center, rad, Color{14, 20, 30, 230});
    DrawCircleLines(static_cast<int>(cl.center.x), static_cast<int>(cl.center.y),
                    rad, cl.color);
    if (cl.labels.size() > 1) {
      char cnt[16];
      std::snprintf(cnt, sizeof(cnt), "x%zu", cl.labels.size());
      const float tw = font.Measure(cnt, 14);
      font.Draw(cnt, cl.center.x - tw * 0.5f, cl.center.y - 7, 14, cl.color);
    } else {
      DrawCircleV(cl.center, 4.5f, cl.color);
    }

    const float dx = mouse.x - cl.center.x;
    const float dy = mouse.y - cl.center.y;
    if (dx * dx + dy * dy <= (rad + 5.0f) * (rad + 5.0f)) {
      hoveredCluster = &cl;
    }
  }

  // Jogador
  const Vector2 pp = worldToMap(playerPos);
  if (revealedOnMap) {
    DrawCircleLines(static_cast<int>(pp.x), static_cast<int>(pp.y), 18.0f,
                    Color{245, 65, 85, 255});
  }
  DrawCircleV(pp, 7.0f, Color{255, 230, 80, 255});
  font.Draw("VOCÊ", pp.x + 10, pp.y - 8, 14, Color{255, 238, 130, 255});

  EndScissorMode();
  DrawRectangleLinesEx(vp, 1.5f, Color{65, 84, 112, 255});

  // Tooltip do pin/cluster sob o mouse
  if (hoveredCluster) {
    const float tw = 270.0f;
    const float th =
        24.0f + static_cast<float>(std::min<size_t>(6, hoveredCluster->labels.size())) * 20.0f;
    float tx = std::min(mouse.x + 16.0f, static_cast<float>(screenW) - tw - 16.0f);
    float ty = std::min(mouse.y + 16.0f, static_cast<float>(screenH) - th - 16.0f);
    DrawRectangleRec({tx, ty, tw, th}, Color{12, 16, 24, 245});
    DrawRectangleLinesEx({tx, ty, tw, th}, 1.5f, hoveredCluster->color);
    for (size_t i = 0; i < std::min<size_t>(6, hoveredCluster->labels.size()); ++i) {
      font.Draw(hoveredCluster->labels[i], tx + 10, ty + 10 + static_cast<float>(i) * 20.0f,
                15, WHITE);
    }
  }

  return false;
}

} // namespace grimor
