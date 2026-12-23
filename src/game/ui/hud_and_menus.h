#pragma once

#include "../audio/game_audio.h"
#include "../data/game_types.h"
#include "../data/save.h"
#include "../net/net.h"
#include "../systems/extraction_state.h"
#include "../systems/magic.h"
#include "../systems/player.h"
#include "../world/camera.h"
#include "../world/world.h"
#include "engine/core/game_app.h"
#include "inventory_ui.h"
#include "ui_manager.h"

#include <functional>
#include <string>
#include <vector>

enum class HubStation {
    None,
    Stash,
    Forge,
    Alchemy,
    Contracts
};

enum class PausePage {
    None,
    Main,
    Settings
};

struct HudCallbacks {
    std::function<void()> applyUpgradesToPlayer;
    std::function<void(bool goToPlaying, ContractId contract)> scheduleResetRun;
    std::function<void(int slotIndex)> selectSaveSlot;
    std::function<void(int slotIndex)> deleteSaveSlot;
    std::function<void()> createSaveSlot;
    std::function<void()> enterSelectedWorld;
    std::function<void()> returnToMainMenu;
    std::function<void(int fieldId)> toggleEditIdentityField;
};

struct HudViewState {
    HubStation& hubStation;
    PausePage& pausePage;
    DragState& drag;
    CameraModeView viewMode = CameraModeView::ThirdPerson;
    float& masterVolume;
    int& fpsPresetIndex;
    bool& showDebugHud;
    bool& mapExpanded;
    bool& partyMenuOpen;
    const char* hubPrompt = nullptr;

    const std::vector<std::string>& saveSlots;
    const std::vector<SaveData>& savePreviews;
    int selectedSaveIdx = 0;
    int menuEditField = 0;
    bool isMenu = false;
    bool isHub = true;
    bool uiOpen = false;
};

// Camada de Renderização 2D (ScreenSpaceHudPass):
// Isola 100% da apresentação de HUD, barras, minimapa, inventário e menus fora do loop de orquestração do jogo.
class GameHudAndMenus {
public:
    static void RenderAll(engine::EngineContext& ctx,
                          const UIManager& ui,
                          GameAudioDirector& audio,
                          const World& activeWorld,
                          Player& simPlayer,
                          const Player& renderPlayer,
                          const MagicSystem& magic,
                          ExtractionState& game,
                          NetManager& net,
                          const Camera3D& camera,
                          HudViewState& view,
                          const HudCallbacks& cb);
};
