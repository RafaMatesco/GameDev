#include "raylib.h"
#include "raymath.h"
#include "audio.h"
#include "camera.h"
#include "game.h"
#include "inventory.h"
#include "magic.h"
#include "net.h"
#include "player.h"
#include "renderer.h"
#include "ui.h"
#include "world.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>

enum class HubStation {
    None,
    Stash,
    Forge,
    Alchemy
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

static bool DrawGridItemSlot(const UIManager& ui, Rectangle rect, const ItemInstance& item, const char* hint) {
    const ItemDef& def = GetItemDef(item.id);
    Color rColor = GetRarityColor(def.rarity);
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, rect);

    Color bg = hovered ? Color{ 44, 56, 76, 240 } : Color{ 24, 32, 46, 225 };
    ui.DrawPanel(rect, bg, rColor, 0.16f);

    ui.DrawTextSmooth(def.name, rect.x + 8.0f, rect.y + 8.0f, 13.0f, rColor);
    ui.DrawTextSmooth(TextFormat("%s  x%d", GetRarityName(def.rarity), item.quantity),
                      rect.x + 8.0f, rect.y + 28.0f, 11.0f, Color{ 205, 214, 228, 255 });
    ui.DrawTextSmooth(TextFormat("%dg", def.valueGold),
                      rect.x + 8.0f, rect.y + 44.0f, 11.0f, GOLD);

    if (hovered && hint) {
        float hw = ui.MeasureTextSmooth(hint, 11.0f);
        ui.DrawTextSmooth(hint, rect.x + rect.width - hw - 8.0f, rect.y + 44.0f, 11.0f, Color{ 120, 225, 255, 255 });
    }

    return hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

int main() {
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_MAXIMIZED);
    InitWindow(1280, 720, "Arcane Heist - Phase 7");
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

    World arenaWorld = World::CreateTestArena();
    World hubWorld = World::CreateHubIsland();
    Player player{};
    MagicSystem magic{};
    ExtractionState game{};
    ExtractionState emptyState{};
    game.save.Load();
    ResetEntireRun(player, magic, game, false);

    Renderer renderer;
    renderer.Init();

    const Vector3 kStashPos{ -6.0f, 0.0f, -3.0f };
    const Vector3 kForgePos{  6.0f, 0.0f, -3.0f };
    const Vector3 kPortalPos{ 0.0f, 0.0f, -8.5f };

    HubStation hubStation = HubStation::None;
    CameraModeView viewMode = CameraModeView::ThirdPerson;
    bool showDebugHud = false; // desativado por padrão conforme solicitado
    bool mapExpanded = false;  // [M] expande mapa sem travar controles/mouse
    bool cursorEnabled = false;
    bool shouldQuit = false;
    float netSendTimer = 0.0f;

