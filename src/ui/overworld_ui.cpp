#include "overworld_ui.h"

#include "raylib.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace grimor {

namespace {

std::string FormatMoney(int64_t val) {
  std::string s = std::to_string(std::max<int64_t>(0, val));
  std::string out;
  int cnt = 0;
  for (int i = static_cast<int>(s.size()) - 1; i >= 0; --i) {
    if (cnt > 0 && cnt % 3 == 0)
      out.push_back('.');
    out.push_back(s[static_cast<size_t>(i)]);
    ++cnt;
  }
  std::reverse(out.begin(), out.end());
  return "$" + out;
}

void DrawHexFilled(Vector2 center, float radius, Color fill, Color border,
                   float borderThick) {
  // Pointy-top hexagon: rotation = 30 deg
  DrawPoly(center, 6, radius, 30.0f, fill);
  DrawPolyLinesEx(center, 6, radius, 30.0f, borderThick, border);
}

} // namespace

OverworldAction OverworldUi::Render(int screenW, int screenH,
                                    const OverworldGrid &grid,
                                    const SaveProfileV3 &profile,
                                    int forceHoverHexId) const {
  OverworldAction act{};
  const Vector2 mouse = GetMousePosition();
  const bool clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

  // Fundo tatico limpo
  DrawRectangle(0, 0, screenW, screenH, Color{15, 20, 30, 255});
  for (int gx = 0; gx < screenW; gx += 48) {
    DrawLine(gx, 0, gx, screenH, Color{26, 34, 48, 120});
  }
  for (int gy = 0; gy < screenH; gy += 48) {
    DrawLine(0, gy, screenW, gy, Color{26, 34, 48, 120});
  }

  // Barra superior
  const float topBarH = 58.0f;
  DrawRectangle(0, 0, screenW, static_cast<int>(topBarH),
                Color{12, 16, 24, 240});
  DrawLine(0, static_cast<int>(topBarH), screenW, static_cast<int>(topBarH),
           Color{58, 74, 98, 255});

  DrawText("ROB RUN - OVERWORLD", 20, 10, 22, Color{245, 248, 255, 255});
  DrawText("DESERTO HEXAGONAL (10 DISTRITOS / 70 ASSENTAMENTOS)", 20, 35, 12,
           Color{145, 175, 210, 255});

  // Resumo economico no topo
  char econBuf[256];
  std::snprintf(econBuf, sizeof(econBuf),
                "SUJO: %s   |   LIMPO: %s   |   BANCO: %s   |   JAIL TIME: %d ANOS",
                FormatMoney(profile.dirtyCash).c_str(),
                FormatMoney(profile.cleanCash).c_str(),
                FormatMoney(profile.bankBalance).c_str(), profile.jailYears);
  const int econW = MeasureText(econBuf, 14);
  DrawText(econBuf, (screenW - econW) / 2 + 40, 22, 14,
           Color{225, 236, 248, 255});

  // Botao PRISON (Render-se aos Federais) no canto superior direito
  const Rectangle prisonBtn{static_cast<float>(screenW) - 215.0f, 12.0f,
                            195.0f, 34.0f};
  const bool prisonHov = CheckCollisionPointRec(mouse, prisonBtn);
  DrawRectangleRec(prisonBtn, prisonHov ? Color{190, 72, 48, 255}
                                        : Color{135, 52, 38, 240});
  DrawRectangleLinesEx(prisonBtn, 1.5f, Color{245, 130, 85, 255});
  const char *prisonLbl = "PRISAO / RENDER-SE";
  DrawText(prisonLbl,
           static_cast<int>(prisonBtn.x +
                            (prisonBtn.width - MeasureText(prisonLbl, 13)) * 0.5f),
           static_cast<int>(prisonBtn.y + 10.0f), 13, WHITE);
  if (prisonHov && clicked) {
    act.surrenderToPrison = true;
    act.travelRequested = true;
    act.targetZone = ZoneId::Prison;
  }

  // Area do mapa hexagonal (entre topBar e bottomBar)
  const float bottomBarH = 74.0f;
  const float availW = static_cast<float>(screenW) - 120.0f;
  const float availH = static_cast<float>(screenH) - topBarH - bottomBarH - 40.0f;
  const float hexRadius =
      std::clamp(std::min(availW / 24.5f, availH / 16.5f), 14.0f, 30.0f);
  const Vector2 origin{
      static_cast<float>(screenW) * 0.49f,
      topBarH + (static_cast<float>(screenH) - topBarH - bottomBarH) * 0.50f};

  int hoveredHex = grid.HitTestSettlement(mouse, hexRadius, origin);
  if (hoveredHex < 0 && forceHoverHexId >= 0) {
    hoveredHex = forceHoverHexId;
  }

  // 1. Desenha todos os 70 hexagonos
  for (const auto &s : grid.Settlements()) {
    const DistrictDef *d = grid.FindDistrict(s.districtId);
    const Vector2 c = OverworldGrid::AxialToPixel(s.q, s.r, hexRadius, origin);
    const bool unlocked = s.IsUnlocked();
    const bool isHovered = (s.hexId == hoveredHex);
    const bool isHome = (profile.rentedPlot.hexId == s.hexId);

    Color fill{78, 60, 42, 195};
    Color border{138, 108, 74, 210};

    if (d && d->isHighlands) {
      // Destaque verde em Highlands (Tier III)
      fill = unlocked ? Color{46, 168, 96, 235} : Color{28, 98, 62, 215};
      border = Color{98, 245, 152, 255};
    } else if (d && d->tier == DistrictTier::Tier2) {
      fill = unlocked ? Color{56, 114, 178, 235} : Color{32, 54, 84, 205};
      border = unlocked ? Color{115, 188, 255, 255} : Color{72, 102, 142, 220};
    } else {
      fill = unlocked ? Color{178, 124, 64, 235} : Color{86, 66, 46, 200};
      border = unlocked ? Color{245, 192, 110, 255} : Color{138, 108, 78, 210};
    }

    if (isHovered) {
      fill.r = static_cast<unsigned char>(std::min(255, fill.r + 35));
      fill.g = static_cast<unsigned char>(std::min(255, fill.g + 35));
      fill.b = static_cast<unsigned char>(std::min(255, fill.b + 35));
      border = Color{255, 235, 120, 255};
    }

    DrawHexFilled(c, hexRadius - 1.5f, fill, border,
                  (isHovered || unlocked || isHome) ? 2.2f : 1.1f);

    if (isHome) {
      DrawCircle(static_cast<int>(c.x), static_cast<int>(c.y), 5.0f,
                 Color{255, 230, 80, 255});
    } else if (unlocked) {
      DrawCircle(static_cast<int>(c.x), static_cast<int>(c.y), 3.5f,
                 Color{245, 250, 255, 240});
    }
  }

  // 2. Desenha as 7 estruturas especiais de adjacencia no grid
  for (const auto &st : grid.Structures()) {
    const Vector2 c = OverworldGrid::AxialToPixel(st.q, st.r, hexRadius, origin);
    DrawPoly(c, 4, hexRadius * 0.62f, 0.0f, Color{34, 42, 58, 240});
    DrawPolyLinesEx(c, 4, hexRadius * 0.62f, 0.0f, 1.8f,
                    Color{245, 195, 75, 255});
    const int tw = MeasureText(st.shortCode.c_str(), 10);
    DrawText(st.shortCode.c_str(), static_cast<int>(c.x - tw * 0.5f),
             static_cast<int>(c.y - 5.0f), 10, Color{255, 224, 120, 255});
  }

  // 3. Rotulos limpos dos 10 distritos (centralizados em cada cluster)
  for (const auto &d : grid.Districts()) {
    const Vector2 c =
        OverworldGrid::AxialToPixel(d.centerQ, d.centerR, hexRadius, origin);
    const std::string tag = d.name;
    const int tw = MeasureText(tag.c_str(), 12);
    const Rectangle pill{c.x - tw * 0.5f - 6.0f, c.y - hexRadius * 0.55f - 8.0f,
                         static_cast<float>(tw) + 12.0f, 17.0f};
    DrawRectangleRec(pill, d.isHighlands ? Color{14, 58, 36, 225}
                                         : Color{14, 18, 26, 215});
    DrawRectangleLinesEx(pill, 1.0f,
                         d.isHighlands ? Color{95, 245, 150, 235}
                                       : Color{110, 130, 160, 180});
    DrawText(tag.c_str(), static_cast<int>(pill.x + 6.0f),
             static_cast<int>(pill.y + 3.0f), 12,
             d.isHighlands ? Color{130, 255, 175, 255} : WHITE);
  }

  // Legenda compacta no canto superior esquerdo
  const Rectangle leg{18.0f, topBarH + 14.0f, 228.0f, 126.0f};
  DrawRectangleRec(leg, Color{14, 18, 26, 220});
  DrawRectangleLinesEx(leg, 1.0f, Color{58, 74, 98, 210});
  DrawText("LEGENDA DO DESERTO", static_cast<int>(leg.x + 10),
           static_cast<int>(leg.y + 8), 12, Color{220, 232, 248, 255});
  DrawRectangle(static_cast<int>(leg.x + 12), static_cast<int>(leg.y + 28), 12,
                12, Color{46, 168, 96, 240});
  DrawText("Tier III: Highlands (+30%)", static_cast<int>(leg.x + 30),
           static_cast<int>(leg.y + 28), 11, Color{130, 255, 175, 255});
  DrawRectangle(static_cast<int>(leg.x + 12), static_cast<int>(leg.y + 48), 12,
                12, Color{56, 114, 178, 240});
  DrawText("Tier II: Intermediario (+20%)", static_cast<int>(leg.x + 30),
           static_cast<int>(leg.y + 48), 11, Color{145, 200, 255, 255});
  DrawRectangle(static_cast<int>(leg.x + 12), static_cast<int>(leg.y + 68), 12,
                12, Color{178, 124, 64, 240});
  DrawText("Tier I: Periferia (+10%)", static_cast<int>(leg.x + 30),
           static_cast<int>(leg.y + 68), 11, Color{245, 205, 145, 255});
  DrawCircle(static_cast<int>(leg.x + 18), static_cast<int>(leg.y + 94), 4.0f,
             WHITE);
  DrawText("Destrancado (Clique p/ entrar)", static_cast<int>(leg.x + 30),
           static_cast<int>(leg.y + 88), 11, Color{225, 232, 242, 255});
  DrawText("Losango: Bonus de Adjacencia", static_cast<int>(leg.x + 12),
           static_cast<int>(leg.y + 106), 11, Color{250, 215, 105, 255});

  // Clique esquerdo em assentamento destrancado -> viajar;
  // Clique direito (ou clique em trancado) -> comprar Settlement Title
  const bool rightClicked = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
  if (hoveredHex >= 0 && forceHoverHexId < 0) {
    if (clicked && grid.IsSettlementUnlocked(hoveredHex)) {
      act.travelRequested = true;
      act.targetZone = ZoneId::DesertSettlement;
      act.targetHexId = hoveredHex;
    } else if ((clicked || rightClicked) &&
               !grid.IsSettlementUnlocked(hoveredHex)) {
      act.purchaseHexId = hoveredHex;
    }
  }

  // Tooltip do hexagono sob o mouse
  if (const SettlementNode *s = grid.FindSettlement(hoveredHex)) {
    const DistrictDef *d = grid.FindDistrict(s->districtId);
    const Vector2 hexPos =
        OverworldGrid::AxialToPixel(s->q, s->r, hexRadius, origin);
    const float tipW = 305.0f;
    const float tipH =
        132.0f + static_cast<float>(s->adjacencyBonuses.size()) * 16.0f;
    float tx = hexPos.x + hexRadius + 14.0f;
    float ty = hexPos.y - tipH * 0.5f;
    if (tx + tipW > static_cast<float>(screenW) - 16.0f)
      tx = hexPos.x - hexRadius - tipW - 14.0f;
    ty = std::clamp(ty, topBarH + 10.0f,
                    static_cast<float>(screenH) - bottomBarH - tipH - 10.0f);

    const Rectangle tip{tx, ty, tipW, tipH};
    DrawRectangleRec(tip, Color{12, 16, 24, 242});
    DrawRectangleLinesEx(tip, 1.5f,
                         (d && d->isHighlands) ? Color{95, 245, 150, 255}
                                               : Color{95, 165, 235, 255});

    std::string header = s->code + " - " + (d ? d->name : "Deserto");
    DrawText(header.c_str(), static_cast<int>(tx + 12),
             static_cast<int>(ty + 10), 15, WHITE);

    char tierLine[128];
    std::snprintf(tierLine, sizeof(tierLine), "Tier %d  |  Fence +%d%%  |  Plots: %d/%d",
                  d ? static_cast<int>(d->tier) : 1, d ? d->fenceBonusPct : 10,
                  s->occupiedPlots, s->maxPlots);
    DrawText(tierLine, static_cast<int>(tx + 12), static_cast<int>(ty + 30), 12,
             Color{165, 205, 245, 255});

    const std::string ownerTxt =
        s->IsUnlocked() ? ("Dono: " + s->ownerName)
                        : "Status: TRANCADO (Sem Settlement Title)";
    DrawText(ownerTxt.c_str(), static_cast<int>(tx + 12),
             static_cast<int>(ty + 48), 12,
             s->IsUnlocked() ? Color{115, 240, 155, 255}
                             : Color{245, 125, 110, 255});

    char costLine[128];
    std::snprintf(costLine, sizeof(costLine), "Lote: %s  |  Titulo: %s",
                  FormatMoney(d ? d->plotCost : 100000).c_str(),
                  FormatMoney(d ? d->settlementCost : 200000).c_str());
    DrawText(costLine, static_cast<int>(tx + 12), static_cast<int>(ty + 66), 12,
             Color{235, 215, 145, 255});

    int lineY = static_cast<int>(ty + 86);
    if (s->adjacencyBonuses.empty()) {
      DrawText("Adjacencia: Nenhum bonus local", static_cast<int>(tx + 12),
               lineY, 11, Color{140, 152, 170, 255});
    } else {
      DrawText("Bonus de Adjacencia:", static_cast<int>(tx + 12), lineY, 11,
               Color{250, 215, 95, 255});
      lineY += 16;
      for (AdjacencyType at : s->adjacencyBonuses) {
        DrawText(("+ " + std::string(AdjacencyName(at))).c_str(),
                 static_cast<int>(tx + 16), lineY, 11,
                 Color{150, 240, 175, 255});
        lineY += 16;
      }
    }

    const char *hint = s->IsUnlocked()
                           ? "[CLIQUE] Viajar para Assentamento"
                           : "[CLIQUE] Comprar Settlement Title (Destrancar)";
    DrawText(hint, static_cast<int>(tx + 12),
             static_cast<int>(ty + tipH - 22.0f), 12,
             s->IsUnlocked() ? Color{255, 230, 105, 255}
                             : Color{150, 155, 168, 255});
  }

  // Barra inferior de atalhos rapidos: HOME | SALES CENTER | HUB | LOOTY BAY
  const float barY = static_cast<float>(screenH) - bottomBarH;
  DrawRectangle(0, static_cast<int>(barY), screenW, static_cast<int>(bottomBarH),
                Color{12, 16, 24, 245});
  DrawLine(0, static_cast<int>(barY), screenW, static_cast<int>(barY),
           Color{58, 74, 98, 255});

  struct NavButton {
    const char *label;
    ZoneId zone;
    Color accent;
    bool disabled;
    const char *disabledTooltip;
  };

  const bool isHobo = profile.IsHobo();
  const NavButton buttons[4] = {
      {"HOME", ZoneId::DesertSettlement, Color{110, 225, 145, 255}, isHobo,
       "Alugue um lote no Deserto"},
      {"SALES CENTER", ZoneId::SalesCenter, Color{245, 185, 75, 255}, false,
       ""},
      {"HUB", ZoneId::HubMotel, Color{240, 110, 130, 255}, false, ""},
      {"LOOTY BAY", ZoneId::LootyBay, Color{75, 195, 245, 255}, false, ""},
  };

  const float btnW = 210.0f;
  const float btnH = 44.0f;
  const float gap = 18.0f;
  const float totalW = btnW * 4.0f + gap * 3.0f;
  const float startX = (static_cast<float>(screenW) - totalW) * 0.5f;
  const float btnY = barY + (bottomBarH - btnH) * 0.5f;

  for (int i = 0; i < 4; ++i) {
    const auto &b = buttons[i];
    const Rectangle r{startX + static_cast<float>(i) * (btnW + gap), btnY, btnW,
                      btnH};
    const bool hov = CheckCollisionPointRec(mouse, r);

    Color bg = b.disabled ? Color{30, 34, 42, 210}
                          : (hov ? Color{36, 48, 66, 255}
                                 : Color{22, 30, 44, 240});
    Color border = b.disabled ? Color{70, 76, 88, 190} : b.accent;
    Color textCol = b.disabled ? Color{120, 126, 138, 220} : WHITE;

    DrawRectangleRec(r, bg);
    DrawRectangleLinesEx(r, hov && !b.disabled ? 2.2f : 1.5f, border);

    const int lw = MeasureText(b.label, 16);
    DrawText(b.label, static_cast<int>(r.x + (r.width - lw) * 0.5f),
             static_cast<int>(r.y + 14.0f), 16, textCol);

    if (b.disabled && hov) {
      const int tw = MeasureText(b.disabledTooltip, 13);
      const Rectangle dt{r.x + (r.width - tw) * 0.5f - 10.0f, r.y - 34.0f,
                         static_cast<float>(tw) + 20.0f, 26.0f};
      DrawRectangleRec(dt, Color{18, 22, 32, 245});
      DrawRectangleLinesEx(dt, 1.2f, Color{245, 175, 75, 255});
      DrawText(b.disabledTooltip, static_cast<int>(dt.x + 10.0f),
               static_cast<int>(dt.y + 6.0f), 13, Color{255, 220, 130, 255});
    } else if (!b.disabled && hov && clicked) {
      act.travelRequested = true;
      act.targetZone = b.zone;
      if (b.zone == ZoneId::DesertSettlement) {
        act.targetHexId = profile.rentedPlot.hexId;
      }
    }
  }

  return act;
}

} // namespace grimor
