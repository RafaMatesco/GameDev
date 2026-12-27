#pragma once

#include "../audio/audio_manager.h"
#include "../gameplay/support_nodes_sim.h"
#include "ui_font.h"

namespace grimor {

enum class MenuScreen : uint8_t {
  None = 0,
  Title = 1,
  Pause = 2,
  Settings = 3,
  Credits = 4,
  BlackMarket = 5
};

struct ProductMenuAction {
  bool playOrContinue = false;
  bool startPrisonTutorial = false;
  bool openOverworld = false;
  bool openTacticalMap = false;
  bool openSettings = false;
  bool openCredits = false;
  bool returnToTitle = false;
  bool closeMenu = false;
  bool quitGame = false;
  int buyBlackMarketIdx = -1;
};

class ProductMenusUi {
public:
  ProductMenuAction RenderTitle(int sw, int sh, const UiFont &font,
                                const SaveProfileV3 &profile) const;
  ProductMenuAction RenderPause(int sw, int sh, const UiFont &font,
                                bool canOpenTacticalMap) const;
  ProductMenuAction RenderSettings(int sw, int sh, const UiFont &font,
                                   AudioManager &audio,
                                   float &mouseSensitivity) const;
  ProductMenuAction RenderCredits(int sw, int sh, const UiFont &font) const;
  ProductMenuAction RenderBlackMarket(int sw, int sh, const UiFont &font,
                                      const OverworldGrid &grid,
                                      const SaveProfileV3 &profile);

private:
  BlackMarketTab activeBmTab_ = BlackMarketTab::Gear;
};

} // namespace grimor