    while (!WindowShouldClose() && !shouldQuit) {
        const float dt = GetFrameTime();

        const bool altHeld = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
        if (altHeld && IsKeyPressed(KEY_Q)) {
            shouldQuit = true;
        }
        if (IsKeyPressed(KEY_F11) || (altHeld && IsKeyPressed(KEY_ENTER))) {
            ToggleFullscreen();
        }
        if (IsKeyPressed(KEY_F3)) {
            showDebugHud = !showDebugHud;
        }
        if (IsKeyPressed(KEY_M)) {
            mapExpanded = !mapExpanded;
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

        if (IsKeyPressed(KEY_ONE)) {
            player.activeClass = ClassType::FireMage;
        } else if (IsKeyPressed(KEY_TWO)) {
            player.activeClass = ClassType::GravityWarrior;
        }

        const bool isHub = (game.phase == RunPhase::Hub);
        const World& activeWorld = isHub ? hubWorld : arenaWorld;

        bool uiOpen = false;
        const char* hubPrompt = nullptr;

        if (isHub) {
            if (hubStation != HubStation::None && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_F))) {
                hubStation = HubStation::None;
            } else if (hubStation == HubStation::None) {
                const float dStash = Vector3Distance(player.position, kStashPos);
                const float dForge = Vector3Distance(player.position, kForgePos);
                const float dPortal = Vector3Distance(player.position, kPortalPos);

                if (dStash <= 3.6f) {
                    hubPrompt = "[F] Abrir Bau Permanente";
                    if (IsKeyPressed(KEY_F)) hubStation = HubStation::Stash;
                } else if (dForge <= 3.6f) {
                    hubPrompt = "[F] Abrir Forja / Upgrades";
                    if (IsKeyPressed(KEY_F)) hubStation = HubStation::Forge;
                } else if (dPortal <= 3.6f) {
                    hubPrompt = "[F] Iniciar Run (Ilhas Flutuantes)";
                    if (IsKeyPressed(KEY_F)) {
                        ResetEntireRun(player, magic, game, true);
                    }
                }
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

            uiOpen = (hubStation != HubStation::None);
            if (!uiOpen) {
                if (IsKeyPressed(KEY_V)) {
                    viewMode = (viewMode == CameraModeView::FirstPerson)
                        ? CameraModeView::ThirdPerson
                        : CameraModeView::FirstPerson;
                }
                player.Update(activeWorld, magic.tempPlatforms, dt);
                magic.Update(activeWorld, dt);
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
            if ((game.openVaultIndex != -1 || game.inventoryOpen) && IsKeyPressed(KEY_ESCAPE)) {
                game.openVaultIndex = -1;
                game.inventoryOpen = false;
            }

            // Consumíveis rápidos [3] Poção de Vida / [4] Elixir de Mana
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

            uiOpen = (game.openVaultIndex != -1 || game.inventoryOpen);
            if (!uiOpen) {
                if (IsKeyPressed(KEY_V)) {
                    viewMode = (viewMode == CameraModeView::FirstPerson)
                        ? CameraModeView::ThirdPerson
                        : CameraModeView::FirstPerson;
                }
                player.Update(activeWorld, magic.tempPlatforms, dt);
                Vector3 aimDir = player.GetAimDirection();

                if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                    float prevCd = magic.primaryCooldown;
                    magic.TryCastPrimary(player, aimDir);
                    if (prevCd <= 0.0f && magic.primaryCooldown > 0.0f) {
                        audio.PlayCast(player.activeClass);
                        Vector3 spawnPos = Vector3Add(player.position, Vector3{ 0.0f, Player::kEyeHeight - 0.12f, 0.0f });
                        net.SendSpellCast(0, spawnPos, aimDir, player.activeClass, isHub);
                    }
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

        // Mapa expandido ([M]) NÃO trava controles nem o mouse!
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
            net.SendLocalState(player.position, player.yaw, player.pitch, player.activeClass, isHub);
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

        Camera3D camera = BuildPlayerCamera(player, activeWorld, viewMode);

        BeginDrawing();
        ClearBackground(isHub ? Color{ 165, 208, 232, 255 } : Color{ 148, 194, 236, 255 });

        BeginMode3D(camera);
        renderer.DrawScene(activeWorld, player, magic, isHub ? emptyState : game, camera,
                           viewMode == CameraModeView::ThirdPerson, &net.GetRemotePlayers(), isHub);
        if (isHub) {
            DrawCylinderWires(Vector3{ -6.0f, 1.55f, -3.0f }, 1.2f, 1.2f, 0.15f, 20, GOLD);
            DrawCylinderWires(Vector3{  6.0f, 1.95f, -3.0f }, 1.3f, 1.3f, 0.15f, 20, Color{ 185, 115, 255, 255 });
            DrawCylinderWires(Vector3{  0.0f, 0.35f, -8.5f }, 2.3f, 2.3f, 1.2f, 24, Color{ 95, 235, 255, 255 });
        }
        EndMode3D();

        const int sw = GetScreenWidth();
        const int sh = GetScreenHeight();

        // Mira limpa no centro
        if (!uiOpen && (isHub || game.phase == RunPhase::Playing)) {
            DrawCircle(sw / 2, sh / 2, 3.0f, Color{ 255, 255, 255, 225 });
            DrawCircleLines(sw / 2, sh / 2, 6.0f, Color{ 255, 255, 255, 110 });
        }

        // FPS sempre visível (pílula moderna no topo esquerdo)
        ui.DrawPanel(Rectangle{ 14.0f, 14.0f, 108.0f, 30.0f }, Color{ 16, 22, 34, 195 }, Color{ 255, 255, 255, 90 }, 0.35f);
        ui.DrawTextSmooth(TextFormat("FPS: %d", GetFPS()), 26.0f, 21.0f, 15.0f, Color{ 125, 225, 255, 255 });

        // Mini-mapa fixo (canto superior esquerdo abaixo do FPS)
        if (!mapExpanded && (isHub || game.phase == RunPhase::Playing)) {
            ui.DrawMapWidget(Rectangle{ 14.0f, 52.0f, 168.0f, 168.0f }, activeWorld, player, game, &net.GetRemotePlayers(), isHub, false);
        }

        // HUD de debug (DESATIVADA por padrão, alternada com [F3])
        if (showDebugHud) {
            ui.DrawPanel(Rectangle{ 14.0f, 228.0f, 390.0f, 76.0f }, Color{ 16, 22, 34, 200 }, Color{ 120, 190, 240, 140 }, 0.14f);
            ui.DrawTextSmooth(
                TextFormat("Local: %s  |  Cam: %s  |  ENet: %s (%d)",
                           isHub ? "ESCONDERIJO" : "ILHAS",
                           viewMode == CameraModeView::FirstPerson ? "1P" : "3P",
                           net.GetStatusText(), net.GetPeerCount()),
                26.0f, 238.0f, 13.0f, Color{ 225, 235, 248, 255 }
            );
            ui.DrawTextSmooth(
                TextFormat("Pos: %.1f, %.1f, %.1f  |  Runa: %s",
                           player.position.x, player.position.y, player.position.z,
                           game.save.equippedRuneId >= 0 ? GetItemDef(game.save.equippedRuneId).name : "nenhuma"),
                26.0f, 260.0f, 13.0f, Color{ 195, 212, 230, 255 }
            );
            ui.DrawTextSmooth("F5: Host  |  F6: Join (IP clip)  |  F7: Sair rede", 26.0f, 281.0f, 12.0f, Color{ 145, 225, 175, 255 });
        }

        // Pílulas de atalhos de gameplay no topo central-inferior
        if (!uiOpen && (isHub || game.phase == RunPhase::Playing)) {
            float py = static_cast<float>(sh - 28);
            ui.DrawKeyPill(static_cast<float>(sw / 2 - 250), py - 8.0f, "V", "Cam");
            ui.DrawKeyPill(static_cast<float>(sw / 2 - 175), py - 8.0f, "M", "Mapa");
            ui.DrawKeyPill(static_cast<float>(sw / 2 - 90),  py - 8.0f, "1/2", "Classe");
            if (!isHub) {
                ui.DrawKeyPill(static_cast<float>(sw / 2 + 12),  py - 8.0f, "I", "Mochila");
                ui.DrawKeyPill(static_cast<float>(sw / 2 + 108), py - 8.0f, "F3", "Debug");
            } else {
                ui.DrawKeyPill(static_cast<float>(sw / 2 + 12),  py - 8.0f, "F", "Usar");
                ui.DrawKeyPill(static_cast<float>(sw / 2 + 92),  py - 8.0f, "F3", "Debug");
            }
        }

        // Mensagem de status temporária
        if (game.statusTimer > 0.0f) {
            float msgW = ui.MeasureTextSmooth(game.statusMessage, 17.0f);
            Rectangle mr{ sw * 0.5f - msgW * 0.5f - 18.0f, 18.0f, msgW + 36.0f, 36.0f };
            ui.DrawPanel(mr, Color{ 18, 24, 36, 215 }, Color{ 255, 215, 110, 180 }, 0.35f);
            ui.DrawTextSmooth(game.statusMessage, mr.x + 18.0f, mr.y + 9.0f, 17.0f, Color{ 255, 238, 175, 255 });
        }

        // Prompt de interação no Hub
        if (isHub && !uiOpen && hubPrompt) {
            float tw = ui.MeasureTextSmooth(hubPrompt, 18.0f);
            Rectangle pr{ sw * 0.5f - tw * 0.5f - 18.0f, sh - 120.0f, tw + 36.0f, 38.0f };
            ui.DrawPanel(pr, Color{ 18, 24, 36, 220 }, GOLD, 0.3f);
            ui.DrawTextSmooth(hubPrompt, pr.x + 18.0f, pr.y + 9.0f, 18.0f, GOLD);
        }

        // Overlay da Estação: Baú Permanente (Grade Visual 4 colunas)
        if (isHub && hubStation == HubStation::Stash) {
            const float pw = 640.0f;
            const float ph = 440.0f;
            const float px = sw * 0.5f - pw * 0.5f;
            const float py = sh * 0.5f - ph * 0.5f;
            ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 18, 24, 36, 242 }, GOLD, 0.06f);
            ui.DrawTextSmooth(TextFormat("BAU PERMANENTE  —  Banco: %d ouro", game.save.bankGold), px + 20.0f, py + 16.0f, 20.0f, GOLD);
            ui.DrawTextSmooth("Clique em Runa para EQUIPAR, ou em outros itens para VENDER (1 un.)  |  [F]/[ESC] fechar",
                              px + 20.0f, py + 44.0f, 13.0f, LIGHTGRAY);

            if (game.save.stashItems.empty()) {
                ui.DrawTextSmooth("(nenhum item extraido ainda)", px + 20.0f, py + 92.0f, 16.0f, GRAY);
            } else {
                const float slotW = 142.0f;
                const float slotH = 66.0f;
                const float gap = 10.0f;
                for (int i = 0; i < static_cast<int>(game.save.stashItems.size()); ++i) {
                    int col = i % 4;
                    int row = i / 4;
                    if (row >= 4) break;
                    Rectangle slot{ px + 20.0f + col * (slotW + gap), py + 76.0f + row * (slotH + gap), slotW, slotH };
                    const ItemDef& def = GetItemDef(game.save.stashItems[i].id);
                    const char* hint = (def.category == ItemCategory::Rune)
                        ? ((game.save.equippedRuneId == def.id) ? "EQUIPADA" : "EQUIPAR")
                        : "VENDER";
                    if (DrawGridItemSlot(ui, slot, game.save.stashItems[i], hint)) {
                        if (def.category == ItemCategory::Rune) {
                            game.save.equippedRuneId = (game.save.equippedRuneId == def.id) ? -1 : def.id;
                            game.save.Save();
                        } else if (game.save.SellFromStash(i)) {
                            audio.PlayPickup();
                            game.save.Save();
                        }
                        break;
                    }
                }
            }

            ui.DrawTextSmooth(
                TextFormat("Runa equipada: %s",
                           game.save.equippedRuneId >= 0 ? GetItemDef(game.save.equippedRuneId).name : "nenhuma"),
                px + 20.0f, py + ph - 32.0f, 14.0f, SKYBLUE
            );
        }

        // Overlay da Estação: Forja / Upgrades
        if (isHub && hubStation == HubStation::Forge) {
            const float pw = 560.0f;
            const float ph = 310.0f;
            const float px = sw * 0.5f - pw * 0.5f;
            const float py = sh * 0.5f - ph * 0.5f;
            ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 22, 24, 40, 242 }, Color{ 185, 115, 255, 230 }, 0.06f);
            ui.DrawTextSmooth("FORJA & ALTAR DE UPGRADES", px + 24.0f, py + 20.0f, 22.0f, Color{ 205, 155, 255, 255 });
            ui.DrawTextSmooth(TextFormat("Banco: %d ouro  |  Runs: %d  |  Extracoes: %d  |  Abates: %d",
                                         game.save.bankGold, game.save.totalRuns, game.save.totalExtractions, game.save.totalKills),
                              px + 24.0f, py + 54.0f, 14.0f, Color{ 210, 225, 240, 255 });
            ui.DrawTextSmooth(TextFormat("Classe: [1] Mago de Fogo%s   |   [2] Guerreiro de Gravidade%s",
                                         player.activeClass == ClassType::FireMage ? " (ATIVO)" : "",
                                         player.activeClass == ClassType::GravityWarrior ? " (ATIVO)" : ""),
                              px + 24.0f, py + 92.0f, 15.0f, SKYBLUE);
            ui.DrawTextSmooth(TextFormat("[Z] +20 HP Max (Nv.%d -> %.0f)  —  %d ouro",
                                         game.save.hpLevel, game.save.GetMaxHp(), game.save.GetUpgradeCost(game.save.hpLevel)),
                              px + 24.0f, py + 136.0f, 16.0f, WHITE);
            ui.DrawTextSmooth(TextFormat("[X] +20 Mana Max (Nv.%d -> %.0f)  —  %d ouro",
                                         game.save.manaLevel, game.save.GetMaxMana(), game.save.GetUpgradeCost(game.save.manaLevel)),
                              px + 24.0f, py + 168.0f, 16.0f, WHITE);
            ui.DrawTextSmooth(TextFormat("[C] +20%% Dano (Nv.%d -> %.0f%%)  —  %d ouro",
                                         game.save.damageLevel, game.save.GetDamageMultiplier() * 100.0f, game.save.GetUpgradeCost(game.save.damageLevel)),
                              px + 24.0f, py + 200.0f, 16.0f, WHITE);
            ui.DrawTextSmooth("[F] ou [ESC] para fechar", px + 24.0f, py + 260.0f, 14.0f, LIGHTGRAY);
        }

