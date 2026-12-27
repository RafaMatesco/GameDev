#include "game_hud.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace grimor {

namespace {

constexpr Color kGlassBg{14, 18, 26, 218};
constexpr Color kGlassBorder{68, 84, 112, 225};

std::string FormatCash(int64_t val) {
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

void DrawGridPanel(Rectangle area, GridInventory &grid, const GameDatabase &db,
                   Vector2 mouse, bool ctrlClick, GridInventory *transferDst,
                   PlayerInventoryState *invState) {
  const float cellW = area.width / static_cast<float>(grid.Cols());
  const float cellH = area.height / static_cast<float>(grid.Rows());

  for (int y = 0; y < grid.Rows(); ++y) {
    for (int x = 0; x < grid.Cols(); ++x) {
      const Rectangle c{area.x + x * cellW + 1.0f, area.y + y * cellH + 1.0f,
                        cellW - 2.0f, cellH - 2.0f};
      DrawRectangleRec(c, Color{20, 24, 34, 200});
      DrawRectangleLinesEx(c, 1.0f, Color{46, 54, 72, 175});
    }
  }

  int transferIdx = -1;
  for (size_t i = 0; i < grid.Items().size(); ++i) {
    const auto &inst = grid.Items()[i];
    const ItemDef *def = db.FindItem(inst.itemId);
    const Color rCol =
        def ? RarityColor(def->rarity) : Color{140, 145, 160, 255};
    const Rectangle r{area.x + inst.x * cellW + 2.0f,
                      area.y + inst.y * cellH + 2.0f, inst.w * cellW - 4.0f,
                      inst.h * cellH - 4.0f};
    const bool hov = CheckCollisionPointRec(mouse, r);
    const Color fill{rCol.r, rCol.g, rCol.b,
                     static_cast<unsigned char>(hov ? 145 : 95)};
    DrawRectangleRec(r, fill);
    DrawRectangleLinesEx(r, hov ? 2.0f : 1.0f, rCol);

    if (def) {
      char shortName[20]{};
      std::snprintf(shortName, sizeof(shortName), "%.14s",
                    def->displayName.c_str());
      DrawText(shortName, static_cast<int>(r.x + 4), static_cast<int>(r.y + 4),
               11, WHITE);
    }
    if (inst.count > 1) {
      char cnt[16];
      std::snprintf(cnt, sizeof(cnt), "x%d", inst.count);
      DrawText(cnt, static_cast<int>(r.x + r.width - 24),
               static_cast<int>(r.y + r.height - 15), 11, WHITE);
    }
    if (hov && ctrlClick && transferDst && invState) {
      transferIdx = static_cast<int>(i);
    }
  }
  if (transferIdx >= 0 && transferDst && invState) {
    invState->QuickTransfer(grid, static_cast<size_t>(transferIdx),
                            *transferDst, db);
  }
}

} // namespace

void GameHud::Init(const std::filesystem::path &assetsRoot) {
  auto loadTex = [&](const std::filesystem::path &p) -> Texture2D {
    if (!std::filesystem::exists(p))
      return Texture2D{};
    Texture2D t = LoadTexture(p.string().c_str());
    if (t.id != 0)
      SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    return t;
  };
  icoRoleCiv_ = loadTex(assetsRoot / "icons" / "role_civilian.png");
  icoRoleCrim_ = loadTex(assetsRoot / "icons" / "role_criminal.png");
  icoRoleCop_ = loadTex(assetsRoot / "icons" / "role_cop.png");
  icoPistol_ = loadTex(assetsRoot / "icons" / "item_pistol.png");
  icoLockpick_ = loadTex(assetsRoot / "icons" / "item_lockpick.png");
  icoJammer_ = loadTex(assetsRoot / "icons" / "item_jammer.png");
  icoMedkit_ = loadTex(assetsRoot / "icons" / "item_medkit.png");
  texLootyMap_ = loadTex(assetsRoot / "textures" / "looty_bay_tactical_map.png");
}

void GameHud::Shutdown() {
  auto freeTex = [](Texture2D &t) {
    if (t.id != 0) {
      UnloadTexture(t);
      t = {};
    }
  };
  freeTex(icoRoleCiv_);
  freeTex(icoRoleCrim_);
  freeTex(icoRoleCop_);
  freeTex(icoPistol_);
  freeTex(icoLockpick_);
  freeTex(icoJammer_);
  freeTex(icoMedkit_);
  freeTex(texLootyMap_);
}

void GameHud::DrawTopBars(const HudContext &hctx, const SaveProfileV3 &profile,
                          const ZoneManager &zones) const {
  const Rectangle leftBox{16.0f, 14.0f, 470.0f, 62.0f};
  DrawRectangleRec(leftBox, kGlassBg);
  DrawRectangleLinesEx(leftBox, 1.2f, kGlassBorder);
  DrawText(ZoneDisplayName(zones.ActiveZone()), 28, 22, 16, WHITE);
  DrawText(zones.ActiveSubtitle().c_str(), 28, 42, 12,
           Color{165, 200, 235, 255});
  DrawText("[J] Mascara | [LMB] Atirar | [E] Interagir | [TAB] Mochila | [M] Overworld",
           28, 58, 11, Color{240, 212, 125, 255});

  char econBuf[192];
  std::snprintf(econBuf, sizeof(econBuf),
                "SUJO: %s  |  LIMPO: %s  |  BANCO: %s  |  JAIL: %da  |  %d FPS",
                FormatCash(profile.dirtyCash).c_str(),
                FormatCash(profile.cleanCash).c_str(),
                FormatCash(profile.bankBalance).c_str(), profile.jailYears,
                hctx.fps);
  const int ew = MeasureText(econBuf, 13);
  const Rectangle rightBox{static_cast<float>(hctx.screenW - ew - 40), 14.0f,
                           static_cast<float>(ew + 24), 34.0f};
  DrawRectangleRec(rightBox, kGlassBg);
  DrawRectangleLinesEx(rightBox, 1.2f, kGlassBorder);
  DrawText(econBuf, static_cast<int>(rightBox.x + 12.0f),
           static_cast<int>(rightBox.y + 10.0f), 13,
           Color{230, 240, 250, 255});

  // Banner de Alerta Global / Bounty no centro superior
  if (hctx.globalAlarmActive || hctx.bounty > 0) {
    std::string alertMsg;
    if (hctx.globalAlarmActive) {
      alertMsg = "ALERTA GLOBAL: PONTES CENTRAIS BLOQUEADAS (USE A PONTE NORTE)";
    }
    if (hctx.bounty > 0) {
      if (!alertMsg.empty())
        alertMsg += "  |  ";
      alertMsg += "BOUNTY: " + FormatCash(hctx.bounty) + " (REVELADO)";
    }
    const int aw = MeasureText(alertMsg.c_str(), 13);
    const Rectangle ab{(static_cast<float>(hctx.screenW) - aw - 28.0f) * 0.5f,
                       84.0f, static_cast<float>(aw) + 28.0f, 28.0f};
    DrawRectangleRec(ab, Color{155, 28, 42, 232});
    DrawRectangleLinesEx(ab, 1.5f, Color{255, 115, 125, 255});
    DrawText(alertMsg.c_str(), static_cast<int>(ab.x + 14.0f),
             static_cast<int>(ab.y + 8.0f), 13, WHITE);
  }
}

void GameHud::DrawLootyBayMinimap(const HudContext &hctx,
                                  const LootyBaySim &sim) const {
  const float mapW = 240.0f;
  const float mapH = 132.0f;
  const float mx = static_cast<float>(hctx.screenW) - mapW - 16.0f;
  const float my = 58.0f;

  DrawRectangleRec({mx, my, mapW, mapH}, Color{16, 44, 62, 225});
  if (texLootyMap_.id != 0) {
    DrawTexturePro(texLootyMap_,
                   {0, 0, static_cast<float>(texLootyMap_.width),
                    static_cast<float>(texLootyMap_.height)},
                   {mx, my, mapW, mapH}, {0, 0}, 0.0f, Color{255, 255, 255, 235});
  }
  DrawRectangleLinesEx({mx, my, mapW, mapH}, 1.5f, kGlassBorder);

  // Mapeia X in [-95, 95], Z in [-45, 45] para o retangulo do minimapa
  auto toMini = [&](float wx, float wz) -> Vector2 {
    const float u = (wx + 95.0f) / 190.0f;
    const float v = (wz + 45.0f) / 90.0f;
    return {mx + std::clamp(u, 0.02f, 0.98f) * mapW,
            my + std::clamp(v, 0.04f, 0.96f) * mapH};
  };

  auto drawWorldRect = [&](float cx, float cz, float w, float d, Color col) {
    const Vector2 tl = toMini(cx - w * 0.5f, cz - d * 0.5f);
    const Vector2 br = toMini(cx + w * 0.5f, cz + d * 0.5f);
    DrawRectangle(static_cast<int>(tl.x), static_cast<int>(tl.y),
                  std::max(2, static_cast<int>(br.x - tl.x)),
                  std::max(2, static_cast<int>(br.y - tl.y)), col);
  };

  // 3 Ilhas + 3 Pontes
  drawWorldRect(-64.0f, 0.0f, 52.0f, 76.0f, Color{186, 174, 146, 235});
  drawWorldRect(0.0f, 0.0f, 44.0f, 64.0f, Color{178, 170, 148, 235});
  drawWorldRect(64.0f, 0.0f, 52.0f, 76.0f, Color{174, 168, 150, 235});
  drawWorldRect(-30.0f, 0.0f, 18.0f, 10.0f, Color{80, 86, 98, 255});
  drawWorldRect(30.0f, 0.0f, 18.0f, 10.0f, Color{80, 86, 98, 255});
  drawWorldRect(0.0f, -34.0f, 82.0f, 7.0f, Color{95, 160, 210, 255});

  // Bloqueios policiais ativos nas pontes centrais
  for (const auto &rb : sim.Roadblocks()) {
    if (!rb.active)
      continue;
    const Vector2 p = toMini(rb.position.x, rb.position.z);
    DrawRectangle(static_cast<int>(p.x - 4), static_cast<int>(p.y - 7), 8, 14,
                  Color{245, 55, 70, 255});
  }

  // Fences (verde)
  for (const auto &f : sim.Fences()) {
    const Vector2 p = toMini(f.position.x, f.position.z);
    DrawCircle(static_cast<int>(p.x), static_cast<int>(p.y), 3.0f,
               Color{75, 240, 130, 255});
  }

  // Bots
  for (const auto &b : sim.Bots()) {
    if (!b.alive)
      continue;
    const Vector2 p = toMini(b.position.x, b.position.z);
    Color col{200, 210, 220, 180};
    if (b.kind == BotKind::Police)
      col = Color{65, 145, 255, 255};
    else if (b.kind == BotKind::RivalCriminal)
      col = Color{240, 85, 95, 255};
    DrawCircle(static_cast<int>(p.x), static_cast<int>(p.y), 2.5f, col);
  }

  // Jogador
  const Vector2 pp = toMini(hctx.playerPos.x, hctx.playerPos.z);
  if (hctx.revealedOnMap) {
    DrawCircleLines(static_cast<int>(pp.x), static_cast<int>(pp.y), 8.0f,
                    Color{255, 70, 85, 255});
  }
  DrawCircle(static_cast<int>(pp.x), static_cast<int>(pp.y), 4.0f,
             Color{255, 230, 80, 255});

  DrawText("LOOTY BAY - MAPA TATICO", static_cast<int>(mx + 8),
           static_cast<int>(my + mapH - 15), 10, Color{220, 236, 250, 235});
}

void GameHud::DrawHotbar(const HudContext &hctx,
                         const PlayerInventoryState &inv) const {
  const char *labels[4] = {"1: PISTOLA", "2: LOCKPICK", "3: JAMMER",
                           "4: MEDKIT"};
  const bool hasItem[4] = {
      LootyBaySim::HasItemInBag(inv, "pistol_9mm"),
      LootyBaySim::HasItemInBag(inv, "lockpick_set"),
      LootyBaySim::HasItemInBag(inv, "signal_jammer"),
      LootyBaySim::HasItemInBag(inv, "medkit_tactical"),
  };

  const float slotW = 104.0f;
  const float slotH = 38.0f;
  const float gap = 8.0f;
  const float totalW = slotW * 4.0f + gap * 3.0f;
  const float sx = (static_cast<float>(hctx.screenW) - totalW) * 0.5f;
  const float sy = static_cast<float>(hctx.screenH) - 52.0f;

  const Texture2D *slotIcons[4] = {&icoPistol_, &icoLockpick_, &icoJammer_,
                                   &icoMedkit_};
  for (int i = 0; i < 4; ++i) {
    const Rectangle r{sx + static_cast<float>(i) * (slotW + gap), sy, slotW,
                      slotH};
    const bool sel = (hctx.activeHotbarSlot == i);
    DrawRectangleRec(r, sel ? Color{36, 52, 74, 238} : kGlassBg);
    DrawRectangleLinesEx(r, sel ? 2.0f : 1.0f,
                         sel ? Color{250, 215, 85, 255} : kGlassBorder);
    float textOffX = 8.0f;
    if (slotIcons[i]->id != 0) {
      DrawTexturePro(*slotIcons[i],
                     {0, 0, static_cast<float>(slotIcons[i]->width),
                      static_cast<float>(slotIcons[i]->height)},
                     {r.x + 4.0f, r.y + 4.0f, 30.0f, 30.0f}, {0, 0}, 0.0f,
                     hasItem[i] ? WHITE : Color{140, 140, 140, 160});
      textOffX = 36.0f;
    }
    DrawText(labels[i], static_cast<int>(r.x + textOffX), static_cast<int>(r.y + 7),
             10, hasItem[i] ? WHITE : Color{125, 132, 145, 210});
    DrawText(hasItem[i] ? "PRONTO" : "AUSENTE", static_cast<int>(r.x + textOffX),
             static_cast<int>(r.y + 21), 9,
             hasItem[i] ? Color{110, 235, 150, 255}
                        : Color{185, 95, 95, 220});
  }

  // Mira central limpa quando armado e nao em menu
  if (!hctx.inventoryOpen && !hctx.bankOpen && !hctx.inVehicle &&
      hctx.activeHotbarSlot == 0 &&
      (hctx.role == PlayerRole::Criminal || hctx.role == PlayerRole::Cop)) {
    const int cx = hctx.screenW / 2;
    const int cy = hctx.screenH / 2;
    DrawLine(cx - 8, cy, cx - 3, cy, Color{255, 240, 140, 220});
    DrawLine(cx + 3, cy, cx + 8, cy, Color{255, 240, 140, 220});
    DrawLine(cx, cy - 8, cx, cy - 3, Color{255, 240, 140, 220});
    DrawLine(cx, cy + 3, cx, cy + 8, Color{255, 240, 140, 220});
  }
}

void GameHud::DrawBottomStatus(
    const HudContext &hctx, const std::vector<ChatMessage> &chat,
    const std::vector<FloatingRewardPopup> &popups) const {
  const float boxY = static_cast<float>(hctx.screenH) - 84.0f;
  const Rectangle stBox{16.0f, boxY, 290.0f, 68.0f};
  DrawRectangleRec(stBox, kGlassBg);
  DrawRectangleLinesEx(stBox, 1.2f, kGlassBorder);

  Color roleCol{85, 175, 245, 255};
  if (hctx.role == PlayerRole::Criminal)
    roleCol = Color{240, 75, 88, 255};
  else if (hctx.role == PlayerRole::Cop)
    roleCol = Color{55, 115, 245, 255};

  DrawRectangle(26, static_cast<int>(boxY + 10), 110, 22, roleCol);
  DrawText(RoleDisplayName(hctx.role), 34, static_cast<int>(boxY + 15), 13,
           WHITE);

  if (hctx.inVehicle) {
    char spd[48];
    std::snprintf(spd, sizeof(spd), "%.0f km/h", std::fabs(hctx.vehicleSpeedKmh));
    DrawText(spd, 148, static_cast<int>(boxY + 14), 14,
             Color{250, 220, 95, 255});
  } else {
    const char *extra =
        (hctx.role == PlayerRole::Criminal && !hctx.maskVisible)
            ? "SEM MASCARA (PROCURADO)"
            : (hctx.firstPerson ? "CAM 1P"
                                : (hctx.rightShoulder ? "CAM 3P (DIR)"
                                                      : "CAM 3P (ESQ)"));
    DrawText(extra, 144, static_cast<int>(boxY + 15), 11,
             Color{215, 225, 238, 255});
  }

  const float hpFrac =
      std::clamp(hctx.playerHp / std::max(1.0f, hctx.playerMaxHp), 0.0f, 1.0f);
  DrawRectangle(26, static_cast<int>(boxY + 42), 268, 14,
                Color{32, 38, 50, 220});
  DrawRectangle(26, static_cast<int>(boxY + 42),
                static_cast<int>(268.0f * hpFrac), 14,
                Color{95, 225, 130, 255});
  DrawText("HP", 32, static_cast<int>(boxY + 43), 11, Color{15, 22, 18, 255});

  int cy = static_cast<int>(boxY) - 20;
  const int maxMsgs = std::min<int>(5, static_cast<int>(chat.size()));
  for (int i = 0; i < maxMsgs; ++i) {
    const auto &m = chat[chat.size() - 1 - static_cast<size_t>(i)];
    const std::string line = m.timestamp + " " + m.text;
    const int lw = MeasureText(line.c_str(), 12);
    DrawRectangle(16, cy - 3, lw + 14, 18, Color{12, 16, 24, 185});
    DrawText(line.c_str(), 22, cy, 12, m.color);
    cy -= 20;
  }

  // Barra de progresso de canalizacao (assalto/jammer)
  if (hctx.channelProgress > 0.01f) {
    const float bw = 280.0f;
    const float bx = (static_cast<float>(hctx.screenW) - bw) * 0.5f;
    const float by = static_cast<float>(hctx.screenH) - 165.0f;
    DrawRectangleRec({bx, by, bw, 18.0f}, Color{14, 18, 26, 230});
    DrawRectangleRec({bx + 2, by + 2, (bw - 4.0f) * hctx.channelProgress, 14.0f},
                     Color{250, 200, 65, 255});
    DrawRectangleLinesEx({bx, by, bw, 18.0f}, 1.2f, WHITE);
  }

  if (!hctx.contextTitle.empty()) {
    const int tw = std::max(MeasureText(hctx.contextTitle.c_str(), 14),
                            MeasureText(hctx.contextAction.c_str(), 13)) +
                   28;
    const Rectangle ctxBox{(static_cast<float>(hctx.screenW) - tw) * 0.5f,
                           static_cast<float>(hctx.screenH) - 135.0f,
                           static_cast<float>(tw), 48.0f};
    DrawRectangleRec(ctxBox, kGlassBg);
    DrawRectangleLinesEx(ctxBox, 1.4f, Color{250, 215, 85, 255});
    DrawText(hctx.contextTitle.c_str(), static_cast<int>(ctxBox.x + 14),
             static_cast<int>(ctxBox.y + 8), 14, WHITE);
    DrawText(hctx.contextAction.c_str(), static_cast<int>(ctxBox.x + 14),
             static_cast<int>(ctxBox.y + 26), 13, Color{250, 220, 95, 255});
  }

  int py = hctx.screenH - 60;
  for (const auto &p : popups) {
    const int pw = MeasureText(p.text.c_str(), 14);
    DrawRectangle(hctx.screenW - pw - 36, py - 4, pw + 22, 24,
                  Color{14, 18, 26, 215});
    DrawText(p.text.c_str(), hctx.screenW - pw - 25, py, 14, p.color);
    py -= 28;
  }
}

void GameHud::DrawLandmarkLabels(const HudContext &hctx,
                                 const ZoneManager &zones) const {
  const Vector3 camFwd =
      Vector3Normalize(Vector3Subtract(hctx.camera.target, hctx.camera.position));

  std::vector<Rectangle> placedRects;
  for (const auto &lm : zones.Landmarks()) {
    const Vector3 toLm = Vector3Subtract(lm.position, hctx.camera.position);
    const float dist = Vector3Length(toLm);
    if (dist > 135.0f || Vector3DotProduct(toLm, camFwd) <= 0.1f)
      continue;

    Vector2 sp = GetWorldToScreen(lm.position, hctx.camera);
    if (sp.x < 20.0f || sp.x > static_cast<float>(hctx.screenW) - 20.0f ||
        sp.y < 85.0f || sp.y > static_cast<float>(hctx.screenH) - 110.0f)
      continue;

    char buf[96];
    std::snprintf(buf, sizeof(buf), "%s (%.0fm)", lm.label.c_str(), dist);
    const int tw = MeasureText(buf, 12);
    Rectangle r{sp.x - tw * 0.5f - 6.0f, sp.y - 10.0f,
                static_cast<float>(tw) + 12.0f, 20.0f};
    r.x = std::clamp(r.x, 8.0f,
                     static_cast<float>(hctx.screenW) - r.width - 8.0f);

    for (int iter = 0; iter < 4; ++iter) {
      bool collided = false;
      for (const auto &prev : placedRects) {
        if (CheckCollisionRecs(r, prev)) {
          r.y -= 22.0f;
          collided = true;
        }
      }
      if (!collided)
        break;
    }
    placedRects.push_back(r);

    DrawRectangleRec(r, Color{12, 16, 24, 190});
    DrawRectangleLinesEx(r, 1.0f, lm.color);
    DrawText(buf, static_cast<int>(r.x + 6.0f), static_cast<int>(r.y + 4.0f),
             12, lm.color);
  }
}

void GameHud::DrawBankOverlay(const HudContext &hctx,
                              const SaveProfileV3 &profile,
                              HudActions &out) const {
  DrawRectangle(0, 0, hctx.screenW, hctx.screenH, Color{8, 10, 16, 175});
  const float w = 460.0f;
  const float h = 300.0f;
  const float x = (static_cast<float>(hctx.screenW) - w) * 0.5f;
  const float y = (static_cast<float>(hctx.screenH) - h) * 0.5f;

  DrawRectangleRec({x, y, w, h}, Color{16, 22, 32, 245});
  DrawRectangleLinesEx({x, y, w, h}, 1.5f, Color{90, 225, 145, 255});

  DrawText(hctx.atmOnlyMode ? "ATM - SAQUE BANCARIO"
                            : "LOOTY BAY BANK (PRESENCIAL)",
           static_cast<int>(x + 20), static_cast<int>(y + 18), 18, WHITE);

  char line1[128];
  std::snprintf(line1, sizeof(line1), "Conta: %s   |   Saldo Banco: %s",
                profile.hasBankAccount ? "ATIVA" : "NAO ABERTA",
                FormatCash(profile.bankBalance).c_str());
  DrawText(line1, static_cast<int>(x + 20), static_cast<int>(y + 52), 14,
           Color{130, 240, 165, 255});

  char line2[128];
  std::snprintf(line2, sizeof(line2), "Dinheiro Limpo: %s   |   Sujo: %s",
                FormatCash(profile.cleanCash).c_str(),
                FormatCash(profile.dirtyCash).c_str());
  DrawText(line2, static_cast<int>(x + 20), static_cast<int>(y + 76), 13,
           Color{225, 232, 245, 255});
  DrawText("Obs: Dinheiro sujo NAO pode ser depositado (lave no HUB ou Base).",
           static_cast<int>(x + 20), static_cast<int>(y + 98), 11,
           Color{245, 195, 95, 255});

  const Vector2 mouse = GetMousePosition();
  const bool clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

  auto drawBtn = [&](Rectangle r, const char *lbl, Color accent,
                     bool enabled) -> bool {
    const bool hov = enabled && CheckCollisionPointRec(mouse, r);
    DrawRectangleRec(r, !enabled ? Color{36, 40, 48, 200}
                                 : (hov ? Color{44, 62, 82, 255}
                                        : Color{24, 34, 48, 240}));
    DrawRectangleLinesEx(r, 1.4f, enabled ? accent : Color{75, 80, 92, 180});
    const int tw = MeasureText(lbl, 13);
    DrawText(lbl, static_cast<int>(r.x + (r.width - tw) * 0.5f),
             static_cast<int>(r.y + 11), 13,
             enabled ? WHITE : Color{125, 130, 140, 220});
    return hov && clicked;
  };

  if (!hctx.atmOnlyMode && !profile.hasBankAccount) {
    const bool canOpen = (hctx.role == PlayerRole::Civilian);
    if (drawBtn({x + 20, y + 132, w - 40, 38},
                canOpen ? "ABRIR CONTA NO LOOTY BAY BANK (CIVIL)"
                        : "APENAS CIVIS PODEM ABRIR CONTA",
                Color{95, 240, 150, 255}, canOpen)) {
      out.openBankAccount = true;
    }
  } else {
    if (!hctx.atmOnlyMode) {
      if (drawBtn({x + 20, y + 132, 200, 38}, "DEPOSITAR $5.000",
                  Color{95, 240, 150, 255},
                  profile.hasBankAccount && profile.cleanCash > 0)) {
        out.bankDepositAmount = 5000;
      }
      if (drawBtn({x + 240, y + 132, 200, 38}, "DEPOSITAR TUDO",
                  Color{95, 240, 150, 255},
                  profile.hasBankAccount && profile.cleanCash > 0)) {
        out.bankDepositAmount = profile.cleanCash;
      }
    }
    if (drawBtn({x + 20, y + 182, 200, 38}, "SACAR $5.000",
                Color{95, 195, 245, 255},
                profile.hasBankAccount && profile.bankBalance > 0)) {
      out.bankWithdrawAmount = 5000;
    }
    if (drawBtn({x + 240, y + 182, 200, 38}, "SACAR TUDO",
                Color{95, 195, 245, 255},
                profile.hasBankAccount && profile.bankBalance > 0)) {
      out.bankWithdrawAmount = profile.bankBalance;
    }
  }

  if (drawBtn({x + 150, y + 242, 160, 36}, "FECHAR [ESC]",
              Color{225, 115, 115, 255}, true)) {
    out.closeBank = true;
  }
}

void GameHud::DrawInventory3Col(const HudContext &hctx, const GameDatabase &db,
                                PlayerInventoryState &inv,
                                HudActions &out) const {
  DrawRectangle(0, 0, hctx.screenW, hctx.screenH, Color{8, 10, 16, 175});
  const float panelW =
      std::min(960.0f, static_cast<float>(hctx.screenW) - 60.0f);
  const float panelH =
      std::min(520.0f, static_cast<float>(hctx.screenH) - 80.0f);
  const float px = (static_cast<float>(hctx.screenW) - panelW) * 0.5f;
  const float py = (static_cast<float>(hctx.screenH) - panelH) * 0.5f;

  DrawRectangleRec({px, py, panelW, panelH}, Color{16, 20, 30, 245});
  DrawRectangleLinesEx({px, py, panelW, panelH}, 1.5f, kGlassBorder);
  DrawText("INVENTARIO TATICO (W x H)  -  [CTRL+CLIQUE] Transferir  |  [TAB/ESC] Fechar",
           static_cast<int>(px + 18), static_cast<int>(py + 14), 14, WHITE);

  const Vector2 mouse = GetMousePosition();
  const bool ctrlClick =
      (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) &&
      IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

  const float colW = (panelW - 60.0f) / 3.0f;
  const float gridY = py + 62.0f;
  const float gridH = panelH - 110.0f;

  DrawText("MOCHILA (6x8)", static_cast<int>(px + 18), static_cast<int>(py + 42),
           13, Color{150, 210, 255, 255});
  auto &vehGrid = hctx.vehicleTabCargo ? inv.vehicleCargo : inv.vehicleTrunk;
  DrawGridPanel({px + 18.0f, gridY, colW, gridH}, inv.bag, db, mouse, ctrlClick,
                &vehGrid, &inv);

  const float col2X = px + 30.0f + colW;
  DrawText("EQUIPAMENTO & COFRE (4x4)", static_cast<int>(col2X),
           static_cast<int>(py + 42), 13, Color{250, 215, 110, 255});
  DrawRectangleRec({col2X, gridY, colW, 115.0f}, Color{22, 26, 38, 220});
  DrawRectangleLinesEx({col2X, gridY, colW, 115.0f}, 1.0f, kGlassBorder);
  DrawText(("Mascara: " + inv.equipment.maskId).c_str(),
           static_cast<int>(col2X + 10), static_cast<int>(gridY + 12), 12, WHITE);
  DrawText(("Arma: " + inv.equipment.primaryWeapon).c_str(),
           static_cast<int>(col2X + 10), static_cast<int>(gridY + 34), 12, WHITE);
  DrawText(("Colete: " + inv.equipment.armorVest).c_str(),
           static_cast<int>(col2X + 10), static_cast<int>(gridY + 56), 12, WHITE);
  DrawText(("Mochila: " + inv.equipment.backpack).c_str(),
           static_cast<int>(col2X + 10), static_cast<int>(gridY + 78), 12, WHITE);

  DrawGridPanel({col2X, gridY + 130.0f, colW, gridH - 130.0f},
                inv.nightstandSafe, db, mouse, ctrlClick, &inv.bag, &inv);

  const float col3X = px + 42.0f + colW * 2.0f;
  DrawText(hctx.vehicleTabCargo ? "VEICULO: CARGA ([H] Trocar)"
                                : "VEICULO: PORTA-MALAS ([H] Trocar)",
           static_cast<int>(col3X), static_cast<int>(py + 42), 13,
           Color{120, 235, 165, 255});
  DrawGridPanel({col3X, gridY, colW, gridH}, vehGrid, db, mouse, ctrlClick,
                &inv.bag, &inv);

  const Rectangle takeBtn{col3X, py + panelH - 38.0f, 150.0f, 28.0f};
  const bool takeHov = CheckCollisionPointRec(mouse, takeBtn);
  DrawRectangleRec(takeBtn, takeHov ? Color{52, 130, 88, 255}
                                    : Color{36, 92, 64, 240});
  DrawText("PEGAR TUDO [E]", static_cast<int>(takeBtn.x + 18),
           static_cast<int>(takeBtn.y + 8), 12, WHITE);
  if (takeHov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    out.takeAllFromVehicle = true;
  }
}

HudActions GameHud::Render(const HudContext &hctx, const GameDatabase &db,
                           const SaveProfileV3 &profile,
                           PlayerInventoryState &inv, const ZoneManager &zones,
                           const LootyBaySim *lootySim,
                           const std::vector<FloatingRewardPopup> &popups,
                           const std::vector<ChatMessage> &chat) const {
  HudActions out{};
  // Vinheta tatica sutil de game-feel quando Criminal ou Alerta Global ativo
  if (hctx.globalAlarmActive || hctx.role == PlayerRole::Criminal) {
    const Color vig = hctx.globalAlarmActive ? Color{220, 35, 55, 55}
                                             : Color{180, 35, 50, 32};
    DrawRectangle(0, 0, hctx.screenW, 10, vig);
    DrawRectangle(0, hctx.screenH - 10, hctx.screenW, 10, vig);
    DrawRectangle(0, 0, 10, hctx.screenH, vig);
    DrawRectangle(hctx.screenW - 10, 0, 10, hctx.screenH, vig);
  }
  DrawLandmarkLabels(hctx, zones);
  DrawTopBars(hctx, profile, zones);
  if (lootySim && zones.ActiveZone() == ZoneId::LootyBay) {
    DrawLootyBayMinimap(hctx, *lootySim);
  }
  DrawBottomStatus(hctx, chat, popups);
  DrawHotbar(hctx, inv);

  if (hctx.inventoryOpen) {
    DrawInventory3Col(hctx, db, inv, out);
  } else if (hctx.bankOpen) {
    DrawBankOverlay(hctx, profile, out);
  }
  return out;
}

} // namespace grimor
