#include "game_hud.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

namespace grimor {

namespace {

constexpr Color kGlassBg{14, 16, 23, 208};
constexpr Color kGlassBgHover{26, 30, 44, 225};
constexpr Color kGlassBorder{65, 76, 102, 220};
constexpr Color kAccentLime{165, 235, 75, 255};
constexpr Color kManaBlue{70, 195, 255, 255};
constexpr Color kManaViolet{175, 95, 255, 255};

void DrawIconFit(const Texture2D *tex, Rectangle dst, Color tint = WHITE) {
  if (!tex || tex->id == 0)
    return;
  const Rectangle src{0.0f, 0.0f, static_cast<float>(tex->width),
                      static_cast<float>(tex->height)};
  DrawTexturePro(*tex, src, dst, {0.0f, 0.0f}, 0.0f, tint);
}

void DrawGridPanel(Rectangle area, GridInventory &grid, const GameDatabase &db,
                   Vector2 mouse, bool ctrlClick, GridInventory *transferDst,
                   PlayerInventoryState *invState,
                   const std::function<const Texture2D *(const std::string &)> &iconLookup) {
  const float cellW = area.width / static_cast<float>(grid.Cols());
  const float cellH = area.height / static_cast<float>(grid.Rows());

  // Grade vazia com X sutil (fiel à Img 5)
  for (int y = 0; y < grid.Rows(); ++y) {
    for (int x = 0; x < grid.Cols(); ++x) {
      const Rectangle c{area.x + x * cellW + 1.0f, area.y + y * cellH + 1.0f,
                        cellW - 2.0f, cellH - 2.0f};
      DrawRectangleRec(c, Color{20, 23, 32, 185});
      DrawRectangleLinesEx(c, 1.0f, Color{42, 48, 64, 160});
      DrawLine(static_cast<int>(c.x + 8), static_cast<int>(c.y + 8),
               static_cast<int>(c.x + c.width - 8),
               static_cast<int>(c.y + c.height - 8), Color{45, 50, 65, 90});
      DrawLine(static_cast<int>(c.x + c.width - 8), static_cast<int>(c.y + 8),
               static_cast<int>(c.x + 8), static_cast<int>(c.y + c.height - 8),
               Color{45, 50, 65, 90});
    }
  }

  // Itens multi-célula WxH com destaque de raridade
  int transferIdx = -1;
  for (size_t i = 0; i < grid.Items().size(); ++i) {
    const auto &inst = grid.Items()[i];
    const ItemDef *def = db.FindItem(inst.itemId);
    const Color rCol = def ? RarityColor(def->rarity) : Color{140, 145, 160, 255};
    const Rectangle r{area.x + inst.x * cellW + 2.0f,
                      area.y + inst.y * cellH + 2.0f,
                      inst.w * cellW - 4.0f, inst.h * cellH - 4.0f};
    const bool hov = CheckCollisionPointRec(mouse, r);
    const Color fill{rCol.r, rCol.g, rCol.b, static_cast<unsigned char>(hov ? 135 : 85)};
    DrawRectangleRec(r, fill);
    DrawRectangleLinesEx(r, hov ? 2.0f : 1.0f, rCol);

    if (def) {
      if (const Texture2D *ico = iconLookup ? iconLookup(def->id) : nullptr) {
        const float sz = std::min(r.width, r.height) - 8.0f;
        const Rectangle ir{r.x + (r.width - sz) * 0.5f,
                           r.y + (r.height - sz) * 0.5f, sz, sz};
        DrawIconFit(ico, ir, Color{255, 255, 255, 230});
      }
      char shortName[16]{};
      std::snprintf(shortName, sizeof(shortName), "%.11s",
                    def->displayName.c_str());
      DrawText(shortName, static_cast<int>(r.x + 4), static_cast<int>(r.y + 4),
               10, WHITE);
    }
    if (inst.count > 1) {
      char cnt[16];
      std::snprintf(cnt, sizeof(cnt), "x%d", inst.count);
      DrawText(cnt, static_cast<int>(r.x + r.width - 22),
               static_cast<int>(r.y + r.height - 14), 11, WHITE);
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
  const auto dir = assetsRoot / "icons";
  auto loadIf = [&](const char *name) -> Texture2D {
    const auto p = dir / name;
    if (!std::filesystem::exists(p))
      return Texture2D{};
    Texture2D t = LoadTexture(p.string().c_str());
    if (t.id != 0)
      SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    return t;
  };
  icons_.gem = loadIf("gem.png");
  icons_.gold = loadIf("gold.png");
  icons_.grimoire = loadIf("grimoire.png");
  icons_.potion = loadIf("potion.png");
  icons_.relic = loadIf("relic.png");
  icons_.rune = loadIf("rune.png");
  icons_.canister = loadIf("icon_canister.jpg");
  icons_.antimagic = loadIf("icon_antimagic.jpg");
  icons_.fire = loadIf("icon_fire.jpg");
  icons_.gravity = loadIf("icon_gravity.jpg");
}

void GameHud::Shutdown() {
  auto unloadIf = [](Texture2D &t) {
    if (t.id != 0) {
      UnloadTexture(t);
      t = Texture2D{};
    }
  };
  unloadIf(icons_.gem);
  unloadIf(icons_.gold);
  unloadIf(icons_.grimoire);
  unloadIf(icons_.potion);
  unloadIf(icons_.relic);
  unloadIf(icons_.rune);
  unloadIf(icons_.canister);
  unloadIf(icons_.antimagic);
  unloadIf(icons_.fire);
  unloadIf(icons_.gravity);
}

const Texture2D *GameHud::ResolveItemIcon(const std::string &itemId) const {
  if (itemId == "mana_canister") return &icons_.canister;
  if (itemId == "mana_potion" || itemId == "ether_vial") return &icons_.potion;
  if (itemId == "forbidden_page") return &icons_.grimoire;
  if (itemId == "seal_catalyst") return &icons_.rune;
  if (itemId == "runic_ring") return &icons_.gem;
  if (itemId.find("gold") != std::string::npos) return &icons_.gold;
  return &icons_.relic;
}

const Texture2D *GameHud::ResolveAttributeIcon(MagicAttribute attr) const {
  switch (attr) {
  case MagicAttribute::Fire: return &icons_.fire;
  case MagicAttribute::Gravity: return &icons_.gravity;
  case MagicAttribute::AntiMagic: return &icons_.antimagic;
  case MagicAttribute::Darkness: return &icons_.antimagic;
  case MagicAttribute::Spatial: return &icons_.rune;
  case MagicAttribute::Wind: return &icons_.gem;
  case MagicAttribute::Water: return &icons_.potion;
  case MagicAttribute::Paint: return &icons_.relic;
  case MagicAttribute::Chains: return &icons_.gold;
  }
  return &icons_.grimoire;
}

HudActions GameHud::Render(const HudContext &hctx, const GameDatabase &db,
                           const PlayerMagicState &magic,
                           PlayerInventoryState &inv, const VesperaWorld &world,
                           const std::vector<FloatingRewardPopup> &popups,
                           const std::vector<ChatMessage> &chat,
                           Vector3 vehiclePos) const {
  HudActions actions;

  DrawMinimap(hctx, world, vehiclePos);
  const Vector3 objPos =
      (world.ActiveZone() == WorldZone::Vespera)
          ? world.Vault().position
          : ((world.ActiveZone() == WorldZone::ContainmentCloister)
                 ? world.Cloister().pillarPos
                 : world.LecternPos());
  DrawCompass(hctx, objPos);

  // Banner inclinado do Claustro de Contenção (fiel à Img 2: substitui JAIL TIME!)
  if (world.ActiveZone() == WorldZone::ContainmentCloister) {
    const auto &cl = world.Cloister();
    const char *gradeRom =
        (cl.sealGrade == 1) ? "I" : ((cl.sealGrade == 2) ? "II" : "III");
    char bbuf[96];
    std::snprintf(bbuf, sizeof(bbuf),
                  "SELO DE CONTENCAO — GRAU %s  |  RUNAS: %d/%d", gradeRom,
                  cl.runesCollected, cl.runesRequired);
    const Rectangle ban = engine::HudRenderer::ResolveAnchoredRect(
        engine::UIAnchor::TopCenter, 0, 56, 390, 30, hctx.screenW,
        hctx.screenH);
    engine::HudRenderer::DrawPanel(ban, Color{24, 14, 20, 232},
                                   Color{240, 55, 80, 255}, 2.0f);
    DrawText(bbuf, static_cast<int>(ban.x + 18), static_cast<int>(ban.y + 8),
             14, Color{255, 225, 230, 255});
  } else if (world.ActiveZone() == WorldZone::GrimoireTower) {
    const Rectangle ban = engine::HudRenderer::ResolveAnchoredRect(
        engine::UIAnchor::TopCenter, 0, 56, 310, 26, hctx.screenW,
        hctx.screenH);
    engine::HudRenderer::DrawPanel(ban, Color{18, 16, 32, 225}, kManaViolet,
                                   1.5f);
    DrawText("TORRE DOS GRIMORIOS — HUB SEGURO", static_cast<int>(ban.x + 22),
             static_cast<int>(ban.y + 6), 13, Color{220, 210, 255, 255});
  } else if (world.ActiveZone() == WorldZone::Hideout) {
    const Rectangle ban = engine::HudRenderer::ResolveAnchoredRect(
        engine::UIAnchor::TopCenter, 0, 56, 340, 26, hctx.screenW,
        hctx.screenH);
    engine::HudRenderer::DrawPanel(ban, Color{14, 24, 24, 225},
                                   Color{75, 245, 195, 255}, 1.5f);
    DrawText("ESCONDERIJO — ALTAR DE PURIFICACAO (100%)",
             static_cast<int>(ban.x + 14), static_cast<int>(ban.y + 6), 12,
             Color{175, 255, 225, 255});
  }

  // Topo-direito: Saldo de Éter + Estágio + Modo de Câmera
  {
    const Rectangle pill = engine::HudRenderer::ResolveAnchoredRect(
        engine::UIAnchor::TopRight, -16, 14, 240, 32, hctx.screenW,
        hctx.screenH);
    engine::HudRenderer::DrawPanel(pill, kGlassBg, kGlassBorder, 1.0f);
    char buf[96];
    std::snprintf(buf, sizeof(buf), "$ %d  |  Est. %d  |  %s",
                  inv.purifiedEther, inv.magicStage,
                  hctx.firstPerson
                      ? "1P"
                      : (hctx.rightShoulder ? "3P Dir" : "3P Esq"));
    DrawText(buf, static_cast<int>(pill.x + 10), static_cast<int>(pill.y + 9),
             13, Color{230, 238, 250, 255});
  }

  DrawBottomLeftStatus(hctx, magic, chat);
  DrawBottomRightHotbar(hctx, db, magic, popups);

  if (!hctx.inventoryOpen && !hctx.grimoireScreenOpen && !hctx.runographerOpen &&
      !hctx.bankOpen) {
    DrawWorldMarkers(hctx, world);

    // Retícula central limpa
    const int cx = hctx.screenW / 2;
    const int cy = hctx.screenH / 2;
    const Color retCol = (hctx.role == PlayerRole::Outlaw)
                             ? Color{240, 245, 255, 210}
                             : Color{150, 165, 190, 150};
    DrawCircleLines(cx, cy, 3.0f, retCol);

    // Velocímetro compacto ao dirigir
    if (hctx.inVehicle) {
      char spd[32];
      std::snprintf(spd, sizeof(spd), "%.0f KM/H", std::fabs(hctx.vehicleSpeedKmh));
      DrawText(spd, cx - 36, hctx.screenH - 96, 20, kManaBlue);
    }
  }

  if (hctx.inventoryOpen) {
    DrawInventory3Col(hctx, db, inv, actions);
  }
  if (hctx.grimoireScreenOpen) {
    DrawGrimoireOverlay(hctx, db, magic, actions);
  }
  if (hctx.runographerOpen) {
    DrawRunographerOverlay(hctx, db, magic, world, actions);
  }
  if (hctx.bankOpen) {
    DrawBankOverlay(hctx, inv, actions);
  }
  if (hctx.netMenuOpen) {
    DrawRectangle(0, 0, hctx.screenW, hctx.screenH, Color{6, 8, 14, 165});
    const Rectangle np = engine::HudRenderer::ResolveAnchoredRect(
        engine::UIAnchor::Center, 0, 0, 420, 230, hctx.screenW, hctx.screenH);
    engine::HudRenderer::DrawPanel(np, kGlassBg, kManaBlue, 2.0f);
    DrawText("MULTIPLAYER LAN / ESQUADRAO (UDP)", static_cast<int>(np.x + 20),
             static_cast<int>(np.y + 18), 15, WHITE);
    const char *st = hctx.netConnected
                         ? (hctx.netIsHost ? "Status: HOST ATIVO (porta 7777)"
                                           : "Status: CONECTADO A 127.0.0.1:7777")
                         : "Status: Offline (Solo)";
    DrawText(st, static_cast<int>(np.x + 20), static_cast<int>(np.y + 50), 13,
             kManaBlue);
    const Vector2 mouse = GetMousePosition();
    const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (!hctx.netConnected) {
      if (engine::HudRenderer::DrawButton({np.x + 20, np.y + 92, 180, 34},
                                          "Hospedar (:7777)", 12,
                                          Color{28, 48, 38, 230}, kGlassBgHover,
                                          kAccentLime, WHITE, mouse, click)) {
        actions.startHost = true;
      }
      if (engine::HudRenderer::DrawButton({np.x + 216, np.y + 92, 180, 34},
                                          "Entrar 127.0.0.1", 12,
                                          Color{28, 38, 56, 230}, kGlassBgHover,
                                          kManaBlue, WHITE, mouse, click)) {
        actions.joinLocalhost = true;
      }
    } else {
      if (engine::HudRenderer::DrawButton({np.x + 20, np.y + 92, 180, 34},
                                          "Desconectar", 12,
                                          Color{68, 28, 34, 230}, kGlassBgHover,
                                          RED, WHITE, mouse, click)) {
        actions.disconnectNet = true;
      }
    }
    DrawText("Pressione [N] ou [ESC] para fechar", static_cast<int>(np.x + 20),
             static_cast<int>(np.y + np.height - 26), 12,
             Color{180, 190, 210, 220});
  }
  if (hctx.helpOpen) {
    const Rectangle hr = engine::HudRenderer::ResolveAnchoredRect(
        engine::UIAnchor::Center, 0, 0, 440, 270, hctx.screenW, hctx.screenH);
    engine::HudRenderer::DrawPanel(hr, Color{12, 14, 22, 235}, kManaViolet, 2.0f);
    DrawText("GRIMOR HEIST — CONTROLES (MARCO 1)", static_cast<int>(hr.x + 18),
             static_cast<int>(hr.y + 16), 16, WHITE);
    const char *lines[] = {
        "WASD / Shift / Espaço : Mover, Correr, Pular (ou Dirigir)",
        "V : Alternar 1a / 3a Pessoa   |   C : Trocar Ombro (Esq/Dir)",
        "1-4 ou Clique Esq : Conjurar Páginas do Grimório",
        "F : Ativar/Desativar Mana Skin (Escudo Azul)",
        "J : Ativar/Desativar Véu (Cidadão <-> Fora-da-Lei)",
        "E : Interagir (Veículo / Cofre / Canalizar / Receptador $)",
        "Q : Render-se (Mãos ao Alto)   |   TAB : Inventário 3 Colunas",
        "B : Tela do Grimório (Trocar Fogo/Vento/Gravidade/Anti-Magia)",
        "K : Fechar esta ajuda   |   ESC : Sair",
    };
    for (int i = 0; i < 9; ++i) {
      DrawText(lines[i], static_cast<int>(hr.x + 18),
               static_cast<int>(hr.y + 48 + i * 22), 13,
               Color{210, 220, 235, 255});
    }
  }

  return actions;
}

void GameHud::DrawMinimap(const HudContext &hctx, const VesperaWorld &world,
                          Vector3 vehiclePos) const {
  // Telemetria acima do minimapa (Img 1-5)
  char tel[64];
  std::snprintf(tel, sizeof(tel), "FPS: %d  PING: 0MS  LOSS: 0%%", hctx.fps);
  DrawText(tel, 14, 8, 11, Color{205, 215, 230, 220});

  const Rectangle mm{14.0f, 24.0f, 148.0f, 148.0f};
  const bool alert = world.Vault().alarmActive || hctx.saturationLevel >= 3;
  const float pulse = 0.5f + 0.5f * std::sin(hctx.timeSec * 7.0f);
  const Color border =
      alert ? Color{255, static_cast<unsigned char>(45 + pulse * 60), 65, 255}
            : kGlassBorder;
  engine::HudRenderer::DrawPanel(mm, Color{16, 19, 28, 220}, border,
                                 alert ? 2.5f : 1.0f);

  const Vector2 center{mm.x + mm.width * 0.5f, mm.y + mm.height * 0.5f};
  constexpr float kScale = 1.6f; // pixels por metro
  auto worldToMap = [&](Vector3 wp) -> Vector2 {
    const float dx = (wp.x - hctx.playerPos.x) * kScale;
    const float dz = (wp.z - hctx.playerPos.z) * kScale;
    return Vector2{std::clamp(center.x + dx, mm.x + 6, mm.x + mm.width - 6),
                   std::clamp(center.y + dz, mm.y + 6, mm.y + mm.height - 6)};
  };

  // Ruas estilizadas
  DrawLine(static_cast<int>(mm.x + 4), static_cast<int>(center.y),
           static_cast<int>(mm.x + mm.width - 4), static_cast<int>(center.y),
           Color{38, 44, 62, 180});
  DrawLine(static_cast<int>(center.x), static_cast<int>(mm.y + 4),
           static_cast<int>(center.x), static_cast<int>(mm.y + mm.height - 4),
           Color{38, 44, 62, 180});

  // Cofre do Empório (roxo/verde)
  const Vector2 vp = worldToMap(world.Vault().position);
  DrawRectangle(static_cast<int>(vp.x - 4), static_cast<int>(vp.y - 4), 8, 8,
                world.Vault().sealed ? kManaViolet : kAccentLime);

  // Receptador ($)
  const Vector2 fp = worldToMap(world.FencePosition());
  DrawText("$", static_cast<int>(fp.x - 3), static_cast<int>(fp.y - 6), 13,
           Color{75, 245, 145, 255});

  // Veículo Rúnico
  const Vector2 cp = worldToMap(vehiclePos);
  DrawRectangle(static_cast<int>(cp.x - 3), static_cast<int>(cp.y - 3), 6, 6,
                kManaBlue);

  // Inquisidores
  for (const auto &inq : world.Inquisitors()) {
    if (inq.hp <= 0.0f)
      continue;
    const Vector2 ip = worldToMap(inq.position);
    DrawCircleV(ip, 3.5f, inq.alerted ? RED : Color{90, 165, 255, 255});
  }

  // Seta do jogador no centro
  DrawCircleV(center, 4.5f, kAccentLime);
}

void GameHud::DrawCompass(const HudContext &hctx, Vector3 objectivePos) const {
  const float cx = hctx.screenW * 0.5f;
  const char *dirs[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  float yaw = std::fmod(hctx.cameraYawDeg, 360.0f);
  if (yaw < 0.0f)
    yaw += 360.0f;

  DrawRectangle(static_cast<int>(cx - 150), 10, 300, 22, Color{10, 12, 18, 120});
  for (int i = 0; i < 8; ++i) {
    const float deg = static_cast<float>(i * 45);
    float diff = deg - yaw;
    while (diff > 180.0f) diff -= 360.0f;
    while (diff < -180.0f) diff += 360.0f;
    if (std::fabs(diff) <= 75.0f) {
      const int x = static_cast<int>(cx + diff * 1.9f);
      DrawText(dirs[i], x - 6, 14, 13,
               (i % 2 == 0) ? WHITE : Color{165, 175, 195, 200});
    }
  }
  DrawLine(static_cast<int>(cx), 8, static_cast<int>(cx), 14, kAccentLime);

  // Distância até o Empório/Cofre logo abaixo da bússola (Img 5)
  const int distM = static_cast<int>(Vector3Distance(hctx.playerPos, objectivePos));
  char dbuf[32];
  std::snprintf(dbuf, sizeof(dbuf), "%d m", distM);
  const Rectangle tag{cx - 28.0f, 35.0f, 56.0f, 18.0f};
  DrawRectangleRec(tag, Color{235, 185, 45, 220});
  DrawText(dbuf, static_cast<int>(tag.x + 12), static_cast<int>(tag.y + 3), 12,
           BLACK);
}

void GameHud::DrawBottomLeftStatus(const HudContext &hctx,
                                   const PlayerMagicState &magic,
                                   const std::vector<ChatMessage> &chat) const {
  const float baseX = 16.0f;
  const float baseY = static_cast<float>(hctx.screenH) - 56.0f;

  // Lista do Esquadrão (até 3 magos com bolinha colorida + coroa, fiel à Img 4!)
  for (size_t si = 0; si < hctx.squad.size() && si < 3; ++si) {
    const auto &m = hctx.squad[si];
    const float sy = baseY - 38.0f - static_cast<float>(si) * 24.0f;
    DrawCircle(static_cast<int>(baseX + 5), static_cast<int>(sy + 5), 4.0f,
               m.dotColor);
    std::string nm = m.name + (m.isLeader ? " *" : "");
    DrawText(nm.c_str(), static_cast<int>(baseX + 14), static_cast<int>(sy - 1),
             11, WHITE);
    engine::HudRenderer::DrawBar({baseX + 14, sy + 12, 120, 4},
                                 m.hp / std::max(1.0f, m.maxHp),
                                 Color{230, 235, 240, 220},
                                 Color{26, 28, 38, 180}, Color{0, 0, 0, 0});
  }

  // Chat transparente acima do esquadrão (Img 4 & 5)
  const int maxShow = std::min<int>(5, static_cast<int>(chat.size()));
  for (int i = 0; i < maxShow; ++i) {
    const auto &msg = chat[chat.size() - static_cast<size_t>(maxShow - i)];
    const int cy = static_cast<int>(baseY - 190.0f + i * 16.0f);
    std::string line = msg.timestamp + " " + msg.text;
    DrawText(line.c_str(), static_cast<int>(baseX), cy, 12, msg.color);
  }

  // Nome + Barra Vida + Barra Mana Skin (azul) + Barra Mana (violeta)
  DrawText("Vespera_Mage", static_cast<int>(baseX), static_cast<int>(baseY - 16),
           13, WHITE);
  engine::HudRenderer::DrawBar({baseX, baseY, 175.0f, 6.0f},
                               hctx.playerHp / std::max(1.0f, hctx.playerMaxHp),
                               Color{235, 240, 245, 255}, Color{30, 34, 46, 200},
                               Color{0, 0, 0, 0});
  engine::HudRenderer::DrawBar(
      {baseX, baseY + 9.0f, 175.0f, 5.0f},
      magic.manaSkinHp / std::max(1.0f, magic.manaSkinMax), kManaBlue,
      Color{24, 30, 44, 190}, Color{0, 0, 0, 0});
  if (magic.maxMana > 0.0f) {
    engine::HudRenderer::DrawBar({baseX, baseY + 17.0f, 175.0f, 5.0f},
                                 magic.mana / magic.maxMana, kManaViolet,
                                 Color{24, 24, 42, 190}, Color{0, 0, 0, 0});
  } else {
    DrawText("ANTI-MAGIA (0 MANA)", static_cast<int>(baseX),
             static_cast<int>(baseY + 16), 10, Color{240, 65, 85, 255});
  }

  // Badges circulares ao lado direito das barras: [J] Véu + Saturação + Bounty (Img 1)
  const float bx = baseX + 195.0f;
  const Color veilCol = (hctx.role == PlayerRole::Outlaw)
                            ? Color{230, 55, 85, 255}
                            : Color{120, 130, 150, 220};
  DrawCircle(static_cast<int>(bx), static_cast<int>(baseY + 8), 14.0f, kGlassBg);
  DrawCircleLines(static_cast<int>(bx), static_cast<int>(baseY + 8), 14.0f, veilCol);
  DrawText(hctx.role == PlayerRole::Outlaw ? "V" : "C",
           static_cast<int>(bx - 4), static_cast<int>(baseY + 2), 13, veilCol);
  DrawText("J", static_cast<int>(bx - 3), static_cast<int>(baseY + 25), 10,
           Color{180, 190, 210, 220});

  if (hctx.saturationLevel > 0) {
    char sat[32];
    const int bonus = hctx.saturationLevel * 50;
    std::snprintf(sat, sizeof(sat), "lvl.%d +%d%%", hctx.saturationLevel, bonus);
    const Rectangle sp{bx + 22.0f, baseY - 2.0f, 88.0f, 20.0f};
    DrawRectangleRec(sp, Color{235, 195, 45, 230});
    DrawText(sat, static_cast<int>(sp.x + 6), static_cast<int>(sp.y + 4), 12,
             BLACK);
  }
  if (hctx.bountyCount > 0) {
    char bnt[16];
    std::snprintf(bnt, sizeof(bnt), "B:%d", hctx.bountyCount);
    DrawCircle(static_cast<int>(bx + 126), static_cast<int>(baseY + 8), 13.0f,
               Color{200, 35, 55, 235});
    DrawText(bnt, static_cast<int>(bx + 116), static_cast<int>(baseY + 2), 11,
             WHITE);
  }
  if (magic.manaZoneActive) {
    DrawText("MANA ZONE ATIVA", static_cast<int>(bx + 150),
             static_cast<int>(baseY + 2), 12, kManaBlue);
  } else if (hctx.role == PlayerRole::Inquisitor &&
             !hctx.inquisitorRankName.empty()) {
    std::string rlbl = "ORDEM: " + hctx.inquisitorRankName;
    DrawText(rlbl.c_str(), static_cast<int>(bx + 24),
             static_cast<int>(baseY + 2), 12, Color{110, 185, 255, 255});
  }
}

void GameHud::DrawBottomRightHotbar(
    const HudContext &hctx, const GameDatabase &db,
    const PlayerMagicState &magic,
    const std::vector<FloatingRewardPopup> &popups) const {
  const GrimoireDef *g = db.Grimoires().empty()
                             ? nullptr
                             : &db.Grimoires()[static_cast<size_t>(
                                   std::clamp(magic.grimoireIndex, 0,
                                              static_cast<int>(db.Grimoires().size()) - 1))];

  // Popups flutuantes (+Éter / +Essência) à direita (Img 4)
  for (size_t i = 0; i < popups.size(); ++i) {
    const int py = hctx.screenH - 175 - static_cast<int>(i) * 22;
    DrawText(popups[i].text.c_str(), hctx.screenW - 260, py, 14,
             popups[i].color);
  }

  // 2 micro-atalhos verticais na borda direita: [B] Grimório, [K] Ajuda (Img 1-3)
  const float rx = static_cast<float>(hctx.screenW - 36);
  const float ry = static_cast<float>(hctx.screenH - 130);
  engine::HudRenderer::DrawPanel({rx, ry, 24, 24}, kGlassBg, kGlassBorder, 1.0f);
  DrawText("B", static_cast<int>(rx + 8), static_cast<int>(ry + 6), 12, WHITE);
  engine::HudRenderer::DrawPanel({rx, ry + 30, 24, 24}, kGlassBg, kGlassBorder, 1.0f);
  DrawText("K", static_cast<int>(rx + 8), static_cast<int>(ry + 36), 12, WHITE);

  // Hotbar assimétrica: Slots 1-2 largos (96px) + Slots 3-6 compactos (46px) + [TAB] (Img 1 & 3)
  const float widths[6] = {96.0f, 96.0f, 46.0f, 46.0f, 46.0f, 46.0f};
  const float gap = 5.0f;
  float totalW = 46.0f; // [TAB]
  for (float w : widths)
    totalW += w + gap;

  float curX = static_cast<float>(hctx.screenW) - totalW - 16.0f;
  const float y = static_cast<float>(hctx.screenH) - 58.0f;

  for (int i = 0; i < 6; ++i) {
    const Rectangle r{curX, y, widths[i], 42.0f};
    const bool active = (i == hctx.activeHotbarSlot);
    const Color accent = (g && i < 4) ? g->emissiveColor : kGlassBorder;
    engine::HudRenderer::DrawPanel(r, kGlassBg, active ? kAccentLime : accent,
                                   active ? 2.0f : 1.0f);

    if (i < 4 && g) {
      if (const Texture2D *attrIco = ResolveAttributeIcon(g->attribute)) {
        const float isz = 24.0f;
        DrawIconFit(attrIco,
                    {r.x + r.width - isz - 4.0f, r.y + (r.height - isz) * 0.5f,
                     isz, isz},
                    Color{255, 255, 255, 215});
      }
      if (const SpellDef *sp = db.FindSpell(g->pages[static_cast<size_t>(i)])) {
        char nm[16]{};
        std::snprintf(nm, sizeof(nm), i < 2 ? "%.10s" : "%.4s",
                      sp->displayName.c_str());
        DrawText(nm, static_cast<int>(r.x + 5), static_cast<int>(r.y + 6), 11,
                 WHITE);
        const float cd = magic.slotCooldowns[static_cast<size_t>(i)];
        if (cd > 0.0f) {
          char cdb[16];
          std::snprintf(cdb, sizeof(cdb), "%.1fs", cd);
          DrawRectangleRec(r, Color{10, 12, 18, 150});
          DrawText(cdb, static_cast<int>(r.x + 8), static_cast<int>(r.y + 15),
                   12, Color{255, 195, 70, 255});
        }
      }
    } else if (i == 4) {
      DrawIconFit(&icons_.potion, {r.x + 9, r.y + 6, 28, 28},
                  Color{120, 210, 255, 235});
      DrawText("MANA", static_cast<int>(r.x + 8), static_cast<int>(r.y + 30),
               9, kManaBlue);
    } else if (i == 5) {
      DrawIconFit(&icons_.potion, {r.x + 9, r.y + 6, 28, 28},
                  Color{165, 255, 140, 235});
      DrawText("CURA", static_cast<int>(r.x + 9), static_cast<int>(r.y + 30),
               9, kAccentLime);
    }

    char num[4];
    std::snprintf(num, sizeof(num), "%d", i + 1);
    DrawText(num, static_cast<int>(r.x + r.width * 0.5f - 3),
             static_cast<int>(r.y + r.height + 2), 10,
             Color{185, 195, 210, 220});
    curX += widths[i] + gap;
  }

  // Botão [TAB] Bolsa
  engine::HudRenderer::DrawPanel({curX, y, 42.0f, 42.0f}, kGlassBg, kGlassBorder,
                                 1.0f);
  DrawText("BAG", static_cast<int>(curX + 8), static_cast<int>(y + 14), 11,
           WHITE);
  DrawText("TAB", static_cast<int>(curX + 9), static_cast<int>(y + 44), 10,
           Color{185, 195, 210, 220});
}

void GameHud::DrawWorldMarkers(const HudContext &hctx,
                               const VesperaWorld &world) const {
  // 1. Marcadores 3D->2D por zona
  Vector2 sc{};
  if (world.ActiveZone() == WorldZone::Vespera) {
    const Vector3 vaultTop = Vector3Add(world.Vault().position, {0, 2.0f, 0});
    if (engine::HudRenderer::ProjectWorldToScreen(vaultTop, hctx.camera,
                                                  hctx.screenW, hctx.screenH,
                                                  sc)) {
      const int mins = static_cast<int>(world.Vault().timerSec) / 60;
      const int secs = static_cast<int>(world.Vault().timerSec) % 60;
      char tbuf[32];
      std::snprintf(tbuf, sizeof(tbuf), "%02d:%02d", mins, secs);
      engine::HudRenderer::DrawPanel(
          {sc.x - 30, sc.y - 24, 60, 22}, Color{15, 17, 24, 215},
          world.Vault().sealed ? kManaViolet : kAccentLime, 1.5f);
      DrawText(tbuf, static_cast<int>(sc.x - 19), static_cast<int>(sc.y - 19),
               13, WHITE);
    }
    if (engine::HudRenderer::ProjectWorldToScreen(
            Vector3Add(world.TowerPortalPos(), {0, 3.6f, 0}), hctx.camera,
            hctx.screenW, hctx.screenH, sc)) {
      DrawText("TORRE DOS GRIMORIOS", static_cast<int>(sc.x - 68),
               static_cast<int>(sc.y - 10), 12, kManaViolet);
    }
  } else {
    // Ícone flutuante sobre o NPC Runógrafo (Img 2)
    if (engine::HudRenderer::ProjectWorldToScreen(
            Vector3Add(world.Cloister().runographerPos, {0, 2.55f, 0}),
            hctx.camera, hctx.screenW, hctx.screenH, sc)) {
      engine::HudRenderer::DrawPanel({sc.x - 46, sc.y - 22, 92, 22},
                                     Color{24, 18, 36, 225}, kManaViolet, 1.5f);
      DrawText("RUNOGRAFO", static_cast<int>(sc.x - 38),
               static_cast<int>(sc.y - 17), 12, WHITE);
    }
    if (world.ActiveZone() == WorldZone::GrimoireTower &&
        engine::HudRenderer::ProjectWorldToScreen(
            Vector3Add(world.BankPos(), {0, 2.3f, 0}), hctx.camera,
            hctx.screenW, hctx.screenH, sc)) {
      DrawText("BANCO", static_cast<int>(sc.x - 22),
               static_cast<int>(sc.y - 12), 13, Color{75, 240, 165, 255});
    }
  }

  // 2. Nomes dos Inquisidores em 3D->2D (Img 2)
  for (const auto &inq : world.Inquisitors()) {
    if (inq.hp <= 0.0f)
      continue;
    if (engine::HudRenderer::ProjectWorldToScreen(
            Vector3Add(inq.position, {0, 2.35f, 0}), hctx.camera, hctx.screenW,
            hctx.screenH, sc)) {
      const int tw = MeasureText(inq.name.c_str(), 12);
      DrawText(inq.name.c_str(), static_cast<int>(sc.x - tw * 0.5f),
               static_cast<int>(sc.y - 14), 12,
               inq.alerted ? Color{255, 95, 110, 255} : WHITE);
      engine::HudRenderer::DrawBar({sc.x - 28, sc.y, 56, 4},
                                   inq.hp / std::max(1.0f, inq.maxHp), RED,
                                   Color{20, 20, 28, 190}, Color{0, 0, 0, 0});
    }
  }

  // 3. Card contextual de interação ([E] Pegar Carga / Entrar no Veículo, Img 4)
  if (!hctx.contextAction.empty()) {
    const float cx = hctx.screenW * 0.5f + 56.0f;
    const float cy = hctx.screenH * 0.5f + 10.0f;
    engine::HudRenderer::DrawPanel({cx, cy, 195, 50}, Color{16, 18, 26, 225},
                                   kAccentLime, 1.5f);
    DrawText(hctx.contextTitle.c_str(), static_cast<int>(cx + 8),
             static_cast<int>(cy + 6), 11, Color{205, 215, 230, 255});
    DrawText(hctx.contextAction.c_str(), static_cast<int>(cx + 8),
             static_cast<int>(cy + 25), 13, kAccentLime);
  }

  // 4. Barra CANALIZANDO... (Img 4)
  if (world.Vault().channeling) {
    const float cx = hctx.screenW * 0.5f;
    const float cy = hctx.screenH - 135.0f;
    DrawText("CANALIZANDO...", static_cast<int>(cx - 54),
             static_cast<int>(cy - 16), 13, WHITE);
    engine::HudRenderer::DrawBar({cx - 95, cy, 190, 8},
                                 world.Vault().channelProgress, kManaBlue,
                                 Color{20, 22, 32, 220}, kGlassBorder);
  }

  // 5. Botão contextual inferior central [Q] Render-se (Img 3 & 4)
  if (hctx.showSurrenderPrompt) {
    const float cx = hctx.screenW * 0.5f;
    const float cy = hctx.screenH - 90.0f;
    engine::HudRenderer::DrawPanel({cx - 66, cy, 132, 26},
                                   Color{22, 24, 34, 220},
                                   Color{245, 200, 65, 255}, 1.5f);
    DrawText("[Q] RENDER-SE", static_cast<int>(cx - 46),
             static_cast<int>(cy + 6), 12, Color{245, 215, 85, 255});
  }
}

void GameHud::DrawInventory3Col(const HudContext &hctx, const GameDatabase &db,
                                PlayerInventoryState &inv,
                                HudActions &out) const {
  DrawRectangle(0, 0, hctx.screenW, hctx.screenH, Color{6, 8, 14, 155});

  const Vector2 mouse = GetMousePosition();
  const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
  const bool ctrlClick =
      click && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL));

  const float totalW = 860.0f;
  const float totalH = 470.0f;
  const float startX = (hctx.screenW - totalW) * 0.5f;
  const float startY = (hctx.screenH - totalH) * 0.5f;

  // --- COLUNA 1: VEÍCULO RÚNICO (BAÚ / CARGA + [E] PEGAR TUDO)
  const Rectangle col1{startX, startY, 270.0f, totalH};
  engine::HudRenderer::DrawPanel(col1, kGlassBg, kGlassBorder, 1.0f);
  DrawText("FUKUROU RUNIC", static_cast<int>(col1.x + 12),
           static_cast<int>(col1.y + 12), 14, WHITE);
  char vVal[32];
  std::snprintf(vVal, sizeof(vVal), "$%d",
                inv.vehicleTrunk.TotalValue(db) +
                    inv.vehicleCargo.TotalValue(db));
  DrawText(vVal, static_cast<int>(col1.x + col1.width - 74),
           static_cast<int>(col1.y + 12), 13, Color{195, 205, 225, 255});

  GridInventory &vehGrid =
      hctx.vehicleTabCargo ? inv.vehicleCargo : inv.vehicleTrunk;
  DrawRectangle(static_cast<int>(col1.x + 12), static_cast<int>(col1.y + 34),
                120, 22,
                !hctx.vehicleTabCargo ? kAccentLime : Color{30, 34, 46, 220});
  DrawText("BAU", static_cast<int>(col1.x + 54), static_cast<int>(col1.y + 39),
           12, !hctx.vehicleTabCargo ? BLACK : WHITE);
  DrawRectangle(static_cast<int>(col1.x + 136), static_cast<int>(col1.y + 34),
                120, 22,
                hctx.vehicleTabCargo ? kAccentLime : Color{30, 34, 46, 220});
  DrawText("CARGA", static_cast<int>(col1.x + 174),
           static_cast<int>(col1.y + 39), 12,
           hctx.vehicleTabCargo ? BLACK : WHITE);

  const auto iconLookup = [this](const std::string &id) {
    return ResolveItemIcon(id);
  };
  DrawGridPanel({col1.x + 12, col1.y + 64, 246, 355}, vehGrid, db, mouse,
                ctrlClick, &inv.bag, &inv, iconLookup);

  if (engine::HudRenderer::DrawButton(
          {col1.x + 120, col1.y + col1.height - 34, 138, 24}, "[E] PEGAR TUDO",
          11, Color{26, 30, 42, 230}, kGlassBgHover, kAccentLime, WHITE, mouse,
          click)) {
    out.takeAllFromVehicle = true;
  }

  // --- COLUNA 2: BOLSA (6x8 + CTRL TRANSFERÊNCIA RÁPIDA)
  const Rectangle col2{startX + 282.0f, startY, 270.0f, totalH};
  engine::HudRenderer::DrawPanel(col2, kGlassBg, kGlassBorder, 1.0f);
  DrawText("BOLSA", static_cast<int>(col2.x + 12),
           static_cast<int>(col2.y + 12), 14, WHITE);
  char bVal[32];
  std::snprintf(bVal, sizeof(bVal), "$%d", inv.bag.TotalValue(db));
  DrawText(bVal, static_cast<int>(col2.x + col2.width - 74),
           static_cast<int>(col2.y + 12), 13, Color{195, 205, 225, 255});

  DrawGridPanel({col2.x + 12, col2.y + 38, 246, 381}, inv.bag, db, mouse,
                ctrlClick, &vehGrid, &inv, iconLookup);
  DrawText("[CTRL+CLIQUE] TRANSFERENCIA RAPIDA", static_cast<int>(col2.x + 14),
           static_cast<int>(col2.y + col2.height - 26), 10,
           Color{185, 195, 215, 220});

  // --- COLUNA 3: EQUIPAMENTO + BOLSO SELADO (2x2)
  const Rectangle col3{startX + 564.0f, startY, 296.0f, totalH};
  engine::HudRenderer::DrawPanel(col3, kGlassBg, kGlassBorder, 1.0f);
  DrawText("EQUIPAMENTO", static_cast<int>(col3.x + 12),
           static_cast<int>(col3.y + 12), 14, WHITE);

  // 2 slots largos (Grimório Vinculado + Foco)
  const GrimoireDef *eqG = db.FindGrimoire(inv.equipment.boundGrimoireId);
  engine::HudRenderer::DrawPanel({col3.x + 12, col3.y + 38, 272, 62},
                                 Color{28, 22, 42, 220},
                                 eqG ? eqG->emissiveColor : kManaViolet, 1.5f);
  if (eqG) {
    DrawIconFit(ResolveAttributeIcon(eqG->attribute),
                {col3.x + 230, col3.y + 47, 44, 44});
  } else {
    DrawIconFit(&icons_.grimoire, {col3.x + 230, col3.y + 47, 44, 44});
  }
  DrawText("GRIMORIO VINCULADO (ALMA)", static_cast<int>(col3.x + 20),
           static_cast<int>(col3.y + 46), 10, Color{200, 210, 230, 220});
  DrawText(eqG ? eqG->displayName.c_str() : "Nenhum",
           static_cast<int>(col3.x + 20), static_cast<int>(col3.y + 66), 13,
           WHITE);

  engine::HudRenderer::DrawPanel({col3.x + 12, col3.y + 108, 272, 54},
                                 Color{22, 26, 36, 220}, kGlassBorder, 1.0f);
  DrawText("FOCO / ARMA", static_cast<int>(col3.x + 20),
           static_cast<int>(col3.y + 116), 10, Color{170, 180, 200, 220});
  DrawText(inv.equipment.focusWeapon.c_str(), static_cast<int>(col3.x + 20),
           static_cast<int>(col3.y + 134), 13, WHITE);

  // 2 slots médios (Manto + Mochila)
  engine::HudRenderer::DrawPanel({col3.x + 12, col3.y + 170, 132, 68},
                                 Color{22, 26, 36, 220}, kGlassBorder, 1.0f);
  DrawText("MANTO", static_cast<int>(col3.x + 20),
           static_cast<int>(col3.y + 178), 10, Color{170, 180, 200, 220});
  DrawText("Vespera", static_cast<int>(col3.x + 20),
           static_cast<int>(col3.y + 200), 12, WHITE);

  engine::HudRenderer::DrawPanel({col3.x + 152, col3.y + 170, 132, 68},
                                 Color{22, 26, 36, 220}, kGlassBorder, 1.0f);
  DrawText("MOCHILA", static_cast<int>(col3.x + 160),
           static_cast<int>(col3.y + 178), 10, Color{170, 180, 200, 220});
  DrawText("6x8 Slots", static_cast<int>(col3.x + 160),
           static_cast<int>(col3.y + 200), 12, WHITE);

  // BOLSO SELADO (2x2 protegido contra morte!)
  DrawText("BOLSO SELADO (PROTEGIDO)", static_cast<int>(col3.x + 12),
           static_cast<int>(col3.y + 252), 12, kManaBlue);
  DrawGridPanel({col3.x + 132, col3.y + 274, 152, 144}, inv.sealedPouch, db,
                mouse, ctrlClick, &inv.bag, &inv, iconLookup);

  if (engine::HudRenderer::DrawButton(
          {col3.x + col3.width - 110, col3.y + col3.height - 34, 98, 24},
          "[ESC] FECHAR", 11, Color{30, 24, 30, 230}, kGlassBgHover,
          kGlassBorder, WHITE, mouse, click)) {
    out.closeInventory = true;
  }
}

void GameHud::DrawGrimoireOverlay(const HudContext &hctx,
                                  const GameDatabase &db,
                                  const PlayerMagicState &magic,
                                  HudActions &out) const {
  DrawRectangle(0, 0, hctx.screenW, hctx.screenH, Color{6, 8, 14, 165});
  const Rectangle panel = engine::HudRenderer::ResolveAnchoredRect(
      engine::UIAnchor::Center, 0, 0, 740, 560, hctx.screenW, hctx.screenH);
  engine::HudRenderer::DrawPanel(panel, kGlassBg, kManaViolet, 2.0f);

  DrawText("TORRE DOS GRIMORIOS — 9 ATRIBUTOS (3 ARCANOS)",
           static_cast<int>(panel.x + 20), static_cast<int>(panel.y + 14), 16,
           WHITE);

  // Barra de progresso de Estágio (9 -> 0)
  char stg[64];
  std::snprintf(stg, sizeof(stg), "Essencia: %d / %d", hctx.essenceXp,
                hctx.nextStageEssence);
  DrawText(stg, static_cast<int>(panel.x + panel.width - 210),
           static_cast<int>(panel.y + 16), 12, Color{205, 175, 255, 255});

  const Vector2 mouse = GetMousePosition();
  const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

  // Grade 3x3 para todos os 9 Grimórios
  for (size_t i = 0; i < db.Grimoires().size(); ++i) {
    const auto &g = db.Grimoires()[i];
    const int col = static_cast<int>(i % 3);
    const int row = static_cast<int>(i / 3);
    const Rectangle card{panel.x + 18.0f + col * 238.0f,
                         panel.y + 44.0f + row * 164.0f, 228.0f, 154.0f};
    const bool selected = (static_cast<int>(i) == magic.grimoireIndex);
    engine::HudRenderer::DrawPanel(card, Color{18, 20, 30, 232},
                                   selected ? kAccentLime : g.emissiveColor,
                                   selected ? 2.5f : 1.2f);
    DrawText(AttributeName(g.attribute), static_cast<int>(card.x + 10),
             static_cast<int>(card.y + 8), 14, g.emissiveColor);
    char sealBuf[32];
    std::snprintf(sealBuf, sizeof(sealBuf), "%d Selos%s", g.seals,
                  g.isArcaneStage ? " [ARCANO]" : "");
    DrawText(sealBuf, static_cast<int>(card.x + 102),
             static_cast<int>(card.y + 10), 10,
             g.isArcaneStage ? Color{245, 85, 110, 255}
                             : Color{200, 210, 225, 255});

    for (int p = 0; p < 4; ++p) {
      if (const SpellDef *sp = db.FindSpell(g.pages[static_cast<size_t>(p)])) {
        char pl[36];
        std::snprintf(pl, sizeof(pl), "%d. %.20s", p + 1,
                      sp->displayName.c_str());
        DrawText(pl, static_cast<int>(card.x + 10),
                 static_cast<int>(card.y + 32 + p * 21), 11, WHITE);
      }
    }

    if (engine::HudRenderer::DrawButton(
            {card.x + 10, card.y + card.height - 26, card.width - 20, 20},
            selected ? "EQUIPADO" : "EQUIPAR", 11,
            selected ? Color{40, 80, 45, 230} : Color{28, 32, 48, 230},
            kGlassBgHover, g.emissiveColor, WHITE, mouse, click)) {
      out.selectGrimoireIdx = static_cast<int>(i);
    }
  }
  DrawText("[B] / [ESC] Fechar   |   [R] Runografo (Mana Method)",
           static_cast<int>(panel.x + 20),
           static_cast<int>(panel.y + panel.height - 22), 12,
           Color{180, 190, 210, 220});
}

void GameHud::DrawRunographerOverlay(const HudContext &hctx,
                                     const GameDatabase &db,
                                     const PlayerMagicState &magic,
                                     const VesperaWorld &world,
                                     HudActions &out) const {
  DrawRectangle(0, 0, hctx.screenW, hctx.screenH, Color{6, 8, 14, 165});
  const Rectangle panel = engine::HudRenderer::ResolveAnchoredRect(
      engine::UIAnchor::Center, 0, 0, 680, 430, hctx.screenW, hctx.screenH);
  engine::HudRenderer::DrawPanel(panel, kGlassBg, kManaViolet, 2.0f);

  DrawText("RUNOGRAFO — MANA METHOD & COSMETICOS",
           static_cast<int>(panel.x + 20), static_cast<int>(panel.y + 16), 16,
           WHITE);

  const Vector2 mouse = GetMousePosition();
  const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

  // Acoplamento de Runas Mana Method nos 4 slots do Grimório
  for (int slot = 0; slot < 4; ++slot) {
    const float y = panel.y + 56.0f + slot * 58.0f;
    char lbl[32];
    std::snprintf(lbl, sizeof(lbl), "Pagina %d:", slot + 1);
    DrawText(lbl, static_cast<int>(panel.x + 20), static_cast<int>(y + 8), 13,
             WHITE);

    const std::string &curRune = magic.slotRunes[static_cast<size_t>(slot)];
    if (engine::HudRenderer::DrawButton(
            {panel.x + 95, y, 76, 30}, "Nenhuma", 10,
            curRune.empty() ? Color{45, 75, 50, 230} : Color{26, 28, 40, 220},
            kGlassBgHover, kGlassBorder, WHITE, mouse, click)) {
      out.assignRuneSlot = slot;
      out.assignRuneId = "";
    }
    for (size_t ri = 0; ri < db.Runes().size() && ri < 5; ++ri) {
      const auto &r = db.Runes()[ri];
      const bool active = (curRune == r.id);
      char shortR[14]{};
      std::snprintf(shortR, sizeof(shortR), "%.10s", r.displayName.c_str());
      if (engine::HudRenderer::DrawButton(
              {panel.x + 178.0f + static_cast<float>(ri) * 96.0f, y, 90, 30},
              shortR, 10,
              active ? Color{70, 42, 110, 235} : Color{26, 28, 40, 220},
              kGlassBgHover, active ? kAccentLime : kManaViolet, WHITE, mouse,
              click)) {
        out.assignRuneSlot = slot;
        out.assignRuneId = r.id;
      }
    }
  }

  // Customização de Manto
  const float cy = panel.y + 306.0f;
  DrawText("Cor do Manto:", static_cast<int>(panel.x + 20),
           static_cast<int>(cy + 6), 13, WHITE);
  const char *cloaks[5] = {"Sombra", "Carmesim", "Safira", "Esmeralda", "Ouro"};
  for (int c = 0; c < 5; ++c) {
    const bool sel = (hctx.cloakStyleIdx == c);
    if (engine::HudRenderer::DrawButton(
            {panel.x + 130.0f + c * 100.0f, cy, 92, 28}, cloaks[c], 11,
            sel ? Color{55, 75, 55, 235} : Color{26, 28, 40, 220},
            kGlassBgHover, sel ? kAccentLime : kGlassBorder, WHITE, mouse,
            click)) {
      out.setCloakStyleIdx = c;
    }
  }

  // Fiança no Claustro de Contenção
  if (world.ActiveZone() == WorldZone::ContainmentCloister) {
    char bailLbl[64];
    std::snprintf(bailLbl, sizeof(bailLbl),
                  "PAGAR FIANCA DE RUPTURA ($%d Eter)",
                  world.Cloister().bailCostEther);
    if (engine::HudRenderer::DrawButton(
            {panel.x + 20, panel.y + 356, 300, 34}, bailLbl, 12,
            Color{85, 32, 42, 235}, Color{120, 42, 55, 245},
            Color{245, 85, 105, 255}, WHITE, mouse, click)) {
      out.payCloisterBail = true;
    }
  }

  DrawText("Pressione [R] ou [ESC] para fechar",
           static_cast<int>(panel.x + 20),
           static_cast<int>(panel.y + panel.height - 24), 12,
           Color{180, 190, 210, 220});
}

void GameHud::DrawBankOverlay(const HudContext &hctx,
                              const PlayerInventoryState &inv,
                              HudActions &out) const {
  DrawRectangle(0, 0, hctx.screenW, hctx.screenH, Color{6, 8, 14, 165});
  const Rectangle panel = engine::HudRenderer::ResolveAnchoredRect(
      engine::UIAnchor::Center, 0, 0, 420, 240, hctx.screenW, hctx.screenH);
  engine::HudRenderer::DrawPanel(panel, kGlassBg, Color{75, 240, 165, 255},
                                 2.0f);

  DrawText("COFRE DA TORRE — BANCO SEGURO", static_cast<int>(panel.x + 20),
           static_cast<int>(panel.y + 18), 15, WHITE);

  char b1[64], b2[64];
  std::snprintf(b1, sizeof(b1), "Eter Purificado na Bolsa: $%d",
                inv.purifiedEther);
  std::snprintf(b2, sizeof(b2), "Eter Guardado no Banco:   $%d",
                hctx.bankEther);
  DrawText(b1, static_cast<int>(panel.x + 20), static_cast<int>(panel.y + 56),
           13, Color{210, 225, 240, 255});
  DrawText(b2, static_cast<int>(panel.x + 20), static_cast<int>(panel.y + 80),
           13, Color{75, 240, 165, 255});

  const Vector2 mouse = GetMousePosition();
  const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
  if (engine::HudRenderer::DrawButton({panel.x + 20, panel.y + 122, 180, 32},
                                      "Depositar $1.000", 12,
                                      Color{28, 48, 38, 230}, kGlassBgHover,
                                      kAccentLime, WHITE, mouse, click)) {
    out.bankDelta = 1000;
  }
  if (engine::HudRenderer::DrawButton({panel.x + 216, panel.y + 122, 180, 32},
                                      "Sacar $1.000", 12,
                                      Color{42, 34, 48, 230}, kGlassBgHover,
                                      kManaBlue, WHITE, mouse, click)) {
    out.bankDelta = -1000;
  }
  DrawText("Pressione [ESC] para fechar", static_cast<int>(panel.x + 20),
           static_cast<int>(panel.y + panel.height - 26), 12,
           Color{180, 190, 210, 220});
}

} // namespace grimor