        // HUD de extração em partida
        if (game.phase == RunPhase::Playing) {
            const int mins = static_cast<int>(game.collapseTimer) / 60;
            const int secs = static_cast<int>(game.collapseTimer) % 60;
            Color timerColor = (game.collapseTimer < 25.0f) ? Color{ 255, 95, 95, 255 } : Color{ 230, 240, 252, 255 };
            ui.DrawPanel(Rectangle{ static_cast<float>(sw - 252), 14.0f, 238.0f, 88.0f }, Color{ 16, 22, 34, 200 }, Color{ 255, 255, 255, 95 }, 0.16f);
            ui.DrawTextSmooth(TextFormat("Colapso  %02d:%02d", mins, secs), static_cast<float>(sw - 236), 24.0f, 18.0f, timerColor);
            ui.DrawTextSmooth(TextFormat("Alarme: %d / 3", game.alarmLevel), static_cast<float>(sw - 236), 50.0f, 14.0f, (game.alarmLevel >= 2) ? Color{ 255, 130, 120, 255 } : LIGHTGRAY);
            ui.DrawTextSmooth(TextFormat("Ouro: %d  |  Mochila: %d/%d", game.bagGold, static_cast<int>(game.backpack.items.size()), game.backpack.maxSlots),
                              static_cast<float>(sw - 236), 72.0f, 13.0f, GOLD);

            if (game.openVaultIndex == -1 && !game.inventoryOpen && !mapExpanded) {
                if (game.nearClosedVault) {
                    ui.DrawProgressBar(sw * 0.5f - 135.0f, sh - 120.0f, 270.0f, 16.0f, game.activeVaultProgress, GOLD, "Segure [F] para destrancar o cofre");
                } else if (game.nearOpenedVault) {
                    float tw = ui.MeasureTextSmooth("Pressione [F] para abrir o cofre", 17.0f);
                    ui.DrawPanel(Rectangle{ sw * 0.5f - tw * 0.5f - 16.0f, sh - 128.0f, tw + 32.0f, 34.0f }, Color{ 18, 24, 36, 215 }, GOLD, 0.3f);
                    ui.DrawTextSmooth("Pressione [F] para abrir o cofre", sw * 0.5f - tw * 0.5f, sh - 119.0f, 17.0f, GOLD);
                } else if (game.playerInPortal || game.extractProgress > 0.0f) {
                    ui.DrawProgressBar(sw * 0.5f - 135.0f, sh - 120.0f, 270.0f, 16.0f, game.extractProgress, Color{ 70, 220, 250, 255 }, "Extraindo... permaneca no portal!");
                }
            }

            // UI em Grade: Cofre + Mochila
            if (game.openVaultIndex != -1 || game.inventoryOpen) {
                const bool hasVault = (game.openVaultIndex >= 0 && game.openVaultIndex < static_cast<int>(game.vaults.size()));
                const float panelW = 340.0f;
                const float panelH = 380.0f;
                const float gap = 20.0f;
                const float totalW = hasVault ? (panelW * 2.0f + gap) : panelW;
                const float startX = sw * 0.5f - totalW * 0.5f;
                const float startY = sh * 0.5f - panelH * 0.5f;

                if (hasVault) {
                    Vault& v = game.vaults[game.openVaultIndex];
                    ui.DrawPanel(Rectangle{ startX, startY, panelW, panelH }, Color{ 18, 24, 36, 238 }, GOLD, 0.06f);
                    ui.DrawTextSmooth(v.isMain ? "COFRE PRINCIPAL" : "COFRE", startX + 16.0f, startY + 14.0f, 18.0f, GOLD);
                    ui.DrawTextSmooth("Clique no item para pegar", startX + 16.0f, startY + 38.0f, 12.0f, LIGHTGRAY);

                    if (v.loot.empty()) {
                        ui.DrawTextSmooth("(vazio)", startX + 16.0f, startY + 76.0f, 16.0f, GRAY);
                    } else {
                        const float slotW = 148.0f, slotH = 64.0f, sg = 10.0f;
                        for (int i = 0; i < static_cast<int>(v.loot.size()); ++i) {
                            int col = i % 2, row = i / 2;
                            Rectangle slot{ startX + 16.0f + col * (slotW + sg), startY + 64.0f + row * (slotH + sg), slotW, slotH };
                            if (DrawGridItemSlot(ui, slot, v.loot[i], "PEGAR")) {
                                if (game.backpack.AddItem(v.loot[i].id, v.loot[i].quantity)) {
                                    audio.PlayPickup();
                                    v.loot.erase(v.loot.begin() + i);
                                    break;
                                } else {
                                    game.ShowMessage("Mochila cheia!", 1.8f);
                                }
                            }
                        }
                    }
                }

                const float bx = hasVault ? (startX + panelW + gap) : startX;
                ui.DrawPanel(Rectangle{ bx, startY, panelW, panelH }, Color{ 18, 24, 36, 238 }, SKYBLUE, 0.06f);
                ui.DrawTextSmooth(TextFormat("MOCHILA (%d/%d)", static_cast<int>(game.backpack.items.size()), game.backpack.maxSlots),
                                  bx + 16.0f, startY + 14.0f, 18.0f, SKYBLUE);
                ui.DrawTextSmooth("Clique para largar | [I]/[ESC] fechar", bx + 16.0f, startY + 38.0f, 12.0f, LIGHTGRAY);

                if (game.backpack.items.empty()) {
                    ui.DrawTextSmooth("(mochila vazia)", bx + 16.0f, startY + 76.0f, 16.0f, GRAY);
                } else {
                    const float slotW = 148.0f, slotH = 64.0f, sg = 10.0f;
                    for (int i = 0; i < static_cast<int>(game.backpack.items.size()); ++i) {
                        int col = i % 2, row = i / 2;
                        if (row >= 4) break;
                        Rectangle slot{ bx + 16.0f + col * (slotW + sg), startY + 64.0f + row * (slotH + sg), slotW, slotH };
                        if (DrawGridItemSlot(ui, slot, game.backpack.items[i], "LARGAR")) {
                            game.backpack.RemoveAt(i);
                            break;
                        }
                    }
                }
            }

            // HUD inferior esquerdo: HP, Mana e Consumíveis rápidos
            ui.DrawSmoothBar(16.0f, static_cast<float>(sh - 78), 232.0f, 22.0f, player.hp, player.maxHp, Color{ 218, 72, 78, 255 }, "HP");
            ui.DrawSmoothBar(16.0f, static_cast<float>(sh - 50), 232.0f, 22.0f, player.mana, player.maxMana, Color{ 62, 148, 238, 255 }, "MANA");

            int hpPotCount = game.backpack.CountItem(8);
            int mpPotCount = game.backpack.CountItem(9);
            ui.DrawKeyPill(258.0f, static_cast<float>(sh - 78), "3", TextFormat("Vida x%d", hpPotCount));
            ui.DrawKeyPill(258.0f, static_cast<float>(sh - 50), "4", TextFormat("Mana x%d", mpPotCount));

            // HUD inferior direito: Cards de habilidade
            const float cw = 152.0f, ch = 50.0f;
            const float cx = static_cast<float>(sw) - (cw * 3.0f + 20.0f + 16.0f);
            const float cy = static_cast<float>(sh - 74);
            ui.DrawAbilityCard(cx, cy, cw, ch, "LMB", MagicSystem::GetPrimaryName(player.activeClass), magic.primaryCooldown, magic.primaryMaxCooldown);
            ui.DrawAbilityCard(cx + cw + 10.0f, cy, cw, ch, "Q", MagicSystem::GetUtility1Name(player.activeClass), magic.utility1Cooldown, magic.utility1MaxCooldown);
            ui.DrawAbilityCard(cx + (cw + 10.0f) * 2.0f, cy, cw, ch, "E", MagicSystem::GetUtility2Name(player.activeClass), magic.utility2Cooldown, magic.utility2MaxCooldown);
        }

