#include "raylib.h"
#include "raymath.h"
#include "audio.h"
#include "camera.h"
#include "crash_log.h"
#include "game.h"
#include "inventory.h"
#include "inventory_ui.h"
#include "magic.h"
#include "net.h"
#include "player.h"
#include "renderer.h"
#include "ui.h"
#include "world.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>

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

static void ApplyUpgradesToPlayer(Player& player, const SaveData& save) {
    player.maxHp = save.GetMaxHp();
    player.hp = player.maxHp;
    player.maxMana = save.GetMaxMana();
    player.mana = player.maxMana;
}

static void ResetEntireRun(Player& player, MagicSystem& magic, ExtractionState& game, bool goToPlaying) {
    player.position = goToPlaying ? Vector3{ 0.0f, 0.0f, 6.0f } : Vector3{ 0.0f, 0.0f, 5.0f };
    player.velocity = Vector3{ 0.0f, 0.0f, 0.0f };
    player.yaw = 0.0f;
    player.pitch = -0.15f;
    player.grounded = true;
    player.impulseTimer = 0.0f;
    ApplyUpgradesToPlayer(player, game.save);

    magic.projectiles.clear();
    magic.tempPlatforms.clear();
    magic.shockwaves.clear();
    magic.particles.clear();
    magic.primaryCooldown = 0.0f;
    magic.utility1Cooldown = 0.0f;
    magic.utility2Cooldown = 0.0f;

    game.ResetRun(goToPlaying);
}

static bool DrawGridItemSlot(const UIManager& ui, Rectangle rect, const ItemInstance& item, const char* hint, float s) {
    const ItemDef& def = GetItemDef(item.id);
    Color rColor = GetRarityColor(def.rarity);
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, rect);

    Color bg = hovered ? Color{ 44, 56, 76, 242 } : Color{ 24, 32, 46, 228 };
    ui.DrawPanel(rect, bg, rColor, 0.16f);

    ui.DrawTextSmooth(def.name, rect.x + 8.0f * s, rect.y + 7.0f * s, 13.0f * s, rColor);
    ui.DrawTextSmooth(TextFormat("%s  x%d", GetRarityName(def.rarity), item.quantity),
                      rect.x + 8.0f * s, rect.y + 26.0f * s, 11.0f * s, Color{ 205, 214, 228, 255 });
    ui.DrawTextSmooth(TextFormat("%dg", def.valueGold),
                      rect.x + 8.0f * s, rect.y + 42.0f * s, 11.0f * s, GOLD);

    if (hovered && hint) {
        float hw = ui.MeasureTextSmooth(hint, 11.0f * s);
        ui.DrawTextSmooth(hint, rect.x + rect.width - hw - 8.0f * s, rect.y + 42.0f * s, 11.0f * s, Color{ 120, 225, 255, 255 });
    }

    return hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

