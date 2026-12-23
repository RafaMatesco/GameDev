#include "arcane_heist_app.h"
#include "game_actions.h"
#include "../events/game_events.h"
#include "engine/servers/physics_queries.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

constexpr Vector3 kStashPos{ -6.0f, 0.0f, -3.0f };
constexpr Vector3 kAlchemyPos{ -6.0f, 0.0f, 4.5f };
constexpr Vector3 kForgePos{  6.0f, 0.0f, -3.0f };
constexpr Vector3 kDummyPos{  6.0f, 0.04f, 4.5f };
constexpr Vector3 kPortalPos{ 0.0f, 1.26f, -10.2f };

} // namespace

bool ArcaneHeistApp::OnInit(engine::EngineContext& ctx) {
    RegisterDefaultGameBindings(ctx.input);

    ctx.audio.SetMasterVolume(masterVolume_);
    ui_.Init(ctx.assets);

    windWorld_  = World::CreateTestArena();
    solarWorld_ = World::CreateSolarTower();
    abyssWorld_ = World::CreateArcaneAbyss();
    hubWorld_   = World::CreateHubIsland();

    sceneView_.Init(ctx.assets, ctx.renderer);
    return true;
}

void ArcaneHeistApp::OnStart(engine::EngineContext& ctx) {
    // Fase 1b: Conecta subsistemas via EventBus
    audioDirector_.Init(ctx.audio, ctx.events);
    ui_.SetAudioDirector(&audioDirector_);
    playerAnim_.BindEvents(ctx.events);
    game_.BindEvents(ctx.events);

    RefreshSaveSlots();
    LoadSelectedSave();
    ResetEntireRun(false, ContractId::WindRuins);
    game_.phase = RunPhase::MainMenu;
    renderPlayer_ = player_;
}

void ArcaneHeistApp::ProcessInput(engine::EngineContext& ctx, float /*dt*/) {
    const auto& input = ctx.input;

    if (input.IsPressed(GameAction::QuitApp)) {
        FlushIdentitySave();
        game_.save.Save();
        ctx.RequestQuit();
        return;
    }
    if (input.IsPressed(GameAction::ToggleFullscreen)) {
        ctx.window.ToggleFullscreen();
    }
    if (input.IsPressed(GameAction::ToggleDebugHud)) {
        showDebugHud_ = !showDebugHud_;
    }

    if (input.IsPressed(GameAction::PauseBack) && game_.phase != RunPhase::MainMenu) {
        if (pausePage_ == PausePage::Settings) {
            pausePage_ = PausePage::Main;
        } else if (pausePage_ == PausePage::Main) {
            pausePage_ = PausePage::None;
        } else if (partyMenuOpen_) {
            partyMenuOpen_ = false;
        } else if (hubStation_ != HubStation::None) {
            hubStation_ = HubStation::None;
        } else if (game_.openVaultIndex != -1 || game_.inventoryOpen) {
            game_.openVaultIndex = -1;
            game_.inventoryOpen = false;
        } else {
            pausePage_ = PausePage::Main;
        }
    }

    if (pausePage_ == PausePage::None && game_.phase != RunPhase::MainMenu) {
        if (input.IsPressed(GameAction::ToggleMap)) {
            mapExpanded_ = !mapExpanded_;
        }
        if (input.IsPressed(GameAction::ToggleParty)) {
            partyMenuOpen_ = !partyMenuOpen_;
        }
        if (input.IsPressed(GameAction::NetStartHost)) {
            if (net_.StartHost(NetManager::kDefaultPort)) {
                const char* ip = NetManager::GetBestLocalIP();
                const char* copyStr = TextFormat("%s:%u", ip, NetManager::kDefaultPort);
                ctx.window.SetClipboardString(copyStr);
                game_.ShowMessage(TextFormat("Host aberto! IP copiado: %s", copyStr), 4.0f);
            }
        } else if (input.IsPressed(GameAction::NetConnect)) {
            const char* clip = ctx.window.GetClipboardString();
            char targetIp[64] = "127.0.0.1";
            uint16_t targetPort = NetManager::kDefaultPort;
            if (clip && clip[0] != '\0') {
                int a = 0, b = 0, c = 0, d = 0, p = 0;
                if (std::sscanf(clip, "%d.%d.%d.%d:%d", &a, &b, &c, &d, &p) == 5 && p > 0 && p <= 65535) {
                    std::snprintf(targetIp, sizeof(targetIp), "%d.%d.%d.%d", a, b, c, d);
                    targetPort = static_cast<uint16_t>(p);
                } else if (std::sscanf(clip, "%d.%d.%d.%d", &a, &b, &c, &d) == 4) {
                    std::snprintf(targetIp, sizeof(targetIp), "%d.%d.%d.%d", a, b, c, d);
                }
            }
            if (net_.Connect(targetIp, targetPort)) {
                game_.ShowMessage(TextFormat("Conectando em %s:%u...", targetIp, targetPort), 3.0f);
            }
        } else if (input.IsPressed(GameAction::NetDisconnect)) {
            net_.Disconnect();
            game_.ShowMessage("Desconectado da rede.", 2.0f);
        }
    }

    if (game_.phase == RunPhase::MainMenu && menuEditField_ != 0) {
        std::string& targetStr = (menuEditField_ == 1) ? game_.save.playerName : game_.save.clanTag;
        const size_t maxLen = (menuEditField_ == 1) ? 16 : 5;

        for (uint32_t ch : input.GetTypedCodepoints()) {
            if (ch >= 32 && ch <= 125 && targetStr.size() < maxLen) {
                targetStr.push_back(static_cast<char>(ch));
                SyncEditedIdentityInMemory();
            }
        }
        if (input.IsPressed(GameAction::TextBackspace) && !targetStr.empty()) {
            targetStr.pop_back();
            SyncEditedIdentityInMemory();
        }
        if (input.IsPressed(GameAction::TextConfirm)) {
            menuEditField_ = 0;
            FlushIdentitySave();
        }
    }

    if (!IsUIOpen() && pausePage_ == PausePage::None &&
        (game_.phase == RunPhase::Hub || game_.phase == RunPhase::Playing)) {
        const engine::Vec2 look = input.GetLookDelta();
        player_.ApplyLook(look.x, look.y);
    } else {
        ctx.input.ClearFixedStepLatches();
    }
}

