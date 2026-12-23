#pragma once

#include "../audio/game_audio.h"
#include "../data/save.h"
#include "../net/net.h"
#include "../rendering/game_scene_view.h"
#include "../systems/extraction_state.h"
#include "../systems/magic.h"
#include "../systems/player.h"
#include "../systems/player_anim.h"
#include "../ui/hud_and_menus.h"
#include "../ui/inventory_ui.h"
#include "../ui/ui_manager.h"
#include "../world/camera.h"
#include "../world/world.h"
#include "engine/core/game_app.h"

#include <string>
#include <vector>

// Aplicação de Jogo Registrada na Engine (Game Layer Plugin / App):
// Orquestra os sistemas de Arcane Heist obedecendo às 7 fases determinísticas de engine::IGameApp.
class ArcaneHeistApp final : public engine::IGameApp {
public:
    bool OnInit(engine::EngineContext& ctx) override;
    void OnStart(engine::EngineContext& ctx) override;
    void ProcessInput(engine::EngineContext& ctx, float dt) override;
    void FixedUpdate(engine::EngineContext& ctx, float fixedDt) override;
    void Update(engine::EngineContext& ctx, float dt) override;
    void LateUpdate(engine::EngineContext& ctx, float dt, float alpha) override;
    void Render(engine::EngineContext& ctx, float alpha) override;
    void OnShutdown(engine::EngineContext& ctx) override;

private:
    bool IsHubOrMenu() const;
    bool IsUIOpen() const;
    const World& GetActiveWorld() const;

    void ApplyUpgradesToPlayer();
    void ResetEntireRun(bool goToPlaying, ContractId contract);
    float ComputeLocalPower() const;

    void RefreshSaveSlots();
    void LoadSelectedSave();
    void SyncEditedIdentityInMemory();
    void FlushIdentitySave();

    void EmitTacticalPing(float maxRayDist, float fallbackDist, bool isHub);
    void UpdateHubGameplay(engine::EngineContext& ctx, float dt);
    void UpdateRunGameplay(engine::EngineContext& ctx, float dt);
    void UpdateNetwork(float dt);

    NetManager net_{};
    GameAudioDirector audioDirector_{};
    UIManager ui_{};
    GameSceneView sceneView_{};
    DragState drag_{};

    World windWorld_{};
    World solarWorld_{};
    World abyssWorld_{};
    World hubWorld_{};

    Player player_{};
    Player renderPlayer_{};
    PlayerAnimController playerAnim_{};
    MagicSystem magic_{};
    ExtractionState game_{};
    Camera3D activeCamera_{};

    std::vector<std::string> saveSlots_;
    std::vector<SaveData> savePreviews_;
    int selectedSaveIdx_ = 0;
    int menuEditField_ = 0;
    bool identityDirty_ = false;

    HubStation hubStation_ = HubStation::None;
    PausePage pausePage_ = PausePage::None;
    CameraModeView viewMode_ = CameraModeView::ThirdPerson;
    float shoulderTarget_ = 1.0f;
    float shoulderCurrent_ = 1.0f;
    float masterVolume_ = 0.8f;
    int fpsPresetIndex_ = 0;
    bool showDebugHud_ = false;
    bool mapExpanded_ = false;
    bool partyMenuOpen_ = false;
    const char* hubPrompt_ = nullptr;

    float netSendTimer_ = 0.0f;
    float worldSyncTimer_ = 0.0f;
    std::vector<NetEnemySync> worldSyncBuffer_;
};