int main() {
    CrashLog::Init();
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_MAXIMIZED);
    InitWindow(1280, 720, "Arcane Heist");
    {
        const int monitor = GetCurrentMonitor();
        const int monW = GetMonitorWidth(monitor);
        const int monH = GetMonitorHeight(monitor);
        if (monW > 0 && monH > 0) {
            SetWindowSize(monW, monH);
        }
        MaximizeWindow();
    }
    SetExitKey(KEY_NULL);
    SetTargetFPS(0);
    DisableCursor();

    NetManager net;
    SoundSystem audio;
    audio.Init();
    UIManager ui;
    ui.Init();
    ui.SetSoundSystem(&audio);
    DragState drag{};

    float masterVolume = 0.8f;
    SetMasterVolume(masterVolume);
    const int fpsPresets[] = { 0, 240, 144, 60 };
    const char* fpsLabels[] = { "Ilimitado", "240 FPS", "144 FPS", "60 FPS" };
    int fpsPresetIndex = 0;

    World windWorld = World::CreateTestArena();
    World solarWorld = World::CreateSolarTower();
    World abyssWorld = World::CreateArcaneAbyss();
    World hubWorld = World::CreateHubIsland();
    Player player{};
    MagicSystem magic{};
    ExtractionState game{};
    ExtractionState emptyState{};
    std::vector<std::string> saveSlots = ListSaveSlots();
    int selectedSaveIdx = 0;
    int menuEditField = 0; // 0 = nenhum, 1 = nome, 2 = tag do clã
    auto loadSelectedSave = [&]() {
        if (saveSlots.empty()) saveSlots = ListSaveSlots();
        if (selectedSaveIdx >= static_cast<int>(saveSlots.size())) selectedSaveIdx = 0;
        game.save = SaveData{};
        game.save.Load(saveSlots[selectedSaveIdx].c_str());
        net.SetIdentity(game.save.playerName.c_str(), game.save.clanTag.c_str());
    };
    loadSelectedSave();
    ResetEntireRun(player, magic, game, false);
    game.phase = RunPhase::MainMenu;

    Renderer renderer;
    renderer.Init();

    const Vector3 kStashPos{ -6.0f, 0.0f, -3.0f };
    const Vector3 kAlchemyPos{ -6.0f, 0.0f, 4.5f };
    const Vector3 kForgePos{  6.0f, 0.0f, -3.0f };
    const Vector3 kDummyPos{  6.0f, 0.95f, 4.5f };
    const Vector3 kPortalPos{ 0.0f, 0.0f, -8.5f };

    HubStation hubStation = HubStation::None;
    PausePage pausePage = PausePage::None;
    CameraModeView viewMode = CameraModeView::ThirdPerson;
    float shoulderTarget = 1.0f;   // +1 = ombro direito, -1 = ombro esquerdo
    float shoulderCurrent = 1.0f;
    bool showDebugHud = false;
    bool mapExpanded = false;
    bool partyMenuOpen = false;
    bool cursorEnabled = false;
    bool shouldQuit = false;
    float netSendTimer = 0.0f;

    while (!WindowShouldClose() && !shouldQuit) {
        const float dt = GetFrameTime();

        const bool altHeld = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
        if (altHeld && IsKeyPressed(KEY_Q)) {
            game.save.Save();
            shouldQuit = true;
        }
        if (IsKeyPressed(KEY_F11) || (altHeld && IsKeyPressed(KEY_ENTER))) {
            ToggleFullscreen();
        }
        if (IsKeyPressed(KEY_F3)) {
            showDebugHud = !showDebugHud;
        }

        // Tratamento centralizado do botão ESC (ignorado no Menu Inicial)
        if (IsKeyPressed(KEY_ESCAPE) && game.phase != RunPhase::MainMenu) {
            if (pausePage == PausePage::Settings) {
                pausePage = PausePage::Main;
            } else if (pausePage == PausePage::Main) {
                pausePage = PausePage::None;
            } else if (partyMenuOpen) {
                partyMenuOpen = false;
            } else if (hubStation != HubStation::None) {
                hubStation = HubStation::None;
            } else if (game.openVaultIndex != -1 || game.inventoryOpen) {
                game.openVaultIndex = -1;
                game.inventoryOpen = false;
            } else {
                pausePage = PausePage::Main;
            }
        }

        if (pausePage == PausePage::None && game.phase != RunPhase::MainMenu) {
            if (IsKeyPressed(KEY_M)) {
                mapExpanded = !mapExpanded;
            }
            if (IsKeyPressed(KEY_P)) {
                partyMenuOpen = !partyMenuOpen;
            }
            if (IsKeyPressed(KEY_F5)) {
                if (net.StartHost(NetManager::kDefaultPort)) {
                    const char* ip = NetManager::GetBestLocalIP();
                    const char* copyStr = TextFormat("%s:%u", ip, NetManager::kDefaultPort);
                    SetClipboardText(copyStr);
                    game.ShowMessage(TextFormat("Host aberto! IP copiado: %s", copyStr), 4.0f);
                }
            } else if (IsKeyPressed(KEY_F6)) {
                const char* clip = GetClipboardText();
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
                if (net.Connect(targetIp, targetPort)) {
                    game.ShowMessage(TextFormat("Conectando em %s:%u...", targetIp, targetPort), 3.0f);
                }
            } else if (IsKeyPressed(KEY_F7)) {
                net.Disconnect();
                game.ShowMessage("Desconectado da rede.", 2.0f);
            }
        }

        const bool isMenu = (game.phase == RunPhase::MainMenu);
        const bool isHub = (game.phase == RunPhase::Hub || isMenu);
        const World& activeWorld = isHub ? hubWorld
            : (game.activeContract == ContractId::SolarTower ? solarWorld
            : (game.activeContract == ContractId::ArcaneAbyss ? abyssWorld : windWorld));

        bool uiOpen = isMenu || partyMenuOpen || (pausePage != PausePage::None) || (game.phase == RunPhase::Extracted || game.phase == RunPhase::Defeated);
        const char* hubPrompt = nullptr;

        if (isMenu && menuEditField != 0) {
            std::string& targetStr = (menuEditField == 1) ? game.save.playerName : game.save.clanTag;
            size_t maxLen = (menuEditField == 1) ? 16 : 5;
            int ch = GetCharPressed();
            while (ch > 0) {
                if (ch >= 32 && ch <= 125 && targetStr.size() < maxLen) {
                    targetStr.push_back(static_cast<char>(ch));
                    game.save.Save();
                    net.SetIdentity(game.save.playerName.c_str(), game.save.clanTag.c_str());
                }
                ch = GetCharPressed();
            }
            if (IsKeyPressed(KEY_BACKSPACE) && !targetStr.empty()) {
                targetStr.pop_back();
                game.save.Save();
                net.SetIdentity(game.save.playerName.c_str(), game.save.clanTag.c_str());
            }
            if (IsKeyPressed(KEY_ENTER)) {
                menuEditField = 0;
            }
        }

        if (pausePage == PausePage::None && !isMenu) {
            if (isHub) {
                if (hubStation != HubStation::None && IsKeyPressed(KEY_F)) {
                    hubStation = HubStation::None;
                } else if (hubStation == HubStation::None) {
                    const float dStash = Vector3Distance(player.position, kStashPos);
                    const float dAlchemy = Vector3Distance(player.position, kAlchemyPos);
                    const float dForge = Vector3Distance(player.position, kForgePos);
                    const float dPortal = Vector3Distance(player.position, kPortalPos);

                    if (dStash <= 3.6f) {
                        hubPrompt = "[F] Abrir Bau Permanente";
                        if (IsKeyPressed(KEY_F)) hubStation = HubStation::Stash;
                    } else if (dAlchemy <= 3.6f) {
                        hubPrompt = "[F] Abrir Estacao de Alquimia";
                        if (IsKeyPressed(KEY_F)) hubStation = HubStation::Alchemy;
                    } else if (dForge <= 3.6f) {
                        hubPrompt = "[F] Abrir Forja / Upgrades";
                        if (IsKeyPressed(KEY_F)) hubStation = HubStation::Forge;
                    } else if (dPortal <= 3.6f) {
                        hubPrompt = "[F] Escolher Contrato / Mapa";
                        if (IsKeyPressed(KEY_F)) hubStation = HubStation::Contracts;
                    }
                }

                if (hubStation == HubStation::None) {
                    if (IsKeyPressed(KEY_ONE)) player.activeClass = ClassType::FireMage;
                    else if (IsKeyPressed(KEY_TWO)) player.activeClass = ClassType::GravityWarrior;
                    else if (IsKeyPressed(KEY_THREE)) player.activeClass = ClassType::ShadowWarlock;
                    else if (IsKeyPressed(KEY_FOUR)) player.activeClass = ClassType::WindDruid;
                    else if (IsKeyPressed(KEY_FIVE)) player.activeClass = ClassType::SpaceSorcerer;
                }

                if (hubStation == HubStation::Forge) {
                    int hpCost = game.save.GetUpgradeCost(game.save.hpLevel);
                    int manaCost = game.save.GetUpgradeCost(game.save.manaLevel);
                    int dmgCost = game.save.GetUpgradeCost(game.save.damageLevel);

                    if (IsKeyPressed(KEY_Z) && game.save.bankGold >= hpCost) {
                        game.save.bankGold -= hpCost;
                        game.save.hpLevel++;
                        game.save.Save();
                        ApplyUpgradesToPlayer(player, game.save);
                    } else if (IsKeyPressed(KEY_X) && game.save.bankGold >= manaCost) {
                        game.save.bankGold -= manaCost;
                        game.save.manaLevel++;
                        game.save.Save();
                        ApplyUpgradesToPlayer(player, game.save);
                    } else if (IsKeyPressed(KEY_C) && game.save.bankGold >= dmgCost) {
                        game.save.bankGold -= dmgCost;
                        game.save.damageLevel++;
                        game.save.Save();
                    }
                }

                uiOpen = uiOpen || (hubStation != HubStation::None);
                if (!uiOpen) {
                    if (IsKeyPressed(KEY_V)) {
                        viewMode = (viewMode == CameraModeView::FirstPerson)
                            ? CameraModeView::ThirdPerson
                            : CameraModeView::FirstPerson;
                    }
                    if (viewMode == CameraModeView::ThirdPerson && IsKeyPressed(KEY_X)) {
                        shoulderTarget = -shoulderTarget;
                    }
                    if (IsKeyPressed(KEY_G)) {
                        Vector3 aimDir = player.GetAimDirection();
                        Vector3 eyePos = Vector3Add(player.position, Vector3{ 0.0f, Player::kEyeHeight, 0.0f });
                        Vector3 pingPos = Vector3Add(eyePos, Vector3Scale(aimDir, 14.0f));
                        if (aimDir.y < -0.05f) {
                            float tGround = -eyePos.y / aimDir.y;
                            if (tGround > 0.5f && tGround < 45.0f) {
                                pingPos = Vector3Add(eyePos, Vector3Scale(aimDir, tGround));
                            }
                        }
                        net.SendPing(pingPos, true);
                        audio.PlayUIClick();
                    }
                    player.Update(activeWorld, magic.tempPlatforms, dt, 1.0f, game.save.GetSpeedMultiplier());
                    Vector3 aimDir = player.GetAimDirection();
                    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                        float prevCd = magic.primaryCooldown;
                        magic.TryCastPrimary(player, aimDir);
                        if (prevCd <= 0.0f && magic.primaryCooldown > 0.0f) {
                            audio.PlayCast(player.activeClass);
                        }
                    }
                    magic.Update(activeWorld, dt);
                    // Boneco de Treino no Hub: checa acerto de projéteis
                    for (auto pit = magic.projectiles.begin(); pit != magic.projectiles.end();) {
                        if (Vector3Distance(pit->position, kDummyPos) <= 1.25f) {
                            float dealt = pit->damage * game.save.GetDamageMultiplier();
                            magic.SpawnBurst(pit->position, pit->color, 8, 4.0f);
                            game.TriggerHitFeedback(Vector3Add(pit->position, Vector3{ 0.0f, 0.35f, 0.0f }), dealt, pit->color, false);
                            game.ShowMessage(TextFormat("Boneco de Treino: -%.0f dano (%s)", dealt, MagicSystem::GetClassName(player.activeClass)), 1.8f);
                            pit = magic.projectiles.erase(pit);
                        } else {
                            ++pit;
                        }
                    }
                }
            } else if (game.phase == RunPhase::Playing) {
                if (IsKeyPressed(KEY_I) || IsKeyPressed(KEY_TAB)) {
                    if (game.openVaultIndex != -1) {
                        game.openVaultIndex = -1;
                        game.inventoryOpen = false;
                    } else {
                        game.inventoryOpen = !game.inventoryOpen;
                    }
                }

                if (IsKeyPressed(KEY_THREE)) {
                    if (game.backpack.ConsumeItem(8)) {
                        player.hp = std::min(player.maxHp, player.hp + 45.0f);
                        audio.PlayPickup();
                        game.ShowMessage("Pocao de Vida usada! (+45 HP)", 1.8f);
                    }
                } else if (IsKeyPressed(KEY_FOUR)) {
                    if (game.backpack.ConsumeItem(9)) {
                        player.mana = std::min(player.maxMana, player.mana + 50.0f);
                        audio.PlayPickup();
                        game.ShowMessage("Elixir de Mana usado! (+50 Mana)", 1.8f);
                    }
                }

                uiOpen = uiOpen || (game.openVaultIndex != -1 || game.inventoryOpen);
                if (!uiOpen) {
                    if (IsKeyPressed(KEY_V)) {
                        viewMode = (viewMode == CameraModeView::FirstPerson)
                            ? CameraModeView::ThirdPerson
                            : CameraModeView::FirstPerson;
                    }
                    if (viewMode == CameraModeView::ThirdPerson && IsKeyPressed(KEY_X)) {
                        shoulderTarget = -shoulderTarget;
                    }
                    if (IsKeyPressed(KEY_G)) {
                        Vector3 aimDir = player.GetAimDirection();
                        Vector3 eyePos = Vector3Add(player.position, Vector3{ 0.0f, Player::kEyeHeight, 0.0f });
                        Vector3 pingPos = Vector3Add(eyePos, Vector3Scale(aimDir, 16.0f));
                        if (aimDir.y < -0.05f) {
                            float tGround = -eyePos.y / aimDir.y;
                            if (tGround > 0.5f && tGround < 55.0f) {
                                pingPos = Vector3Add(eyePos, Vector3Scale(aimDir, tGround));
                            }
                        }
                        net.SendPing(pingPos, false);
                        audio.PlayUIClick();
                    }
                    const float gravScale = (game.activeModifier == RunModifier::LowGravity) ? 0.55f : 1.0f;
                    // Peso da mochila: carregar muitos itens reduz levemente a velocidade (até -18%)
                    float bagFill = (game.backpack.maxSlots > 0)
                        ? std::clamp(static_cast<float>(game.backpack.items.size()) / static_cast<float>(game.backpack.maxSlots), 0.0f, 1.0f)
                        : 0.0f;
                    float weightSpeedScale = 1.0f - bagFill * 0.18f;
                    player.Update(activeWorld, magic.tempPlatforms, dt, gravScale, game.save.GetSpeedMultiplier() * weightSpeedScale);
                    Vector3 aimDir = player.GetAimDirection();

                    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                        player.chargeTime = std::min(0.60f, player.chargeTime + dt);
                    } else if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
                        float chargeRatio = std::clamp(player.chargeTime / 0.60f, 0.0f, 1.0f);
                        player.chargeTime = 0.0f;
                        float prevCd = magic.primaryCooldown;
                        magic.TryCastPrimary(player, aimDir, chargeRatio);
                        if (prevCd <= 0.0f && magic.primaryCooldown > 0.0f) {
                            audio.PlayCast(player.activeClass);
                            Vector3 spawnPos = Vector3Add(player.position, Vector3{ 0.0f, Player::kEyeHeight - 0.12f, 0.0f });
                            net.SendSpellCast(0, spawnPos, aimDir, player.activeClass, isHub);
                        }
                    }
                    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && player.parryCooldown <= 0.0f && player.stamina >= 20.0f) {
                        player.stamina -= 20.0f;
                        player.parryTimer = 0.28f;
                        player.parryCooldown = 1.2f;
                        audio.PlayUIEquip();
                        magic.SpawnBurst(Vector3Add(player.position, Vector3{ 0.0f, 1.2f, 0.0f }), Color{ 120, 235, 255, 255 }, 10, 3.0f);
                    }
                    if (!altHeld && IsKeyPressed(KEY_Q)) {
                        magic.TryCastUtility1(player, aimDir);
                    }
                    if (IsKeyPressed(KEY_E)) {
                        magic.TryCastUtility2(player, aimDir);
                    }
                }

                magic.Update(activeWorld, dt);
                game.Update(player, activeWorld, magic, dt);
            } else {
                if (IsKeyPressed(KEY_R)) {
                    ResetEntireRun(player, magic, game, true);
                } else if (IsKeyPressed(KEY_H)) {
                    hubStation = HubStation::None;
                    ResetEntireRun(player, magic, game, false);
                }
            }
        }

        if (uiOpen && !cursorEnabled) {
            EnableCursor();
            cursorEnabled = true;
        } else if (!uiOpen && cursorEnabled) {
            DisableCursor();
            cursorEnabled = false;
        }

        net.Update(dt);
        netSendTimer += dt;
        if (net.IsConnected() && netSendTimer >= 0.05f) {
            netSendTimer = 0.0f;
            float localPower = static_cast<float>(game.save.damageLevel) * 1.0f
                             + static_cast<float>(game.save.hpLevel) * 0.5f
                             + static_cast<float>(game.save.manaLevel) * 0.4f
                             + (game.save.equippedGrimoireId >= 0 ? 2.0f : 0.0f);
            net.SendLocalState(player.position, player.yaw, player.pitch, player.activeClass, isHub, renderer.GetLocalAnimState(), localPower);
            if (net.GetRole() == NetRole::Host && game.phase == RunPhase::Playing) {
                static float worldSyncTimer = 0.0f;
                worldSyncTimer += dt;
                if (worldSyncTimer >= 0.10f) {
                    worldSyncTimer = 0.0f;
                    std::vector<NetEnemySync> es;
                    es.reserve(game.enemies.size());
                    for (const auto& e : game.enemies) {
                        es.push_back(NetEnemySync{ e.position.x, e.position.y, e.position.z, e.hp, e.alive ? uint8_t(1) : uint8_t(0) });
                    }
                    uint16_t vMask = 0;
                    for (size_t vi = 0; vi < game.vaults.size() && vi < 16; ++vi) {
                        if (game.vaults[vi].opened) vMask |= static_cast<uint16_t>(1u << vi);
                    }
                    net.SendWorldSync(es, vMask);
                }
            } else if (net.GetRole() == NetRole::Client && game.phase == RunPhase::Playing) {
                std::vector<NetEnemySync> es;
                uint16_t vMask = 0;
                if (net.ConsumeWorldSync(es, vMask)) {
                    for (size_t ei = 0; ei < es.size() && ei < game.enemies.size(); ++ei) {
                        game.enemies[ei].position = Vector3Lerp(game.enemies[ei].position, Vector3{ es[ei].x, es[ei].y, es[ei].z }, 0.45f);
                        game.enemies[ei].hp = es[ei].hp;
                        game.enemies[ei].alive = (es[ei].alive != 0);
                    }
                    for (size_t vi = 0; vi < game.vaults.size() && vi < 16; ++vi) {
                        if ((vMask & (1u << vi)) != 0) {
                            game.vaults[vi].opened = true;
                        }
                    }
                }
            }
        }
        for (const auto& ev : net.ConsumeSpellEvents()) {
            if (ev.isHub != isHub) continue;
            if (ev.spellKind == 0) {
                bool isFire = (ev.activeClass == ClassType::FireMage);
                Vector3 dir = Vector3Normalize(ev.dir);
                Projectile p{};
                p.position = Vector3Add(ev.origin, Vector3Scale(dir, 0.85f));
                p.velocity = Vector3Scale(dir, isFire ? 34.0f : 20.0f);
                p.radius = isFire ? 0.20f : 0.34f;
                p.lifetime = 2.6f;
                p.damage = 0.0f;
                p.color = isFire ? Color{ 255, 128, 40, 255 } : Color{ 165, 92, 255, 255 };
                p.ownerClass = ev.activeClass;
                magic.projectiles.push_back(p);
            }
        }

        // PvP (Patch 5): colisão de projéteis locais com jogadores remotos rivais
        if (game.phase == RunPhase::Playing && net.IsConnected()) {
            const float dmgMult = game.save.GetDamageMultiplier();
            for (auto pit = magic.projectiles.begin(); pit != magic.projectiles.end();) {
                bool hitPlayer = false;
                if (pit->damage > 0.0f) {
                    for (const auto& [rid, rp] : net.GetRemotePlayers()) {
                        if (rp.isHub || net.IsFriendly(rp)) continue;
                        Vector3 rpCenter = Vector3Add(rp.position, Vector3{ 0.0f, Player::kHeight * 0.5f, 0.0f });
                        if (Vector3Distance(pit->position, rpCenter) <= Player::kRadius + pit->radius + 0.25f) {
                            float dealt = pit->damage * dmgMult;
                            net.SendPvPHit(rid, dealt);
                            magic.SpawnBurst(pit->position, pit->color, 8, 4.5f);
                            const char* rname = (rp.name[0] != '\0') ? rp.name : TextFormat("Player %u", rid);
                            game.AddKillFeed(TextFormat("PvP: acertou %s (-%.0f HP)", rname, dealt), Color{ 255, 130, 115, 255 });
                            hitPlayer = true;
                            break;
                        }
                    }
                }
                if (hitPlayer) pit = magic.projectiles.erase(pit);
                else ++pit;
            }
        }

        // PvP: aplica dano recebido de outros jogadores
        for (const auto& hit : net.ConsumeHitEvents()) {
            if (game.phase == RunPhase::Playing) {
                player.hp = std::max(0.0f, player.hp - hit.damage);
                game.AddKillFeed(TextFormat("PvP: recebeu -%.0f HP!", hit.damage), Color{ 255, 85, 95, 255 });
                if (player.hp <= 0.0f) {
                    game.phase = RunPhase::Defeated;
                    game.save.Save();
                    game.ShowMessage("Voce foi eliminado em PvP!", 4.0f);
                }
            }
        }

        const bool isMoving = !isMenu && !uiOpen && (Vector3LengthSqr(Vector3{ player.velocity.x, 0.0f, player.velocity.z }) > 0.5f);
        audio.UpdateAmbient(isMoving, player.grounded, dt);

        if (game.hitSoundPending) {
            audio.PlayHit(game.hitmarkerKill);
            game.hitSoundPending = false;
        }
        shoulderCurrent += (shoulderTarget - shoulderCurrent) * std::min(1.0f, dt * 12.0f);
        Camera3D camera = BuildPlayerCamera(player, activeWorld, viewMode, shoulderCurrent);
        if (!isMenu && game.screenShakeTimer > 0.0f) {
            float amt = game.screenShakeIntensity * (game.screenShakeTimer / 0.22f);
            float sx = ((static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f) * amt;
            float sy = ((static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f) * amt;
            camera.position.x += sx;
            camera.position.y += sy;
            camera.target.x += sx * 0.6f;
            camera.target.y += sy * 0.6f;
        }
        if (isMenu) {
            float t = static_cast<float>(GetTime()) * 0.18f;
            camera.position = Vector3{ std::sin(t) * 16.0f, 8.5f, std::cos(t) * 16.0f };
            camera.target = Vector3{ 0.0f, 1.2f, -2.0f };
            camera.up = Vector3{ 0.0f, 1.0f, 0.0f };
            camera.fovy = 55.0f;
            camera.projection = CAMERA_PERSPECTIVE;
        }

        BeginDrawing();
        Color skyColor = isHub
            ? Color{ 165, 208, 232, 255 }
            : (game.eclipseTimer > 0.0f
                ? Color{ 24, 16, 42, 255 }
                : (game.activeContract == ContractId::SolarTower
                    ? Color{ 232, 178, 128, 255 }
                    : (game.activeContract == ContractId::ArcaneAbyss
                        ? Color{ 38, 30, 62, 255 }
                        : Color{ 148, 194, 236, 255 })));
        ClearBackground(skyColor);

        BeginMode3D(camera);
        renderer.DrawScene(activeWorld, player, magic, isHub ? emptyState : game, camera,
                           !isMenu, &net.GetRemotePlayers(), isHub, viewMode == CameraModeView::FirstPerson);
        if (isHub) {
            DrawCylinderWires(Vector3{ -6.0f, 1.55f, -3.0f }, 1.2f, 1.2f, 0.15f, 20, GOLD);
            DrawCylinderWires(Vector3{  6.0f, 1.95f, -3.0f }, 1.3f, 1.3f, 0.15f, 20, Color{ 185, 115, 255, 255 });
            DrawCylinderWires(Vector3{  0.0f, 0.35f, -8.5f }, 2.3f, 2.3f, 1.2f, 24, Color{ 95, 235, 255, 255 });
        }
        // Feixes 3D de Pings Táticos ([G])
        for (const auto& ping : net.GetActivePings()) {
            if (ping.isHub != isHub) continue;
            float a = std::clamp(ping.lifetime / 6.0f, 0.0f, 1.0f);
            Color pc{ 95, 235, 255, static_cast<unsigned char>(210.0f * a) };
            DrawCylinderWires(ping.position, 0.45f, 0.12f, 5.5f, 12, pc);
            DrawSphere(Vector3Add(ping.position, Vector3{ 0.0f, 0.35f, 0.0f }), 0.24f, pc);
        }
        EndMode3D();

        const int sw = GetScreenWidth();
        const int sh = GetScreenHeight();
        const float s = UIManager::GetUIScale(sh);

        // Nameplates ([TAG] Nome) acima da cabeça dos jogadores remotos
        if (!isMenu) {
            Vector3 camFwd = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
            for (const auto& [id, rp] : net.GetRemotePlayers()) {
                if (rp.isHub != isHub) continue;
                Vector3 headWorld = Vector3Add(rp.position, Vector3{ 0.0f, 2.45f, 0.0f });
                Vector3 toHead = Vector3Subtract(headWorld, camera.position);
                if (Vector3DotProduct(camFwd, toHead) <= 0.1f) continue;

                Vector2 screenPos = GetWorldToScreen(headWorld, camera);
                const char* displayName = (rp.name[0] != '\0') ? rp.name : TextFormat("Player %u", rp.id);
                const char* label = (rp.clanTag[0] != '\0') ? TextFormat("[%s] %s", rp.clanTag, displayName) : displayName;
                bool friendly = net.IsFriendly(rp);
                float fontSize = 13.0f * s;
                float tw = ui.MeasureTextSmooth(label, fontSize);
                Rectangle tagRect{ screenPos.x - tw * 0.5f - 8.0f * s, screenPos.y - 12.0f * s, tw + 16.0f * s, 22.0f * s };
                ui.DrawPanel(tagRect, Color{ 16, 22, 34, 205 }, friendly ? Color{ 85, 185, 255, 230 } : Color{ 235, 105, 110, 220 }, 0.35f);
                ui.DrawTextSmooth(label, tagRect.x + 8.0f * s, tagRect.y + 4.0f * s, fontSize, friendly ? Color{ 140, 215, 255, 255 } : WHITE);
            }
        }

        // Mira limpa no centro
        if (!uiOpen && !isMenu && (isHub || game.phase == RunPhase::Playing)) {
            DrawCircle(sw / 2, sh / 2, 3.0f * s, Color{ 255, 255, 255, 225 });
            DrawCircleLines(sw / 2, sh / 2, 6.5f * s, Color{ 255, 255, 255, 115 });
        }

        // FPS sempre visível (escalado)
        ui.DrawPanel(Rectangle{ 14.0f * s, 14.0f * s, 112.0f * s, 32.0f * s }, Color{ 16, 22, 34, 200 }, Color{ 255, 255, 255, 95 }, 0.35f);
        ui.DrawTextSmooth(TextFormat("FPS: %d", GetFPS()), 26.0f * s, 21.0f * s, 16.0f * s, Color{ 125, 225, 255, 255 });

        // Mini-mapa fixo (canto superior esquerdo)
        if (!isMenu && !mapExpanded && pausePage == PausePage::None && (isHub || game.phase == RunPhase::Playing)) {
            ui.DrawMapWidget(Rectangle{ 14.0f * s, 54.0f * s, 164.0f * s, 164.0f * s }, activeWorld, player, game, &net.GetRemotePlayers(), isHub, false, net.GetPartyId());
        }

        // HUD de debug (DESATIVADA por padrão, alternada com [F3])
        if (showDebugHud) {
            ui.DrawPanel(Rectangle{ 14.0f * s, 228.0f * s, 380.0f * s, 74.0f * s }, Color{ 16, 22, 34, 205 }, Color{ 120, 190, 240, 140 }, 0.14f);
            ui.DrawTextSmooth(
                TextFormat("Local: %s  |  Cam: %s  |  ENet: %s (%d)",
                           isHub ? "ESCONDERIJO" : "ILHAS",
                           viewMode == CameraModeView::FirstPerson ? "1P" : "3P",
                           net.GetStatusText(), net.GetPeerCount()),
                24.0f * s, 238.0f * s, 13.0f * s, Color{ 225, 235, 248, 255 }
            );
            ui.DrawTextSmooth(
                TextFormat("Pos: %.1f, %.1f, %.1f  |  Runa: %s",
                           player.position.x, player.position.y, player.position.z,
                           game.save.equippedRuneId >= 0 ? GetItemDef(game.save.equippedRuneId).name : "nenhuma"),
                24.0f * s, 259.0f * s, 13.0f * s, Color{ 195, 212, 230, 255 }
            );
            ui.DrawTextSmooth("F5: Host  |  F6: Join (IP clip)  |  F7: Sair rede", 24.0f * s, 280.0f * s, 12.0f * s, Color{ 145, 225, 175, 255 });
        }

        // Pílulas de atalhos de gameplay
        if (!uiOpen && (isHub || game.phase == RunPhase::Playing)) {
            float py = static_cast<float>(sh) - 42.0f * s;
            if (isHub) {
                ui.DrawKeyPill(sw * 0.5f - 315.0f * s, py, "V", "Cam");
                ui.DrawKeyPill(sw * 0.5f - 215.0f * s, py, "X", "Ombro");
                ui.DrawKeyPill(sw * 0.5f - 105.0f * s, py, "1-5", "Classe");
                ui.DrawKeyPill(sw * 0.5f + 20.0f * s,  py, "M", "Mapa");
                ui.DrawKeyPill(sw * 0.5f + 120.0f * s, py, "F", "Usar");
                ui.DrawKeyPill(sw * 0.5f + 220.0f * s, py, "ESC", "Menu");
            } else {
                ui.DrawKeyPill(sw * 0.5f - 265.0f * s, py, "V", "Cam");
                ui.DrawKeyPill(sw * 0.5f - 165.0f * s, py, "X", "Ombro");
                ui.DrawKeyPill(sw * 0.5f - 55.0f * s,  py, "M", "Mapa");
                ui.DrawKeyPill(sw * 0.5f + 45.0f * s,  py, "I", "Mochila");
                ui.DrawKeyPill(sw * 0.5f + 165.0f * s, py, "ESC", "Menu");
            }
        }

        // Mensagem de status temporária
        if (game.statusTimer > 0.0f) {
            float msgW = ui.MeasureTextSmooth(game.statusMessage, 17.0f * s);
            Rectangle mr{ sw * 0.5f - msgW * 0.5f - 18.0f * s, 18.0f * s, msgW + 36.0f * s, 36.0f * s };
            ui.DrawPanel(mr, Color{ 18, 24, 36, 220 }, Color{ 255, 215, 110, 180 }, 0.35f);
            ui.DrawTextSmooth(game.statusMessage, mr.x + 18.0f * s, mr.y + 9.0f * s, 17.0f * s, Color{ 255, 238, 175, 255 });
        }

        // Prompt de interação no Hub
        if (isHub && !uiOpen && hubPrompt) {
            float tw = ui.MeasureTextSmooth(hubPrompt, 18.0f * s);
            Rectangle pr{ sw * 0.5f - tw * 0.5f - 18.0f * s, sh - 122.0f * s, tw + 36.0f * s, 38.0f * s };
            ui.DrawPanel(pr, Color{ 18, 24, 36, 222 }, GOLD, 0.3f);
            ui.DrawTextSmooth(hubPrompt, pr.x + 18.0f * s, pr.y + 9.0f * s, 18.0f * s, GOLD);
        }

        // Overlay: Baú Permanente (estilo Rob Run com drag & drop + Equipment/Pouch)
        if (isHub && hubStation == HubStation::Stash && pausePage == PausePage::None) {
            bool closeStash = false;
            DrawHubStashUI(ui, audio, drag, game.save, closeStash, s);
            if (closeStash) {
                hubStation = HubStation::None;
                drag.Clear();
                audio.PlayUIClose();
            }
        }

        // Overlay: Estação de Alquimia (fabricar poções e runas com materiais do Baú)
        if (isHub && hubStation == HubStation::Alchemy && pausePage == PausePage::None) {
            const float pw = 580.0f * s;
            const float ph = 320.0f * s;
            const float px = sw * 0.5f - pw * 0.5f;
            const float py = sh * 0.5f - ph * 0.5f;
            ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 18, 30, 26, 245 }, Color{ 95, 225, 145, 230 }, 0.05f);
            ui.DrawTextSmooth("ESTACAO DE ALQUIMIA", px + 22.0f * s, py + 18.0f * s, 21.0f * s, Color{ 115, 240, 165, 255 });
            if (ui.DrawButton(Rectangle{ px + pw - 96.0f * s, py + 14.0f * s, 78.0f * s, 30.0f * s }, "Fechar", 13.0f * s, Color{ 58, 36, 42, 235 }, Color{ 220, 100, 110, 220 })) {
                hubStation = HubStation::None;
            }
            int runicStone = game.save.CountStashItem(0);
            int etherEss = game.save.CountStashItem(1);
            int solarCrys = game.save.CountStashItem(2);
            ui.DrawTextSmooth(TextFormat("Banco: $%d  |  Pedra Runica: %d  |  Essencia: %d  |  Cristal Solar: %d",
                                         game.save.bankGold, runicStone, etherEss, solarCrys),
                              px + 22.0f * s, py + 52.0f * s, 13.0f * s, LIGHTGRAY);

            if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 92.0f * s, pw - 44.0f * s, 54.0f * s },
                              "Criar Pocao de Vida (+45 HP)  —  1x Pedra Runica + $20", 15.0f * s,
                              Color{ 44, 58, 52, 240 }, Color{ 235, 95, 105, 220 })) {
                if (game.save.bankGold >= 20 && game.save.ConsumeStashItem(0, 1)) {
                    game.save.bankGold -= 20;
                    game.save.AddToStash(8, 1);
                    game.save.Save();
                    audio.PlayUIEquip();
                    game.ShowMessage("Pocao de Vida criada e enviada ao Bau!", 2.2f);
                } else {
                    audio.PlayUIError();
                }
            }
            if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 158.0f * s, pw - 44.0f * s, 54.0f * s },
                              "Criar Elixir de Mana (+50 Mana)  —  1x Essencia Eterea + $30", 15.0f * s,
                              Color{ 40, 52, 68, 240 }, SKYBLUE)) {
                if (game.save.bankGold >= 30 && game.save.ConsumeStashItem(1, 1)) {
                    game.save.bankGold -= 30;
                    game.save.AddToStash(9, 1);
                    game.save.Save();
                    audio.PlayUIEquip();
                    game.ShowMessage("Elixir de Mana criado e enviado ao Bau!", 2.2f);
                } else {
                    audio.PlayUIError();
                }
            }
            if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 224.0f * s, pw - 44.0f * s, 54.0f * s },
                              "Forjar Runa de Fogo (+15%% Dano)  —  2x Cristal Solar + $120", 15.0f * s,
                              Color{ 64, 46, 36, 240 }, GOLD)) {
                if (game.save.bankGold >= 120 && game.save.CountStashItem(2) >= 2) {
                    game.save.ConsumeStashItem(2, 2);
                    game.save.bankGold -= 120;
                    game.save.AddToStash(10, 1);
                    game.save.Save();
                    audio.PlayUIEquip();
                    game.ShowMessage("Runa de Fogo forjada e enviada ao Bau!", 2.5f);
                } else {
                    audio.PlayUIError();
                }
            }
        }

        // Overlay: Forja / Upgrades (tudo clicável + atalhos de teclado)
        if (isHub && hubStation == HubStation::Forge && pausePage == PausePage::None) {
            const float pw = 600.0f * s;
            const float ph = 370.0f * s;
            const float px = sw * 0.5f - pw * 0.5f;
            const float py = sh * 0.5f - ph * 0.5f;
            ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 22, 24, 40, 244 }, Color{ 185, 115, 255, 230 }, 0.05f);
            ui.DrawTextSmooth("FORJA & ALTAR DE UPGRADES", px + 22.0f * s, py + 18.0f * s, 21.0f * s, Color{ 205, 155, 255, 255 });
            ui.DrawTextSmooth(TextFormat("Banco: %d ouro  |  Runs: %d  |  Extracoes: %d  |  Abates: %d",
                                         game.save.bankGold, game.save.totalRuns, game.save.totalExtractions, game.save.totalKills),
                              px + 22.0f * s, py + 48.0f * s, 13.0f * s, Color{ 210, 225, 240, 255 });

            if (ui.DrawButton(Rectangle{ px + pw - 96.0f * s, py + 14.0f * s, 78.0f * s, 30.0f * s }, "Fechar", 13.0f * s, Color{ 58, 36, 42, 235 }, Color{ 220, 100, 110, 220 })) {
                hubStation = HubStation::None;
            }

            // Botões de Classe (5 classes disponíveis somente na base)
            struct ClassBtnDef { ClassType cls; const char* label; Color activeBg; };
            const ClassBtnDef classBtns[5] = {
                { ClassType::FireMage,       "[1] Fogo",      { 165,  68,  38, 240 } },
                { ClassType::GravityWarrior, "[2] Gravidade", { 102,  58, 170, 240 } },
                { ClassType::ShadowWarlock,  "[3] Sombras",   {  68,  48, 118, 240 } },
                { ClassType::WindDruid,      "[4] Vento",     {  46, 132,  88, 240 } },
                { ClassType::SpaceSorcerer,  "[5] Espaco",    {  42, 108, 182, 240 } },
            };
            const float gap = 8.0f * s;
            const float btnW = (pw - 44.0f * s - gap * 4.0f) / 5.0f;
            for (int ci = 0; ci < 5; ++ci) {
                const bool active = (player.activeClass == classBtns[ci].cls);
                const float bx = px + 22.0f * s + ci * (btnW + gap);
                if (ui.DrawButton(Rectangle{ bx, py + 82.0f * s, btnW, 38.0f * s },
                                  classBtns[ci].label, 12.0f * s,
                                  active ? classBtns[ci].activeBg : Color{ 38, 44, 62, 225 },
                                  active ? GOLD : Color{ 120, 140, 170, 180 })) {
                    player.activeClass = classBtns[ci].cls;
                }
            }

            int hpCost = game.save.GetUpgradeCost(game.save.hpLevel);
            int manaCost = game.save.GetUpgradeCost(game.save.manaLevel);
            int dmgCost = game.save.GetUpgradeCost(game.save.damageLevel);
            int bagCost = game.save.GetUpgradeCost(game.save.backpackLevel);

            if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 138.0f * s, pw - 44.0f * s, 42.0f * s },
                              TextFormat("[Z] +20 HP Max (Nv.%d -> %.0f)  —  %d ouro", game.save.hpLevel, game.save.GetMaxHp(), hpCost),
                              15.0f * s, Color{ 42, 52, 74, 235 }, Color{ 215, 85, 85, 210 })) {
                if (game.save.bankGold >= hpCost) {
                    game.save.bankGold -= hpCost;
                    game.save.hpLevel++;
                    game.save.Save();
                    ApplyUpgradesToPlayer(player, game.save);
                    audio.PlayPickup();
                }
            }
            if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 188.0f * s, pw - 44.0f * s, 42.0f * s },
                              TextFormat("[X] +20 Mana Max (Nv.%d -> %.0f)  —  %d ouro", game.save.manaLevel, game.save.GetMaxMana(), manaCost),
                              15.0f * s, Color{ 42, 52, 74, 235 }, Color{ 85, 165, 245, 210 })) {
                if (game.save.bankGold >= manaCost) {
                    game.save.bankGold -= manaCost;
                    game.save.manaLevel++;
                    game.save.Save();
                    ApplyUpgradesToPlayer(player, game.save);
                    audio.PlayPickup();
                }
            }
            if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 238.0f * s, pw - 44.0f * s, 42.0f * s },
                              TextFormat("[C] +20%% Dano (Nv.%d -> %.0f%%)  —  %d ouro", game.save.damageLevel, game.save.GetDamageMultiplier() * 100.0f, dmgCost),
                              15.0f * s, Color{ 42, 52, 74, 235 }, Color{ 255, 185, 70, 210 })) {
                if (game.save.bankGold >= dmgCost) {
                    game.save.bankGold -= dmgCost;
                    game.save.damageLevel++;
                    game.save.Save();
                    audio.PlayPickup();
                }
            }
            if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 288.0f * s, pw - 44.0f * s, 42.0f * s },
                              TextFormat("[B] +4 Slots Mochila (Nv.%d -> %d)  —  %d ouro", game.save.backpackLevel, game.save.GetBackpackMaxSlots(), bagCost),
                              15.0f * s, Color{ 42, 52, 74, 235 }, Color{ 105, 225, 175, 210 })) {
                if (game.save.bankGold >= bagCost && game.save.GetBackpackMaxSlots() < 24) {
                    game.save.bankGold -= bagCost;
                    game.save.backpackLevel++;
                    game.save.Save();
                    audio.PlayPickup();
                }
            }
        }

        // Overlay: Seletor de Contratos (3 mapas acessíveis!)
        if (isHub && hubStation == HubStation::Contracts && pausePage == PausePage::None) {
            const float pw = 620.0f * s;
            const float ph = 330.0f * s;
            const float px = sw * 0.5f - pw * 0.5f;
            const float py = sh * 0.5f - ph * 0.5f;
            ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 18, 26, 40, 245 }, Color{ 85, 215, 245, 235 }, 0.05f);
            ui.DrawTextSmooth("SELECIONE O CONTRATO", px + 22.0f * s, py + 18.0f * s, 22.0f * s, Color{ 95, 225, 250, 255 });
            if (ui.DrawButton(Rectangle{ px + pw - 96.0f * s, py + 14.0f * s, 78.0f * s, 30.0f * s }, "Fechar", 13.0f * s, Color{ 58, 36, 42, 235 }, Color{ 220, 100, 110, 220 })) {
                hubStation = HubStation::None;
            }

            if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 74.0f * s, pw - 44.0f * s, 64.0f * s },
                              "Ruinas do Vento  —  FACIL  |  3 Ilhas  |  02:30", 17.0f * s,
                              Color{ 36, 62, 58, 238 }, Color{ 95, 220, 165, 220 })) {
                hubStation = HubStation::None;
                ResetEntireRun(player, magic, game, true);
                game.ResetRun(true, ContractId::WindRuins);
            }
            if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 150.0f * s, pw - 44.0f * s, 64.0f * s },
                              "Torre Solar  —  MEDIO  |  Vertical  |  02:15", 17.0f * s,
                              Color{ 72, 58, 34, 238 }, GOLD)) {
                hubStation = HubStation::None;
                ResetEntireRun(player, magic, game, true);
                game.ResetRun(true, ContractId::SolarTower);
            }
            if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 226.0f * s, pw - 44.0f * s, 64.0f * s },
                              "Abismo Arcano  —  DIFICIL  |  Vaos + Lendarios  |  01:55", 17.0f * s,
                              Color{ 58, 34, 76, 238 }, Color{ 195, 110, 255, 220 })) {
                hubStation = HubStation::None;
                ResetEntireRun(player, magic, game, true);
                game.ResetRun(true, ContractId::ArcaneAbyss);
            }
        }

        // HUD de extração em partida
        // Números de dano flutuantes em 3D + Hitmarker na mira
        if (!isMenu) {
            for (const auto& dn : game.damageNumbers) {
                Vector3 toNum = Vector3Subtract(dn.position, camera.position);
                Vector3 camFwd = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
                if (Vector3DotProduct(toNum, camFwd) > 0.1f) {
                    Vector2 sp = GetWorldToScreen(dn.position, camera);
                    float alpha = std::clamp(dn.lifetime / dn.maxLifetime, 0.0f, 1.0f);
                    Color dc = dn.color;
                    dc.a = static_cast<unsigned char>(255.0f * alpha);
                    const char* txt = TextFormat("-%.0f", dn.amount);
                    float fs = 18.0f * s;
                    float tw = ui.MeasureTextSmooth(txt, fs);
                    ui.DrawTextSmooth(txt, sp.x - tw * 0.5f + 1.5f, sp.y + 1.5f, fs, Color{ 12, 14, 18, static_cast<unsigned char>(200.0f * alpha) });
                    ui.DrawTextSmooth(txt, sp.x - tw * 0.5f, sp.y, fs, dc);
                }
            }
            if (!uiOpen && player.chargeTime > 0.06f) {
                float cr = std::clamp(player.chargeTime / 0.60f, 0.0f, 1.0f);
                float bw = 64.0f * s;
                float bx = sw * 0.5f - bw * 0.5f;
                float by = sh * 0.5f + 22.0f * s;
                DrawRectangleRounded(Rectangle{ bx, by, bw, 6.0f * s }, 0.5f, 4, Color{ 20, 24, 34, 200 });
                DrawRectangleRounded(Rectangle{ bx, by, bw * cr, 6.0f * s }, 0.5f, 4, cr >= 0.75f ? GOLD : Color{ 110, 225, 255, 240 });
            }
            if (!uiOpen && player.parryTimer > 0.0f) {
                DrawRing(Vector2{ sw * 0.5f, sh * 0.5f }, 22.0f * s, 26.0f * s, 0, 360, 24, Color{ 120, 245, 255, 210 });
            }
            if (!uiOpen && game.damageIndicatorTimer > 0.0f) {
                float deg = game.damageIndicatorAngle * RAD2DEG - 90.0f;
                float a = std::clamp(game.damageIndicatorTimer / 0.65f, 0.0f, 1.0f);
                DrawRing(Vector2{ sw * 0.5f, sh * 0.5f }, 42.0f * s, 50.0f * s, deg - 24.0f, deg + 24.0f, 12,
                         Color{ 255, 65, 65, static_cast<unsigned char>(210.0f * a) });
            }
            if (!uiOpen && game.hitmarkerTimer > 0.0f) {
                float cx = sw * 0.5f;
                float cy = sh * 0.5f;
                float r1 = 5.0f * s;
                float r2 = 12.0f * s;
                Color hc = game.hitmarkerKill ? Color{ 255, 72, 72, 245 } : Color{ 255, 255, 255, 235 };
                float th = (game.hitmarkerKill ? 2.6f : 1.9f) * s;
                DrawLineEx(Vector2{ cx - r2, cy - r2 }, Vector2{ cx - r1, cy - r1 }, th, hc);
                DrawLineEx(Vector2{ cx + r1, cy - r1 }, Vector2{ cx + r2, cy - r2 }, th, hc);
                DrawLineEx(Vector2{ cx - r2, cy + r2 }, Vector2{ cx - r1, cy + r1 }, th, hc);
                DrawLineEx(Vector2{ cx + r1, cy + r1 }, Vector2{ cx + r2, cy + r2 }, th, hc);
            }
        }

        // HUD inferior esquerdo: HP, Mana, Estamina e Consumíveis rápidos
        if (!isMenu && (isHub || game.phase == RunPhase::Playing)) {
            Color stamCol = player.staminaExhausted ? Color{ 195, 110, 55, 255 } : Color{ 235, 192, 68, 255 };
            ui.DrawSmoothBar(16.0f * s, sh - 22.0f * s, 236.0f * s, 14.0f * s, player.stamina, player.maxStamina, stamCol, "ESTAMINA");
            if (game.phase == RunPhase::Playing && !game.backpack.items.empty() && game.backpack.maxSlots > 0) {
                int weightPct = static_cast<int>(std::clamp(static_cast<float>(game.backpack.items.size()) / static_cast<float>(game.backpack.maxSlots), 0.0f, 1.0f) * 18.0f);
                if (weightPct > 0) {
                    ui.DrawTextSmooth(TextFormat("Peso Mochila: -%d%% vel", weightPct), 262.0f * s, sh - 21.0f * s, 11.5f * s, Color{ 235, 185, 110, 255 });
                }
            }
        }

        if (game.phase == RunPhase::Playing) {
            // Barra de Vida do Mini-Boss no topo quando próximo (<= 50m)
            for (const auto& e : game.enemies) {
                if (e.alive && e.kind == EnemyKind::Boss && Vector3Distance(e.position, player.position) <= 50.0f) {
                    float bw = 380.0f * s;
                    float bx = sw * 0.5f - bw * 0.5f;
                    float by = 56.0f * s;
                    ui.DrawSmoothBar(bx, by, bw, 22.0f * s, e.hp, e.maxHp, Color{ 220, 65, 95, 255 }, "GUARDIAO DA RELIQUIA");
                    break;
                }
            }
            const int mins = static_cast<int>(game.collapseTimer) / 60;
            const int secs = static_cast<int>(game.collapseTimer) % 60;
            Color timerColor = (game.collapseTimer < 25.0f) ? Color{ 255, 95, 95, 255 } : Color{ 230, 240, 252, 255 };
            ui.DrawPanel(Rectangle{ static_cast<float>(sw) - 252.0f * s, 14.0f * s, 238.0f * s, 88.0f * s }, Color{ 16, 22, 34, 205 }, Color{ 255, 255, 255, 95 }, 0.16f);
            ui.DrawTextSmooth(TextFormat("Colapso  %02d:%02d", mins, secs), static_cast<float>(sw) - 236.0f * s, 24.0f * s, 18.0f * s, timerColor);
            ui.DrawTextSmooth(TextFormat("Alarme: %d / 3", game.alarmLevel), static_cast<float>(sw) - 236.0f * s, 50.0f * s, 14.0f * s, (game.alarmLevel >= 2) ? Color{ 255, 130, 120, 255 } : LIGHTGRAY);
            ui.DrawTextSmooth(TextFormat("Ouro: %d  |  Mochila: %d/%d", game.bagGold, static_cast<int>(game.backpack.items.size()), game.backpack.maxSlots),
                              static_cast<float>(sw) - 236.0f * s, 72.0f * s, 13.0f * s, GOLD);

            // Indicador de distância até o Portal de Extração
            const float portalDist = Vector3Distance(player.position, game.portalCenter);
            ui.DrawTextSmooth(TextFormat("Portal: %.0fm", portalDist),
                              static_cast<float>(sw) - 236.0f * s, 108.0f * s, 13.0f * s, Color{ 95, 232, 255, 255 });

            // Kill-Feed (eventos recentes com fade-out)
            for (int i = 0; i < static_cast<int>(game.killFeed.size()); ++i) {
                const auto& kf = game.killFeed[i];
                float alpha = std::min(1.0f, kf.lifetime / 1.2f);
                float kw = ui.MeasureTextSmooth(kf.text, 13.0f * s) + 20.0f * s;
                float kx = static_cast<float>(sw) - kw - 14.0f * s;
                float ky = 132.0f * s + i * (26.0f * s);
                DrawRectangleRounded(Rectangle{ kx, ky, kw, 22.0f * s }, 0.35f, 6,
                                     Color{ 14, 18, 28, static_cast<unsigned char>(180.0f * alpha) });
                Color tc = kf.color;
                tc.a = static_cast<unsigned char>(255.0f * alpha);
                ui.DrawTextSmooth(kf.text, kx + 10.0f * s, ky + 4.0f * s, 13.0f * s, tc);
            }

            if (game.openVaultIndex == -1 && !game.inventoryOpen && !mapExpanded && pausePage == PausePage::None) {
                if (game.nearClosedVault) {
                    ui.DrawProgressBar(sw * 0.5f - 135.0f * s, sh - 120.0f * s, 270.0f * s, 16.0f * s, game.activeVaultProgress, GOLD, "Segure [F] para destrancar o cofre");
                } else if (game.nearOpenedVault) {
                    float tw = ui.MeasureTextSmooth("Pressione [F] para abrir o cofre", 17.0f * s);
                    ui.DrawPanel(Rectangle{ sw * 0.5f - tw * 0.5f - 16.0f * s, sh - 128.0f * s, tw + 32.0f * s, 34.0f * s }, Color{ 18, 24, 36, 215 }, GOLD, 0.3f);
                    ui.DrawTextSmooth("Pressione [F] para abrir o cofre", sw * 0.5f - tw * 0.5f, sh - 119.0f * s, 17.0f * s, GOLD);
                } else if (game.playerInPortal || game.extractProgress > 0.0f) {
                    ui.DrawProgressBar(sw * 0.5f - 135.0f * s, sh - 120.0f * s, 270.0f * s, 16.0f * s, game.extractProgress, Color{ 70, 220, 250, 255 }, "Extraindo... permaneca no portal!");
                }
            }

            // UI em Grade Espacial estilo Rob Run: Cofre <-> Mochila + Equipamento/Pouch
            if ((game.openVaultIndex != -1 || game.inventoryOpen) && pausePage == PausePage::None) {
                Inventory* vaultPtr = nullptr;
                const char* vaultTitle = "COFRE";
                if (game.openVaultIndex >= 0 && game.openVaultIndex < static_cast<int>(game.vaults.size())) {
                    vaultPtr = &game.vaults[game.openVaultIndex].grid;
                    vaultTitle = game.vaults[game.openVaultIndex].isMain ? "COFRE PRINCIPAL" : "COFRE";
                }
                bool closeInv = false;
                DrawRunInventoryUI(ui, audio, drag, vaultPtr, vaultTitle, game.backpack, game.save, closeInv, s);
                if (closeInv) {
                    game.openVaultIndex = -1;
                    game.inventoryOpen = false;
                    drag.Clear();
                    audio.PlayUIClose();
                }
            }

            // HUD inferior esquerdo: HP, Mana e Consumíveis rápidos
            ui.DrawSmoothBar(16.0f * s, sh - 80.0f * s, 236.0f * s, 24.0f * s, player.hp, player.maxHp, Color{ 218, 72, 78, 255 }, "HP");
            ui.DrawSmoothBar(16.0f * s, sh - 50.0f * s, 236.0f * s, 24.0f * s, player.mana, player.maxMana, Color{ 62, 148, 238, 255 }, "MANA");

            int hpPotCount = game.backpack.CountItem(8);
            int mpPotCount = game.backpack.CountItem(9);
            ui.DrawKeyPill(262.0f * s, sh - 80.0f * s, "3", TextFormat("Vida x%d", hpPotCount));
            ui.DrawKeyPill(262.0f * s, sh - 50.0f * s, "4", TextFormat("Mana x%d", mpPotCount));

            // HUD inferior direito: Cards de habilidade
            const float cw = 156.0f * s, ch = 54.0f * s;
            const float cx = static_cast<float>(sw) - (cw * 3.0f + 20.0f * s + 16.0f * s);
            const float cy = static_cast<float>(sh) - 78.0f * s;
            ui.DrawAbilityCard(cx, cy, cw, ch, "LMB", MagicSystem::GetPrimaryName(player.activeClass), magic.primaryCooldown, magic.primaryMaxCooldown);
            ui.DrawAbilityCard(cx + cw + 10.0f * s, cy, cw, ch, "Q", MagicSystem::GetUtility1Name(player.activeClass), magic.utility1Cooldown, magic.utility1MaxCooldown);
            ui.DrawAbilityCard(cx + (cw + 10.0f * s) * 2.0f, cy, cw, ch, "E", MagicSystem::GetUtility2Name(player.activeClass), magic.utility2Cooldown, magic.utility2MaxCooldown);
        }

        // Mapa expandido ([M]) — sem travar controles nem mouse!
        if (mapExpanded && pausePage == PausePage::None && (isHub || game.phase == RunPhase::Playing)) {
            const float mw = static_cast<float>(sw) * 0.62f;
            const float mh = static_cast<float>(sh) * 0.62f;
            ui.DrawMapWidget(Rectangle{ (sw - mw) * 0.5f, (sh - mh) * 0.5f, mw, mh },
                             activeWorld, player, game, &net.GetRemotePlayers(), isHub, true, net.GetPartyId());
        }

        // === PAINEL DE GRUPO (PARTY) & CLÃ ([P]) ===
        if (partyMenuOpen && !isMenu && pausePage == PausePage::None) {
            const float pw = 540.0f * s;
            const float ph = 380.0f * s;
            const float px = sw * 0.5f - pw * 0.5f;
            const float py = sh * 0.5f - ph * 0.5f;
            ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 18, 26, 40, 245 }, Color{ 85, 190, 255, 230 }, 0.05f);
            ui.DrawTextSmooth("GRUPO (PARTY) & CLA", px + 22.0f * s, py + 18.0f * s, 21.0f * s, SKYBLUE);
            if (ui.DrawButton(Rectangle{ px + pw - 96.0f * s, py + 14.0f * s, 78.0f * s, 30.0f * s }, "Fechar", 13.0f * s, Color{ 58, 36, 42, 235 }, Color{ 220, 100, 110, 220 })) {
                partyMenuOpen = false;
            }
            ui.DrawTextSmooth(TextFormat("Voce: %s%s  |  Grupo atual: %s  |  Rede: %s",
                                         game.save.clanTag.empty() ? "" : TextFormat("[%s] ", game.save.clanTag.c_str()),
                                         game.save.playerName.c_str(),
                                         net.GetPartyId() == 0 ? "SOLO" : TextFormat("Grupo #%u", net.GetPartyId()),
                                         net.GetStatusText()),
                              px + 22.0f * s, py + 52.0f * s, 13.5f * s, LIGHTGRAY);

            ui.DrawTextSmooth("Escolha um Grupo (fogo amigo desativado entre aliados):", px + 22.0f * s, py + 84.0f * s, 13.5f * s, WHITE);
            for (uint32_t g = 0; g <= 5; ++g) {
                float bx = px + 22.0f * s + g * 84.0f * s;
                bool active = (net.GetPartyId() == g);
                const char* glbl = (g == 0) ? "Solo" : TextFormat("G%u", g);
                if (ui.DrawButton(Rectangle{ bx, py + 108.0f * s, 76.0f * s, 36.0f * s }, glbl, 14.0f * s,
                                  active ? Color{ 38, 86, 128, 242 } : Color{ 32, 40, 56, 230 },
                                  active ? GOLD : SKYBLUE)) {
                    net.SetPartyId(g);
                }
            }

            ui.DrawTextSmooth(TextFormat("Jogadores Online (%d):", net.GetPeerCount()), px + 22.0f * s, py + 164.0f * s, 15.0f * s, GOLD);
            if (net.GetRemotePlayers().empty()) {
                ui.DrawTextSmooth("(nenhum outro jogador conectado — use F5 Host / F6 Join)", px + 22.0f * s, py + 194.0f * s, 13.5f * s, GRAY);
            } else {
                int idx = 0;
                for (const auto& [rid, rp] : net.GetRemotePlayers()) {
                    if (idx >= 5) break;
                    bool ally = net.IsFriendly(rp);
                    const char* rname = (rp.name[0] != '\0') ? rp.name : TextFormat("Player %u", rid);
                    const char* rtag = (rp.clanTag[0] != '\0') ? TextFormat("[%s] ", rp.clanTag) : "";
                    ui.DrawTextSmooth(TextFormat("- %s%s  (%s)  [%s]",
                                                 rtag, rname, rp.isHub ? "Hub" : "Ilhas", ally ? "ALIADO" : "RIVAL"),
                                      px + 24.0f * s, py + 194.0f * s + idx * 28.0f * s, 14.5f * s,
                                      ally ? Color{ 100, 205, 255, 255 } : Color{ 255, 120, 120, 255 });
                    idx++;
                }
            }
        }

        // Tela de fim de run (botões clicáveis!)
        if ((game.phase == RunPhase::Extracted || game.phase == RunPhase::Defeated) && pausePage == PausePage::None) {
            DrawRectangle(0, 0, sw, sh, Color{ 10, 14, 22, 170 });
            const bool won = (game.phase == RunPhase::Extracted);
            const char* title = won ? "EXTRAIDO!" : "DERROTADO";
            Color titleColor = won ? Color{ 90, 235, 195, 255 } : Color{ 255, 90, 95, 255 };
            float tw = ui.MeasureTextSmooth(title, 52.0f * s);
            ui.DrawTextSmooth(title, sw * 0.5f - tw * 0.5f, sh * 0.5f - 96.0f * s, 52.0f * s, titleColor);

            const char* summary = won
                ? TextFormat("Saque salvo: %d ouro  |  %d itens  |  Banco: %d",
                             game.bagGold, static_cast<int>(game.backpack.items.size()), game.save.bankGold)
                : TextFormat("Saque perdido: %d ouro  |  %d itens  |  Banco: %d",
                             game.bagGold, static_cast<int>(game.backpack.items.size()), game.save.bankGold);
            int mins = static_cast<int>(game.runElapsedTime) / 60;
            int secs = static_cast<int>(game.runElapsedTime) % 60;
            const char* statsLine = TextFormat("Tempo: %02d:%02d  |  Abates: %d  |  Dano: %.0f  |  Poder da Run: %.1f (HP x%.2f)",
                                               mins, secs, game.enemiesDefeated, game.totalDamageDealt, game.activeWorldPower, game.enemyHpScale);
            float stw = ui.MeasureTextSmooth(statsLine, 15.0f * s);
            ui.DrawTextSmooth(statsLine, sw * 0.5f - stw * 0.5f, sh * 0.5f - 6.0f * s, 15.0f * s, Color{ 175, 220, 255, 255 });
            float swText = ui.MeasureTextSmooth(summary, 22.0f * s);
            ui.DrawTextSmooth(summary, sw * 0.5f - swText * 0.5f, sh * 0.5f - 28.0f * s, 22.0f * s, WHITE);

            const float bw = 180.0f * s, bh = 44.0f * s, bg = 16.0f * s;
            const float bx = sw * 0.5f - (bw * 3.0f + bg * 2.0f) * 0.5f;
            const float by = sh * 0.5f + 26.0f * s;
            if (ui.DrawButton(Rectangle{ bx, by, bw, bh }, "[R] Nova Run", 16.0f * s, Color{ 38, 78, 66, 235 }, Color{ 90, 235, 195, 220 })) {
                ResetEntireRun(player, magic, game, true);
            }
            if (ui.DrawButton(Rectangle{ bx + bw + bg, by, bw, bh }, "[H] Esconderijo", 16.0f * s, Color{ 38, 52, 82, 235 }, SKYBLUE)) {
                hubStation = HubStation::None;
                ResetEntireRun(player, magic, game, false);
            }
            if (ui.DrawButton(Rectangle{ bx + (bw + bg) * 2.0f, by, bw, bh }, "Sair do Jogo", 16.0f * s, Color{ 78, 36, 44, 235 }, Color{ 235, 95, 105, 220 })) {
                game.save.Save();
                shouldQuit = true;
            }
        }

        // === MENU INICIAL (SAVES ESTILO MINECRAFT + IDENTIDADE) ===
        if (isMenu) {
            DrawRectangle(0, 0, sw, sh, Color{ 10, 14, 24, 155 });
            const float pw = 700.0f * s;
            const float ph = 490.0f * s;
            const float px = sw * 0.5f - pw * 0.5f;
            const float py = sh * 0.5f - ph * 0.5f;
            ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 18, 24, 36, 244 }, GOLD, 0.05f);

            const char* title = "ARCANE HEIST";
            float tw = ui.MeasureTextSmooth(title, 34.0f * s);
            ui.DrawTextSmooth(title, sw * 0.5f - tw * 0.5f, py + 18.0f * s, 34.0f * s, GOLD);
            ui.DrawTextSmooth("SELECIONE OU CRIE UM MUNDO (SAVE ISOLADO)", px + 24.0f * s, py + 62.0f * s, 14.0f * s, SKYBLUE);

            // Lista de saves em saves/*.dat
            for (int i = 0; i < static_cast<int>(saveSlots.size()) && i < 4; ++i) {
                SaveData preview{};
                preview.Load(saveSlots[i].c_str());
                bool selected = (i == selectedSaveIdx);
                float rowY = py + 90.0f * s + i * 54.0f * s;
                Rectangle slotRect{ px + 24.0f * s, rowY, pw - 134.0f * s, 46.0f * s };
                const char* tagPrefix = preview.clanTag.empty() ? "" : TextFormat("[%s] ", preview.clanTag.c_str());
                const char* rowLabel = TextFormat("%s%s  —  $%d  |  Runs: %d  |  Extracoes: %d",
                                                  tagPrefix, preview.playerName.c_str(), preview.bankGold, preview.totalRuns, preview.totalExtractions);
                if (ui.DrawButton(slotRect, rowLabel, 14.5f * s,
                                  selected ? Color{ 44, 68, 92, 242 } : Color{ 28, 34, 48, 232 },
                                  selected ? GOLD : Color{ 85, 102, 128, 190 })) {
                    selectedSaveIdx = i;
                    menuEditField = 0;
                    loadSelectedSave();
                }

                if (saveSlots.size() > 1) {
                    if (ui.DrawButton(Rectangle{ px + pw - 100.0f * s, rowY, 76.0f * s, 46.0f * s },
                                      "Excluir", 13.0f * s, Color{ 76, 34, 42, 235 }, Color{ 225, 95, 105, 220 })) {
                        DeleteSaveSlot(saveSlots[i]);
                        saveSlots = ListSaveSlots();
                        if (selectedSaveIdx >= static_cast<int>(saveSlots.size())) selectedSaveIdx = 0;
                        loadSelectedSave();
                        break;
                    }
                }
            }

            // Campos editáveis de Nome e Tag do Clã
            float idY = py + 316.0f * s;
            ui.DrawTextSmooth("Identidade no Servidor (clique para digitar):", px + 24.0f * s, idY, 13.0f * s, LIGHTGRAY);
            if (ui.DrawButton(Rectangle{ px + 24.0f * s, idY + 22.0f * s, 360.0f * s, 38.0f * s },
                              TextFormat("Nome: %s%s", game.save.playerName.c_str(), menuEditField == 1 ? "_" : ""),
                              15.0f * s, Color{ 28, 36, 52, 240 }, menuEditField == 1 ? GOLD : SKYBLUE)) {
                menuEditField = (menuEditField == 1) ? 0 : 1;
            }
            if (ui.DrawButton(Rectangle{ px + 398.0f * s, idY + 22.0f * s, 278.0f * s, 38.0f * s },
                              TextFormat("Cla [TAG]: %s%s", game.save.clanTag.c_str(), menuEditField == 2 ? "_" : ""),
                              15.0f * s, Color{ 28, 36, 52, 240 }, menuEditField == 2 ? GOLD : SKYBLUE)) {
                menuEditField = (menuEditField == 2) ? 0 : 2;
            }

            // Botões de ação: + Novo Mundo | ENTRAR NO MUNDO | Sair
            float btnY = py + ph - 68.0f * s;
            if (ui.DrawButton(Rectangle{ px + 24.0f * s, btnY, 195.0f * s, 46.0f * s },
                              "+ Novo Mundo", 16.0f * s, Color{ 38, 52, 82, 240 }, SKYBLUE)) {
                if (saveSlots.size() < 4) {
                    CreateNextSaveSlot();
                    saveSlots = ListSaveSlots();
                    selectedSaveIdx = static_cast<int>(saveSlots.size()) - 1;
                    loadSelectedSave();
                } else {
                    audio.PlayUIError();
                }
            }
            if (ui.DrawButton(Rectangle{ px + 232.0f * s, btnY, 276.0f * s, 46.0f * s },
                              "ENTRAR NO MUNDO", 18.0f * s, Color{ 38, 86, 68, 245 }, Color{ 100, 240, 190, 235 })) {
                menuEditField = 0;
                loadSelectedSave();
                ResetEntireRun(player, magic, game, false);
                audio.PlayUIOpen();
            }
            if (ui.DrawButton(Rectangle{ px + 522.0f * s, btnY, 154.0f * s, 46.0f * s },
                              "Sair", 16.0f * s, Color{ 82, 36, 44, 240 }, Color{ 235, 95, 105, 220 })) {
                game.save.Save();
                shouldQuit = true;
            }
        }

        // === MENU ESC ===
        if (pausePage != PausePage::None) {
            DrawRectangle(0, 0, sw, sh, Color{ 8, 12, 20, 175 });
            const float pw = 420.0f * s;
            const float ph = (pausePage == PausePage::Main) ? (350.0f * s) : (360.0f * s);
            const float px = sw * 0.5f - pw * 0.5f;
            const float py = sh * 0.5f - ph * 0.5f;
            ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 20, 26, 40, 246 }, Color{ 110, 195, 250, 220 }, 0.06f);

            if (pausePage == PausePage::Main) {
                float tw = ui.MeasureTextSmooth("MENU", 28.0f * s);
                ui.DrawTextSmooth("MENU", sw * 0.5f - tw * 0.5f, py + 24.0f * s, 28.0f * s, GOLD);

                if (ui.DrawButton(Rectangle{ px + 40.0f * s, py + 82.0f * s, pw - 80.0f * s, 48.0f * s },
                                  "Voltar ao Jogo", 18.0f * s, Color{ 38, 72, 62, 240 }, Color{ 100, 235, 190, 220 })) {
                    pausePage = PausePage::None;
                }
                if (ui.DrawButton(Rectangle{ px + 40.0f * s, py + 144.0f * s, pw - 80.0f * s, 48.0f * s },
                                  "Configuracoes", 18.0f * s, Color{ 38, 52, 78, 240 }, SKYBLUE)) {
                    pausePage = PausePage::Settings;
                }
                if (ui.DrawButton(Rectangle{ px + 40.0f * s, py + 206.0f * s, pw - 80.0f * s, 48.0f * s },
                                  "Trocar Mundo (Menu)", 18.0f * s, Color{ 56, 48, 78, 240 }, GOLD)) {
                    game.save.Save();
                    pausePage = PausePage::None;
                    hubStation = HubStation::None;
                    saveSlots = ListSaveSlots();
                    game.phase = RunPhase::MainMenu;
                }
                if (ui.DrawButton(Rectangle{ px + 40.0f * s, py + 268.0f * s, pw - 80.0f * s, 48.0f * s },
                                  "Sair do Jogo (Salvar)", 18.0f * s, Color{ 82, 36, 44, 240 }, Color{ 235, 95, 105, 220 })) {
                    game.save.Save();
                    shouldQuit = true;
                }
            } else {
                float tw = ui.MeasureTextSmooth("CONFIGURACOES", 24.0f * s);
                ui.DrawTextSmooth("CONFIGURACOES", sw * 0.5f - tw * 0.5f, py + 20.0f * s, 24.0f * s, SKYBLUE);

                // Gráficos: Tela Cheia
                if (ui.DrawButton(Rectangle{ px + 32.0f * s, py + 72.0f * s, pw - 64.0f * s, 42.0f * s },
                                  TextFormat("Tela Cheia: %s", IsWindowFullscreen() ? "LIGADA" : "DESLIGADA"),
                                  16.0f * s, Color{ 38, 50, 72, 240 }, Color{ 140, 195, 240, 200 })) {
                    ToggleFullscreen();
                }

                // Gráficos: FPS Alvo
                if (ui.DrawButton(Rectangle{ px + 32.0f * s, py + 126.0f * s, pw - 64.0f * s, 42.0f * s },
                                  TextFormat("FPS Alvo: %s", fpsLabels[fpsPresetIndex]),
                                  16.0f * s, Color{ 38, 50, 72, 240 }, Color{ 140, 195, 240, 200 })) {
                    fpsPresetIndex = (fpsPresetIndex + 1) % 4;
                    SetTargetFPS(fpsPresets[fpsPresetIndex]);
                }

                // Gráficos: HUD Debug
                if (ui.DrawButton(Rectangle{ px + 32.0f * s, py + 180.0f * s, pw - 64.0f * s, 42.0f * s },
                                  TextFormat("HUD Debug [F3]: %s", showDebugHud ? "LIGADO" : "DESLIGADO"),
                                  16.0f * s, Color{ 38, 50, 72, 240 }, Color{ 140, 195, 240, 200 })) {
                    showDebugHud = !showDebugHud;
                }

                // Sons: Volume
                ui.DrawTextSmooth(TextFormat("Volume Geral: %d%%", static_cast<int>(masterVolume * 100.0f + 0.5f)),
                                  px + 34.0f * s, py + 236.0f * s, 15.0f * s, WHITE);
                if (ui.DrawButton(Rectangle{ px + 32.0f * s, py + 260.0f * s, 50.0f * s, 32.0f * s }, "-", 18.0f * s, Color{ 44, 54, 74, 240 }, SKYBLUE)) {
                    masterVolume = std::max(0.0f, masterVolume - 0.1f);
                    SetMasterVolume(masterVolume);
                }
                ui.DrawSmoothBar(px + 92.0f * s, py + 264.0f * s, pw - 184.0f * s, 24.0f * s, masterVolume * 100.0f, 100.0f, Color{ 85, 210, 165, 255 }, "VOL");
                if (ui.DrawButton(Rectangle{ px + pw - 82.0f * s, py + 260.0f * s, 50.0f * s, 32.0f * s }, "+", 18.0f * s, Color{ 44, 54, 74, 240 }, SKYBLUE)) {
                    masterVolume = std::min(1.0f, masterVolume + 0.1f);
                    SetMasterVolume(masterVolume);
                }

                if (ui.DrawButton(Rectangle{ px + 40.0f * s, py + 306.0f * s, pw - 80.0f * s, 40.0f * s },
                                  "Voltar", 16.0f * s, Color{ 44, 54, 74, 240 }, GOLD)) {
                    pausePage = PausePage::Main;
                }
            }
        }

        EndDrawing();
    }

    ui.Shutdown();
    audio.Shutdown();
    renderer.Shutdown();
    CloseWindow();
    CrashLog::Shutdown();
    return 0;
}