void ArcaneHeistApp::FixedUpdate(engine::EngineContext& ctx, float fixedDt) {
    if (pausePage_ != PausePage::None || game_.phase == RunPhase::MainMenu) {
        return;
    }

    const auto& input = ctx.input;
    const World& activeWorld = GetActiveWorld();
    const bool uiOpen = IsUIOpen();

    PlayerMoveIntent moveIntent{};
    if (!uiOpen) {
        moveIntent.moveRight   = input.GetAxis(GameAxis::MoveX);
        moveIntent.moveForward = input.GetAxis(GameAxis::MoveY);
        moveIntent.sprintDown  = input.IsDown(GameAction::Sprint);
        moveIntent.jumpPressed = input.IsFixedPressed(GameAction::Jump);
    }

    if (game_.phase == RunPhase::Hub) {
        if (!uiOpen) {
            player_.FixedUpdate(moveIntent, activeWorld, magic_.tempPlatforms, fixedDt,
                                1.0f, game_.save.GetSpeedMultiplier());

            // Colisão determinística com o Boneco de Treino (swap-and-pop O(1))
            for (size_t i = 0; i < magic_.projectiles.Size();) {
                const Projectile& p = magic_.projectiles[i];
                const Vector3 nextPos = Vector3Add(p.position, Vector3Scale(p.velocity, fixedDt));
                if (engine::physics::OverlapsVerticalCylinderSphere(kDummyPos, 0.46f, 2.23f, nextPos, p.radius)) {
                    const float dealt = p.damage * game_.save.GetDamageMultiplier();
                    magic_.SpawnBurst(nextPos, p.color, 8, 4.0f);
                    game_.TriggerHitFeedback(Vector3{ kDummyPos.x, nextPos.y, kDummyPos.z }, dealt, p.color, false);
                    game_.ShowMessage(TextFormat("Boneco de Treino: -%.0f dano (%s)",
                                                 dealt, MagicSystem::GetClassName(player_.activeClass)), 1.8f);
                    magic_.projectiles.EraseSwap(i);
                } else {
                    ++i;
                }
            }
            magic_.FixedUpdate(activeWorld, fixedDt);
        }
    } else if (game_.phase == RunPhase::Playing) {
        GameplayInputIntent gInput{};
        if (!uiOpen) {
            const float gravScale = (game_.activeModifier == RunModifier::LowGravity) ? 0.55f : 1.0f;
            const float bagFill = (game_.backpack.maxSlots > 0)
                ? std::clamp(static_cast<float>(game_.backpack.items.size()) / static_cast<float>(game_.backpack.maxSlots), 0.0f, 1.0f)
                : 0.0f;
            const float weightSpeedScale = 1.0f - bagFill * 0.18f;

            player_.FixedUpdate(moveIntent, activeWorld, magic_.tempPlatforms, fixedDt,
                                gravScale, game_.save.GetSpeedMultiplier() * weightSpeedScale);

            gInput.interactPressed = input.IsFixedPressed(GameAction::Interact);
            gInput.interactDown    = input.IsDown(GameAction::Interact);
        }

        magic_.FixedUpdate(activeWorld, fixedDt);
        game_.FixedUpdate(player_, activeWorld, magic_, gInput, fixedDt);

        // PvP: colisão determinística com jogadores remotos rivais (swap-and-pop O(1))
        if (net_.IsConnected()) {
            const float dmgMult = game_.save.GetDamageMultiplier();
            for (size_t i = 0; i < magic_.projectiles.Size();) {
                const Projectile& p = magic_.projectiles[i];
                bool hitPlayer = false;
                if (p.damage > 0.0f) {
                    for (const auto& [rid, rp] : net_.GetRemotePlayers()) {
                        if (rp.isHub || net_.IsFriendly(rp)) continue;
                        if (engine::physics::OverlapsVerticalCylinderSphere(
                                rp.position, Player::kRadius, Player::kHeight, p.position, p.radius, 0.06f)) {
                            const float dealt = p.damage * dmgMult;
                            net_.SendPvPHit(rid, dealt);
                            magic_.SpawnBurst(p.position, p.color, 8, 4.5f);
                            const char* rname = (rp.name[0] != '\0') ? rp.name : TextFormat("Player %u", rid);
                            game_.AddKillFeed(TextFormat("PvP: acertou %s (-%.0f HP)", rname, dealt),
                                              Color{ 255, 130, 115, 255 });
                            hitPlayer = true;
                            break;
                        }
                    }
                }
                if (hitPlayer) magic_.projectiles.EraseSwap(i);
                else ++i;
            }
        }
    }
}