        // Mapa expandido ([M]) — sem travar controles nem mouse!
        if (mapExpanded && (isHub || game.phase == RunPhase::Playing)) {
            const float mw = static_cast<float>(sw) * 0.62f;
            const float mh = static_cast<float>(sh) * 0.62f;
            ui.DrawMapWidget(Rectangle{ (sw - mw) * 0.5f, (sh - mh) * 0.5f, mw, mh },
                             activeWorld, player, game, &net.GetRemotePlayers(), isHub, true);
        }

        // Tela de fim de run
        if (game.phase == RunPhase::Extracted || game.phase == RunPhase::Defeated) {
            DrawRectangle(0, 0, sw, sh, Color{ 10, 14, 22, 165 });
            const bool won = (game.phase == RunPhase::Extracted);
            const char* title = won ? "EXTRAIDO!" : "DERROTADO";
            Color titleColor = won ? Color{ 90, 235, 195, 255 } : Color{ 255, 90, 95, 255 };
            float tw = ui.MeasureTextSmooth(title, 52.0f);
            ui.DrawTextSmooth(title, sw * 0.5f - tw * 0.5f, sh * 0.5f - 78.0f, 52.0f, titleColor);

            const char* summary = won
                ? TextFormat("Saque salvo: %d ouro  |  %d itens  |  Banco: %d",
                             game.bagGold, static_cast<int>(game.backpack.items.size()), game.save.bankGold)
                : TextFormat("Saque perdido: %d ouro  |  %d itens  |  Banco: %d",
                             game.bagGold, static_cast<int>(game.backpack.items.size()), game.save.bankGold);
            float swText = ui.MeasureTextSmooth(summary, 22.0f);
            ui.DrawTextSmooth(summary, sw * 0.5f - swText * 0.5f, sh * 0.5f - 10.0f, 22.0f, WHITE);

            const char* retry = "[R] Nova Run   |   [H] Ir para o Esconderijo   |   Alt+Q Sair";
            float rw = ui.MeasureTextSmooth(retry, 20.0f);
            ui.DrawTextSmooth(retry, sw * 0.5f - rw * 0.5f, sh * 0.5f + 36.0f, 20.0f, GOLD);
        }

        EndDrawing();
    }

    ui.Shutdown();
    audio.Shutdown();
    renderer.Shutdown();
    CloseWindow();
    return 0;
}
