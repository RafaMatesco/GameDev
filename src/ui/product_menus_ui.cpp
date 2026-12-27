#include "product_menus_ui.h"

#include "raylib.h"

#include <algorithm>
#include <cstdio>

namespace grimor {

namespace {

bool DrawMenuButton(Rectangle r, const char *label, const UiFont &font,
                    Color accent, bool enabled = true) {
  const Vector2 mouse = GetMousePosition();
  const bool hov = enabled && CheckCollisionPointRec(mouse, r);
  DrawRectangleRec(r, !enabled ? Color{28, 32, 42, 200}
                               : (hov ? Color{40, 56, 78, 250}
                                      : Color{20, 28, 42, 238}));
  DrawRectangleLinesEx(r, hov ? 2.0f : 1.4f,
                       enabled ? accent : Color{68, 74, 88, 180});
  const float tw = font.Measure(label, 18);
  font.Draw(label, r.x + (r.width - tw) * 0.5f, r.y + (r.height - 18) * 0.5f,
            18, enabled ? WHITE : Color{125, 132, 145, 220});
  return hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void DrawSlider(Rectangle bar, const char *label, float &val,
                const UiFont &font) {
  font.Draw(label, bar.x, bar.y - 22, 16, Color{225, 236, 248, 255});
  char pct[16];
  std::snprintf(pct, sizeof(pct), "%d%%", static_cast<int>(val * 100.0f));
  font.Draw(pct, bar.x + bar.width - 42, bar.y - 22, 16,
            Color{181, 242, 61, 255});

  DrawRectangleRec(bar, Color{26, 34, 48, 240});
  DrawRectangleRec({bar.x, bar.y, bar.width * std::clamp(val, 0.0f, 1.0f), bar.height},
                   Color{91, 192, 235, 255});
  DrawRectangleLinesEx(bar, 1.2f, Color{72, 92, 120, 255});

  const Vector2 m = GetMousePosition();
  if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(m, bar)) {
    val = std::clamp((m.x - bar.x) / bar.width, 0.0f, 1.0f);
  }
}

} // namespace

ProductMenuAction ProductMenusUi::RenderTitle(int sw, int sh,
                                              const UiFont &font,
                                              const SaveProfileV3 &profile) const {
  ProductMenuAction act{};
  DrawRectangle(0, 0, sw, sh, Color{14, 19, 28, 255});
  // Faixas estilizadas de contraste Neo-Noir / Deserto vs Costa
  DrawRectangle(0, 0, sw, 6, Color{230, 57, 70, 255});
  DrawRectangle(0, sh - 6, sw, 6, Color{91, 192, 235, 255});

  const float cx = static_cast<float>(sw) * 0.5f;
  const char *title = "ROB RUN";
  const float tw = font.Measure(title, 64);
  font.Draw(title, cx - tw * 0.5f, 95, 64, Color{245, 248, 255, 255});

  const char *sub = "ASSALTOS URBANOS • DESERTO HEXAGONAL • EXTRAÇÃO";
  const float swSub = font.Measure(sub, 18);
  font.Draw(sub, cx - swSub * 0.5f, 168, 18, Color{232, 185, 73, 255});

  char meta[128];
  std::snprintf(meta, sizeof(meta),
                "SENTENÇA PERMANENTE: %d ANOS  |  DINHEIRO LIMPO: $%lld",
                profile.jailYears, static_cast<long long>(profile.cleanCash));
  const float mw = font.Measure(meta, 16);
  font.Draw(meta, cx - mw * 0.5f, 202, 16, Color{145, 195, 235, 255});

  const float bw = 320.0f;
  const float bh = 46.0f;
  const float bx = cx - bw * 0.5f;
  float by = 265.0f;

  if (DrawMenuButton({bx, by, bw, bh}, "JOGAR / CONTINUAR (OVERWORLD)", font,
                     Color{181, 242, 61, 255}))
    act.playOrContinue = true;
  by += 58.0f;
  if (DrawMenuButton({bx, by, bw, bh}, "TUTORIAL (PRISÃO FEDERAL)", font,
                     Color{245, 158, 11, 255}))
    act.startPrisonTutorial = true;
  by += 58.0f;
  if (DrawMenuButton({bx, by, bw, bh}, "CONFIGURAÇÕES & ÁUDIO", font,
                     Color{91, 192, 235, 255}))
    act.openSettings = true;
  by += 58.0f;
  if (DrawMenuButton({bx, by, bw, bh}, "CRÉDITOS", font,
                     Color{148, 163, 184, 255}))
    act.openCredits = true;
  by += 58.0f;
  if (DrawMenuButton({bx, by, bw, bh}, "SAIR", font, Color{230, 57, 70, 255}))
    act.quitGame = true;

  return act;
}

ProductMenuAction ProductMenusUi::RenderPause(int sw, int sh,
                                              const UiFont &font,
                                              bool canOpenTacticalMap) const {
  ProductMenuAction act{};
  DrawRectangle(0, 0, sw, sh, Color{8, 12, 18, 190});
  const float pw = 380.0f;
  const float ph = 390.0f;
  const float px = (static_cast<float>(sw) - pw) * 0.5f;
  const float py = (static_cast<float>(sh) - ph) * 0.5f;
  DrawRectangleRec({px, py, pw, ph}, Color{16, 22, 32, 248});
  DrawRectangleLinesEx({px, py, pw, ph}, 1.6f, Color{72, 92, 122, 255});

  const float tw = font.Measure("PAUSA", 28);
  font.Draw("PAUSA", px + (pw - tw) * 0.5f, py + 20, 28, WHITE);

  const float bx = px + 34.0f;
  const float bw = pw - 68.0f;
  float by = py + 72.0f;
  if (DrawMenuButton({bx, by, bw, 44}, "CONTINUAR [ESC]", font,
                     Color{181, 242, 61, 255}))
    act.closeMenu = true;
  by += 54.0f;
  if (DrawMenuButton({bx, by, bw, 44}, "MAPA TÁTICO 2D [T]", font,
                     Color{91, 192, 235, 255}, canOpenTacticalMap))
    act.openTacticalMap = true;
  by += 54.0f;
  if (DrawMenuButton({bx, by, bw, 44}, "IR AO OVERWORLD [M]", font,
                     Color{232, 185, 73, 255}))
    act.openOverworld = true;
  by += 54.0f;
  if (DrawMenuButton({bx, by, bw, 44}, "CONFIGURAÇÕES & ÁUDIO", font,
                     Color{91, 192, 235, 255}))
    act.openSettings = true;
  by += 54.0f;
  if (DrawMenuButton({bx, by, bw, 44}, "MENU PRINCIPAL", font,
                     Color{230, 57, 70, 255}))
    act.returnToTitle = true;

  return act;
}

ProductMenuAction ProductMenusUi::RenderSettings(int sw, int sh,
                                                 const UiFont &font,
                                                 AudioManager &audio,
                                                 float &mouseSensitivity) const {
  ProductMenuAction act{};
  DrawRectangle(0, 0, sw, sh, Color{10, 14, 22, 232});
  const float pw = 520.0f;
  const float ph = 490.0f;
  const float px = (static_cast<float>(sw) - pw) * 0.5f;
  const float py = (static_cast<float>(sh) - ph) * 0.5f;
  DrawRectangleRec({px, py, pw, ph}, Color{16, 22, 32, 248});
  DrawRectangleLinesEx({px, py, pw, ph}, 1.6f, Color{91, 192, 235, 255});

  font.Draw("CONFIGURAÇÕES — ÁUDIO & CONTROLES", px + 24, py + 18, 22, WHITE);
  font.Draw("Áudio guiado por audio_manifest.json (fallback silencioso ativo)",
            px + 24, py + 46, 14, Color{155, 185, 215, 255});

  auto &v = audio.Volumes();
  const float sx = px + 32.0f;
  const float swBar = pw - 64.0f;
  DrawSlider({sx, py + 102, swBar, 18}, "Volume Master", v.master, font);
  DrawSlider({sx, py + 158, swBar, 18}, "Música", v.music, font);
  DrawSlider({sx, py + 214, swBar, 18}, "Efeitos (SFX)", v.sfx, font);
  DrawSlider({sx, py + 270, swBar, 18}, "Interface (UI)", v.ui, font);
  DrawSlider({sx, py + 326, swBar, 18}, "Ambiente", v.ambience, font);

  float sensNorm = std::clamp((mouseSensitivity - 0.05f) / 0.35f, 0.0f, 1.0f);
  DrawSlider({sx, py + 382, swBar, 18}, "Sensibilidade do Mouse", sensNorm, font);
  mouseSensitivity = 0.05f + sensNorm * 0.35f;

  if (DrawMenuButton({px + pw * 0.5f - 100.0f, py + ph - 58.0f, 200.0f, 40.0f},
                     "VOLTAR [ESC]", font, Color{181, 242, 61, 255}))
    act.closeMenu = true;

  return act;
}

ProductMenuAction ProductMenusUi::RenderCredits(int sw, int sh,
                                                const UiFont &font) const {
  ProductMenuAction act{};
  DrawRectangle(0, 0, sw, sh, Color{10, 14, 22, 240});
  const float pw = 540.0f;
  const float ph = 340.0f;
  const float px = (static_cast<float>(sw) - pw) * 0.5f;
  const float py = (static_cast<float>(sh) - ph) * 0.5f;
  DrawRectangleRec({px, py, pw, ph}, Color{16, 22, 32, 248});
  DrawRectangleLinesEx({px, py, pw, ph}, 1.5f, Color{232, 185, 73, 255});

  font.Draw("CRÉDITOS — ROB RUN", px + 26, py + 22, 24, WHITE);
  font.Draw("Arquitetura de 3 Camadas • Deserto Hexagonal • Looty Bay", px + 26,
            py + 68, 16, Color{232, 185, 73, 255});
  font.Draw("Engine: ArcaneEngine (C++20, raylib 5.5, Jolt Physics 5.2)",
            px + 26, py + 104, 16, Color{180, 210, 240, 255});
  font.Draw("Estilo Gráfico: Stylized Low-Poly Tático / Neo-Noir Limpo",
            px + 26, py + 134, 16, Color{180, 210, 240, 255});
  font.Draw("Infraestrutura de Áudio: AudioManager + audio_manifest.json",
            px + 26, py + 164, 16, Color{180, 210, 240, 255});

  if (DrawMenuButton({px + pw * 0.5f - 100.0f, py + ph - 62.0f, 200.0f, 40.0f},
                     "VOLTAR [ESC]", font, Color{91, 192, 235, 255}))
    act.closeMenu = true;
  return act;
}

ProductMenuAction ProductMenusUi::RenderBlackMarket(int sw, int sh,
                                                    const UiFont &font,
                                                    const OverworldGrid &grid,
                                                    const SaveProfileV3 &profile) {
  ProductMenuAction act{};
  DrawRectangle(0, 0, sw, sh, Color{8, 12, 18, 205});
  const float pw = 760.0f;
  const float ph = 490.0f;
  const float px = (static_cast<float>(sw) - pw) * 0.5f;
  const float py = (static_cast<float>(sh) - ph) * 0.5f;
  DrawRectangleRec({px, py, pw, ph}, Color{15, 20, 30, 248});
  DrawRectangleLinesEx({px, py, pw, ph}, 1.6f, Color{181, 242, 61, 255});

  font.Draw("BLACK MARKET — LENNY'S MOTEL (HUB)", px + 24, py + 18, 22,
            Color{181, 242, 61, 255});
  char bal[128];
  std::snprintf(bal, sizeof(bal), "LIMPO: $%lld  |  BANCO: $%lld  |  JAIL: %da",
                static_cast<long long>(profile.cleanCash),
                static_cast<long long>(profile.bankBalance), profile.jailYears);
  font.Draw(bal, px + pw - 360, py + 22, 15, Color{225, 238, 250, 255});

  // Abas: GEAR | VEHICLES | CONSTRUCTION
  const char *tabs[3] = {"GEAR", "VEHICLES", "CONSTRUCTION"};
  for (int t = 0; t < 3; ++t) {
    const bool sel = (static_cast<int>(activeBmTab_) == t);
    if (DrawMenuButton({px + 24 + static_cast<float>(t) * 165.0f, py + 58, 155, 34},
                       tabs[t], font,
                       sel ? Color{181, 242, 61, 255} : Color{72, 92, 122, 255})) {
      activeBmTab_ = static_cast<BlackMarketTab>(t);
    }
  }

  const auto catalog = SupportNodesSim::BlackMarketCatalog();
  float ry = py + 108.0f;
  for (size_t i = 0; i < catalog.size(); ++i) {
    const auto &entry = catalog[i];
    if (entry.tab != activeBmTab_)
      continue;
    const int64_t price =
        SupportNodesSim::EffectiveBlackMarketPrice(entry, grid, profile);
    const bool unlocked = (profile.jailYears >= entry.requiredJailYears);
    const bool canAfford = (profile.cleanCash + profile.bankBalance >= price);

    DrawRectangleRec({px + 24, ry, pw - 48, 46}, Color{22, 28, 40, 230});
    DrawRectangleLinesEx({px + 24, ry, pw - 48, 46}, 1.0f,
                         Color{58, 72, 96, 220});
    font.Draw(entry.displayName, px + 36, ry + 13, 17, WHITE);

    char pBuf[64];
    if (!unlocked) {
      std::snprintf(pBuf, sizeof(pBuf), "REQUER %d ANOS PRISÃO",
                    entry.requiredJailYears);
    } else if (price == 0) {
      std::snprintf(pBuf, sizeof(pBuf), "GRÁTIS");
    } else {
      std::snprintf(pBuf, sizeof(pBuf), "$%lld", static_cast<long long>(price));
    }
    font.Draw(pBuf, px + pw - 310, ry + 14, 16,
              unlocked ? Color{232, 185, 73, 255} : Color{230, 57, 70, 255});

    if (DrawMenuButton({px + pw - 154, ry + 6, 120, 34}, "COMPRAR", font,
                       Color{181, 242, 61, 255}, unlocked && canAfford)) {
      act.buyBlackMarketIdx = static_cast<int>(i);
    }
    ry += 54.0f;
  }

  if (DrawMenuButton({px + pw * 0.5f - 90, py + ph - 52, 180, 36},
                     "FECHAR [ESC]", font, Color{230, 57, 70, 255}))
    act.closeMenu = true;

  return act;
}

} // namespace grimor