void ArcaneHeistApp::Update(engine::EngineContext& ctx, float dt) {
    game_.UpdateVisuals(dt);
    playerAnim_.Update(player_, dt);
    hubPrompt_ = nullptr;

    if (pausePage_ == PausePage::None && game_.phase != RunPhase::MainMenu) {
        if (game_.phase == RunPhase::Hub) {
            UpdateHubGameplay(ctx, dt);
        } else if (game_.phase == RunPhase::Playing) {
            UpdateRunGameplay(ctx, dt);
        } else {
            if (ctx.input.IsPressed(GameAction::RetryRun)) {
                const ContractId activeContract = game_.activeContract;
                ctx.commands.Enqueue([this, activeContract]() {
                    ResetEntireRun(true, activeContract);
                });
            } else if (ctx.input.IsPressed(GameAction::ReturnToHub)) {
                ctx.commands.Enqueue([this]() {
                    hubStation_ = HubStation::None;
                    ResetEntireRun(false, ContractId::WindRuins);
                });
            }
        }
    }

    UpdateNetwork(dt);
}

void ArcaneHeistApp::LateUpdate(engine::EngineContext& ctx, float dt, float alpha) {
    const bool isMenu = (game_.phase == RunPhase::MainMenu);
    ctx.window.SetCursorLocked(!IsUIOpen());

    shoulderCurrent_ += (shoulderTarget_ - shoulderCurrent_) * std::min(1.0f, dt * 12.0f);

    renderPlayer_ = player_;
    renderPlayer_.position = player_.GetInterpolatedPosition(alpha);

    activeCamera_ = BuildPlayerCamera(renderPlayer_, GetActiveWorld(), viewMode_, shoulderCurrent_);
    if (!isMenu && game_.screenShakeTimer > 0.0f) {
        const float amt = game_.screenShakeIntensity * (game_.screenShakeTimer / 0.22f);
        const float sx = ((static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f) * amt;
        const float sy = ((static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f) * amt;
        activeCamera_.position.x += sx;
        activeCamera_.position.y += sy;
        activeCamera_.target.x += sx * 0.6f;
        activeCamera_.target.y += sy * 0.6f;
    }
    if (isMenu) {
        const float t = static_cast<float>(ctx.window.GetElapsedTime()) * 0.18f;
        activeCamera_.position   = Vector3{ std::sin(t) * 16.0f, 8.5f, std::cos(t) * 16.0f };
        activeCamera_.target     = Vector3{ 0.0f, 1.2f, -2.0f };
        activeCamera_.up         = Vector3{ 0.0f, 1.0f, 0.0f };
        activeCamera_.fovy       = 55.0f;
        activeCamera_.projection = CAMERA_PERSPECTIVE;
    }
}

void ArcaneHeistApp::Render(engine::EngineContext& ctx, float /*alpha*/) {
    const bool isMenu = (game_.phase == RunPhase::MainMenu);
    const bool isHub  = IsHubOrMenu();
    const bool uiOpen = IsUIOpen();
    const World& activeWorld = GetActiveWorld();

    // Passes 1..4 (3D): OpaqueScenery -> SkinnedActors -> TranslucentMesh -> UnlitVfx
    sceneView_.Render3DScene(
        ctx.renderer, activeWorld, renderPlayer_, playerAnim_, magic_, game_, activeCamera_,
        ctx.window.GetWidth(), ctx.window.GetHeight(), ctx.window.GetElapsedTime(),
        !isMenu, viewMode_ == CameraModeView::FirstPerson, isHub,
        net_.GetRemotePlayers(), net_.GetActivePings()
    );

    // Pass 5 (2D Screen-Space): HUD & Menus interativos
    HudViewState viewState{
        hubStation_, pausePage_, drag_, viewMode_, masterVolume_, fpsPresetIndex_,
        showDebugHud_, mapExpanded_, partyMenuOpen_, hubPrompt_,
        saveSlots_, savePreviews_, selectedSaveIdx_, menuEditField_,
        isMenu, isHub, uiOpen
    };

    HudCallbacks callbacks{
        [this]() { ApplyUpgradesToPlayer(); },
        [this, &ctx](bool goToPlaying, ContractId contract) {
            ctx.commands.Enqueue([this, goToPlaying, contract]() {
                hubStation_ = HubStation::None;
                ResetEntireRun(goToPlaying, contract);
            });
        },
        [this](int slotIdx) {
            FlushIdentitySave();
            selectedSaveIdx_ = slotIdx;
            menuEditField_ = 0;
            LoadSelectedSave();
        },
        [this](int slotIdx) {
            FlushIdentitySave();
            DeleteSaveSlot(saveSlots_[slotIdx]);
            RefreshSaveSlots();
            LoadSelectedSave();
        },
        [this]() {
            if (saveSlots_.size() < 4) {
                FlushIdentitySave();
                CreateNextSaveSlot();
                RefreshSaveSlots();
                selectedSaveIdx_ = static_cast<int>(saveSlots_.size()) - 1;
                LoadSelectedSave();
            } else {
                audioDirector_.PlayUIError();
            }
        },
        [this, &ctx]() {
            menuEditField_ = 0;
            FlushIdentitySave();
            ctx.commands.Enqueue([this]() {
                LoadSelectedSave();
                ResetEntireRun(false, ContractId::WindRuins);
                audioDirector_.PlayUIOpen();
            });
        },
        [this, &ctx]() {
            ctx.commands.Enqueue([this]() {
                game_.save.Save();
                pausePage_ = PausePage::None;
                hubStation_ = HubStation::None;
                RefreshSaveSlots();
                game_.phase = RunPhase::MainMenu;
            });
        },
        [this](int fieldId) {
            FlushIdentitySave();
            menuEditField_ = (menuEditField_ == fieldId) ? 0 : fieldId;
        }
    };

    GameHudAndMenus::RenderAll(ctx, ui_, audioDirector_, activeWorld, player_, renderPlayer_,
                               magic_, game_, net_, activeCamera_, viewState, callbacks);
}

void ArcaneHeistApp::OnShutdown(engine::EngineContext& /*ctx*/) {
    FlushIdentitySave();
    ui_.Shutdown();
}

bool ArcaneHeistApp::IsHubOrMenu() const {
    return game_.phase == RunPhase::Hub || game_.phase == RunPhase::MainMenu;
}

bool ArcaneHeistApp::IsUIOpen() const {
    const bool isMenu = (game_.phase == RunPhase::MainMenu);
    const bool isEnd  = (game_.phase == RunPhase::Extracted || game_.phase == RunPhase::Defeated);
    const bool hubUi  = (game_.phase == RunPhase::Hub && hubStation_ != HubStation::None);
    const bool runUi  = (game_.phase == RunPhase::Playing && (game_.openVaultIndex != -1 || game_.inventoryOpen));
    return isMenu || partyMenuOpen_ || (pausePage_ != PausePage::None) || isEnd || hubUi || runUi;
}

const World& ArcaneHeistApp::GetActiveWorld() const {
    if (IsHubOrMenu()) return hubWorld_;
    if (game_.activeContract == ContractId::SolarTower) return solarWorld_;
    if (game_.activeContract == ContractId::ArcaneAbyss) return abyssWorld_;
    return windWorld_;
}

void ArcaneHeistApp::ApplyUpgradesToPlayer() {
    player_.maxHp   = game_.save.GetMaxHp();
    player_.hp      = player_.maxHp;
    player_.maxMana = game_.save.GetMaxMana();
    player_.mana    = player_.maxMana;
}

void ArcaneHeistApp::ResetEntireRun(bool goToPlaying, ContractId contract) {
    player_.SnapPosition(goToPlaying ? Vector3{ 0.0f, 0.0f, 6.0f } : Vector3{ 0.0f, 0.0f, 5.0f });
    player_.velocity = Vector3{ 0.0f, 0.0f, 0.0f };
    player_.yaw = 0.0f;
    player_.pitch = -0.15f;
    player_.grounded = true;
    player_.impulseTimer = 0.0f;
    player_.chargeTime = 0.0f;
    ApplyUpgradesToPlayer();

    playerAnim_.Reset();
    magic_.ClearAll();

    float avgPower = -1.0f;
    int playerCount = 1;
    if (net_.IsConnected()) {
        net_.GetRunScaling(ComputeLocalPower(), avgPower, playerCount);
    }

    game_.ResetRun(goToPlaying, contract, avgPower, playerCount);
    renderPlayer_ = player_;
}

float ArcaneHeistApp::ComputeLocalPower() const {
    return static_cast<float>(game_.save.damageLevel) * 1.0f
         + static_cast<float>(game_.save.hpLevel) * 0.5f
         + static_cast<float>(game_.save.manaLevel) * 0.4f
         + (game_.save.equippedGrimoireId >= 0 ? 2.0f : 0.0f);
}

void ArcaneHeistApp::RefreshSaveSlots() {
    saveSlots_ = ListSaveSlots();
    savePreviews_.clear();
    savePreviews_.reserve(saveSlots_.size());
    for (const auto& path : saveSlots_) {
        SaveData preview{};
        preview.Load(path.c_str());
        savePreviews_.push_back(std::move(preview));
    }
    if (selectedSaveIdx_ >= static_cast<int>(saveSlots_.size())) {
        selectedSaveIdx_ = 0;
    }
}

void ArcaneHeistApp::LoadSelectedSave() {
    FlushIdentitySave();
    if (saveSlots_.empty()) RefreshSaveSlots();
    if (selectedSaveIdx_ >= static_cast<int>(saveSlots_.size())) selectedSaveIdx_ = 0;

    game_.save = SaveData{};
    game_.save.Load(saveSlots_[selectedSaveIdx_].c_str());
    if (selectedSaveIdx_ < static_cast<int>(savePreviews_.size())) {
        savePreviews_[selectedSaveIdx_] = game_.save;
    }
    net_.SetIdentity(game_.save.playerName.c_str(), game_.save.clanTag.c_str());
}

void ArcaneHeistApp::SyncEditedIdentityInMemory() {
    identityDirty_ = true;
    net_.SetIdentity(game_.save.playerName.c_str(), game_.save.clanTag.c_str());
    if (selectedSaveIdx_ >= 0 && selectedSaveIdx_ < static_cast<int>(savePreviews_.size())) {
        savePreviews_[selectedSaveIdx_].playerName = game_.save.playerName;
        savePreviews_[selectedSaveIdx_].clanTag    = game_.save.clanTag;
    }
}

void ArcaneHeistApp::FlushIdentitySave() {
    if (!identityDirty_) return;
    game_.save.Save();
    identityDirty_ = false;
}

void ArcaneHeistApp::EmitTacticalPing(float maxRayDist, float fallbackDist, bool isHub) {
    const Vector3 aimDir = player_.GetAimDirection();
    const Vector3 eyePos = Vector3Add(player_.position, Vector3{ 0.0f, Player::kEyeHeight, 0.0f });
    Vector3 pingPos = Vector3Add(eyePos, Vector3Scale(aimDir, fallbackDist));
    if (aimDir.y < -0.05f) {
        const float tGround = -eyePos.y / aimDir.y;
        if (tGround > 0.5f && tGround < maxRayDist) {
            pingPos = Vector3Add(eyePos, Vector3Scale(aimDir, tGround));
        }
    }
    net_.SendPing(pingPos, isHub);
    audioDirector_.PlayUIClick();
}

void ArcaneHeistApp::UpdateHubGameplay(engine::EngineContext& ctx, float dt) {
    const auto& input = ctx.input;

    if (hubStation_ != HubStation::None && input.IsPressed(GameAction::Interact)) {
        hubStation_ = HubStation::None;
    } else if (hubStation_ == HubStation::None) {
        if (Vector3Distance(player_.position, kStashPos) <= 3.6f) {
            hubPrompt_ = "[F] Abrir Bau Permanente";
            if (input.IsPressed(GameAction::Interact)) hubStation_ = HubStation::Stash;
        } else if (Vector3Distance(player_.position, kAlchemyPos) <= 3.6f) {
            hubPrompt_ = "[F] Abrir Estacao de Alquimia";
            if (input.IsPressed(GameAction::Interact)) hubStation_ = HubStation::Alchemy;
        } else if (Vector3Distance(player_.position, kForgePos) <= 3.6f) {
            hubPrompt_ = "[F] Abrir Forja / Upgrades";
            if (input.IsPressed(GameAction::Interact)) hubStation_ = HubStation::Forge;
        } else if (Vector3Distance(player_.position, kPortalPos) <= 3.6f) {
            hubPrompt_ = "[F] Escolher Contrato / Mapa";
            if (input.IsPressed(GameAction::Interact)) hubStation_ = HubStation::Contracts;
        }
    }

    if (hubStation_ == HubStation::None) {
        if (input.IsPressed(GameAction::Slot1))      player_.activeClass = ClassType::FireMage;
        else if (input.IsPressed(GameAction::Slot2)) player_.activeClass = ClassType::GravityWarrior;
        else if (input.IsPressed(GameAction::Slot3)) player_.activeClass = ClassType::ShadowWarlock;
        else if (input.IsPressed(GameAction::Slot4)) player_.activeClass = ClassType::WindDruid;
        else if (input.IsPressed(GameAction::Slot5)) player_.activeClass = ClassType::SpaceSorcerer;
    }

    if (hubStation_ == HubStation::Forge) {
        const int hpCost   = game_.save.GetUpgradeCost(game_.save.hpLevel);
        const int manaCost = game_.save.GetUpgradeCost(game_.save.manaLevel);
        const int dmgCost  = game_.save.GetUpgradeCost(game_.save.damageLevel);
        const int bagCost  = game_.save.GetUpgradeCost(game_.save.backpackLevel);

        if (input.IsPressed(GameAction::ForgeUpgradeHp) && game_.save.bankGold >= hpCost) {
            game_.save.bankGold -= hpCost;
            game_.save.hpLevel++;
            game_.save.Save();
            ApplyUpgradesToPlayer();
            audioDirector_.PlayPickup();
        } else if (input.IsPressed(GameAction::ForgeUpgradeMana) && game_.save.bankGold >= manaCost) {
            game_.save.bankGold -= manaCost;
            game_.save.manaLevel++;
            game_.save.Save();
            ApplyUpgradesToPlayer();
            audioDirector_.PlayPickup();
        } else if (input.IsPressed(GameAction::ForgeUpgradeDmg) && game_.save.bankGold >= dmgCost) {
            game_.save.bankGold -= dmgCost;
            game_.save.damageLevel++;
            game_.save.Save();
            audioDirector_.PlayPickup();
        } else if (input.IsPressed(GameAction::ForgeUpgradeBag) &&
                   game_.save.bankGold >= bagCost && game_.save.GetBackpackMaxSlots() < 24) {
            game_.save.bankGold -= bagCost;
            game_.save.backpackLevel++;
            game_.save.Save();
            audioDirector_.PlayPickup();
        }
    }

    if (!IsUIOpen()) {
        if (input.IsPressed(GameAction::ToggleCameraView)) {
            viewMode_ = (viewMode_ == CameraModeView::FirstPerson)
                ? CameraModeView::ThirdPerson
                : CameraModeView::FirstPerson;
        }
        if (viewMode_ == CameraModeView::ThirdPerson && input.IsPressed(GameAction::SwapShoulder)) {
            shoulderTarget_ = -shoulderTarget_;
        }
        if (input.IsPressed(GameAction::TacticalPing)) {
            EmitTacticalPing(45.0f, 14.0f, true);
        }

        const Vector3 aimDir = player_.GetAimDirection();
        if (input.IsDown(GameAction::PrimaryFire)) {
            player_.chargeTime = std::min(0.60f, player_.chargeTime + dt);
        } else if (input.IsReleased(GameAction::PrimaryFire)) {
            const float chargeRatio = std::clamp(player_.chargeTime / 0.60f, 0.0f, 1.0f);
            player_.chargeTime = 0.0f;
            if (magic_.TryCastPrimary(player_, aimDir, chargeRatio, true, &ctx.events)) {
                const Vector3 spawnPos = Vector3Add(player_.position, Vector3{ 0.0f, Player::kEyeHeight - 0.12f, 0.0f });
                net_.SendSpellCast(0, spawnPos, aimDir, player_.activeClass, true);
            }
        }
    }
}

void ArcaneHeistApp::UpdateRunGameplay(engine::EngineContext& ctx, float dt) {
    const auto& input = ctx.input;

    if (input.IsPressed(GameAction::ToggleInventory)) {
        if (game_.openVaultIndex != -1) {
            game_.openVaultIndex = -1;
            game_.inventoryOpen = false;
        } else {
            game_.inventoryOpen = !game_.inventoryOpen;
        }
    }

    if (input.IsPressed(GameAction::Slot3)) {
        if (game_.backpack.ConsumeItem(8)) {
            player_.hp = std::min(player_.maxHp, player_.hp + 45.0f);
            ctx.events.Publish(EvConsumableUsed{ 8 });
            game_.ShowMessage("Pocao de Vida usada! (+45 HP)", 1.8f);
        }
    } else if (input.IsPressed(GameAction::Slot4)) {
        if (game_.backpack.ConsumeItem(9)) {
            player_.mana = std::min(player_.maxMana, player_.mana + 50.0f);
            ctx.events.Publish(EvConsumableUsed{ 9 });
            game_.ShowMessage("Elixir de Mana usado! (+50 Mana)", 1.8f);
        }
    }

    if (!IsUIOpen()) {
        if (input.IsPressed(GameAction::ToggleCameraView)) {
            viewMode_ = (viewMode_ == CameraModeView::FirstPerson)
                ? CameraModeView::ThirdPerson
                : CameraModeView::FirstPerson;
        }
        if (viewMode_ == CameraModeView::ThirdPerson && input.IsPressed(GameAction::SwapShoulder)) {
            shoulderTarget_ = -shoulderTarget_;
        }
        if (input.IsPressed(GameAction::TacticalPing)) {
            EmitTacticalPing(55.0f, 16.0f, false);
        }

        const Vector3 aimDir = player_.GetAimDirection();
        if (input.IsDown(GameAction::PrimaryFire)) {
            player_.chargeTime = std::min(0.60f, player_.chargeTime + dt);
        } else if (input.IsReleased(GameAction::PrimaryFire)) {
            const float chargeRatio = std::clamp(player_.chargeTime / 0.60f, 0.0f, 1.0f);
            player_.chargeTime = 0.0f;
            if (magic_.TryCastPrimary(player_, aimDir, chargeRatio, false, &ctx.events)) {
                const Vector3 spawnPos = Vector3Add(player_.position, Vector3{ 0.0f, Player::kEyeHeight - 0.12f, 0.0f });
                net_.SendSpellCast(0, spawnPos, aimDir, player_.activeClass, false);
            }
        }

        if (input.IsPressed(GameAction::SecondaryParry) && player_.parryCooldown <= 0.0f && player_.stamina >= 20.0f) {
            player_.stamina -= 20.0f;
            player_.parryTimer = 0.28f;
            player_.parryCooldown = 1.2f;
            audioDirector_.PlayUIEquip();
            magic_.SpawnBurst(Vector3Add(player_.position, Vector3{ 0.0f, 1.2f, 0.0f }),
                              Color{ 120, 235, 255, 255 }, 10, 3.0f);
        }
        if (input.IsPressed(GameAction::CastUtility1)) {
            magic_.TryCastUtility1(player_, aimDir, false, &ctx.events);
        }
        if (input.IsPressed(GameAction::CastUtility2)) {
            magic_.TryCastUtility2(player_, aimDir, false, &ctx.events);
        }
    }
}

void ArcaneHeistApp::UpdateNetwork(float dt) {
    const bool isHub = IsHubOrMenu();
    net_.Update(dt);

    if (net_.IsConnected()) {
        netSendTimer_ += dt;
        if (netSendTimer_ >= 0.05f) {
            netSendTimer_ = 0.0f;
            net_.SendLocalState(player_.position, player_.yaw, player_.pitch, player_.activeClass,
                                isHub, playerAnim_.GetNetworkState(), ComputeLocalPower());
        }

        if (net_.GetRole() == NetRole::Host && game_.phase == RunPhase::Playing) {
            worldSyncTimer_ += dt;
            if (worldSyncTimer_ >= 0.10f) {
                worldSyncTimer_ = 0.0f;
                worldSyncBuffer_.clear();
                worldSyncBuffer_.reserve(game_.enemies.size());
                for (const auto& e : game_.enemies) {
                    worldSyncBuffer_.push_back(NetEnemySync{
                        e.position.x, e.position.y, e.position.z, e.hp, e.alive ? uint8_t(1) : uint8_t(0)
                    });
                }
                uint16_t vMask = 0;
                for (size_t vi = 0; vi < game_.vaults.size() && vi < 16; ++vi) {
                    if (game_.vaults[vi].opened) vMask |= static_cast<uint16_t>(1u << vi);
                }
                net_.SendWorldSync(worldSyncBuffer_, vMask);
            }
        } else if (net_.GetRole() == NetRole::Client && game_.phase == RunPhase::Playing) {
            uint16_t vMask = 0;
            if (net_.ConsumeWorldSync(worldSyncBuffer_, vMask)) {
                const float blend = 1.0f - std::exp(-14.0f * std::max(dt, 0.016f));
                for (size_t ei = 0; ei < worldSyncBuffer_.size() && ei < game_.enemies.size(); ++ei) {
                    const auto& es = worldSyncBuffer_[ei];
                    game_.enemies[ei].position = Vector3Lerp(
                        game_.enemies[ei].position, Vector3{ es.x, es.y, es.z }, blend);
                    game_.enemies[ei].hp    = es.hp;
                    game_.enemies[ei].alive = (es.alive != 0);
                }
                for (size_t vi = 0; vi < game_.vaults.size() && vi < 16; ++vi) {
                    if ((vMask & (1u << vi)) != 0) {
                        game_.vaults[vi].opened = true;
                    }
                }
            }
        }
    }

    for (const auto& ev : net_.ConsumeSpellEvents()) {
        if (ev.isHub != isHub) continue;
        if (ev.spellKind == 0) {
            const bool isFire = (ev.activeClass == ClassType::FireMage);
            const Vector3 dir = Vector3Normalize(ev.dir);
            Projectile p{};
            p.position   = Vector3Add(ev.origin, Vector3Scale(dir, 0.85f));
            p.velocity   = Vector3Scale(dir, isFire ? 34.0f : 20.0f);
            p.radius     = isFire ? 0.20f : 0.34f;
            p.lifetime   = 2.6f;
            p.damage     = 0.0f;
            p.color      = isFire ? Color{ 255, 128, 40, 255 } : Color{ 165, 92, 255, 255 };
            p.ownerClass = ev.activeClass;
            magic_.projectiles.Push(p);
        }
    }

    for (const auto& hit : net_.ConsumeHitEvents()) {
        if (game_.phase == RunPhase::Playing) {
            player_.hp = std::max(0.0f, player_.hp - hit.damage);
            game_.AddKillFeed(TextFormat("PvP: recebeu -%.0f HP!", hit.damage), Color{ 255, 85, 95, 255 });
            if (player_.hp <= 0.0f) {
                game_.phase = RunPhase::Defeated;
                game_.save.Save();
                game_.ShowMessage("Voce foi eliminado em PvP!", 4.0f);
            }
        }
    }
}
