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
#include "world.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>

enum class HubStation {
    None,
    Stash,
    Forge
};

static void DrawBar(int x, int y, int width, int height, float value, float maxValue, Color fillColor, const char* label) {
    float ratio = (maxValue > 0.0f) ? (value / maxValue) : 0.0f;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    DrawRectangle(x, y, width, height, Color{ 25, 30, 38, 190 });
    DrawRectangle(x + 2, y + 2, static_cast<int>((width - 4) * ratio), height - 4, fillColor);
    DrawRectangleLines(x, y, width, height, Color{ 255, 255, 255, 160 });
    DrawText(TextFormat("%s %.0f/%.0f", label, value, maxValue), x + 8, y + 3, 14, WHITE);
}

static void DrawProgressBar(int x, int y, int width, int height, float ratio, Color fillColor, const char* label) {
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    DrawRectangle(x, y, width, height, Color{ 20, 24, 32, 210 });
    DrawRectangle(x + 2, y + 2, static_cast<int>((width - 4) * ratio), height - 4, fillColor);
    DrawRectangleLines(x, y, width, height, Color{ 255, 255, 255, 190 });
    DrawText(label, x + 8, y - 20, 16, WHITE);
}

static void DrawCooldownSlot(int x, int y, int width, int height, const char* key, const char* name, float cd) {
    const bool ready = (cd <= 0.0f);
    Color bg = ready ? Color{ 32, 42, 58, 210 } : Color{ 45, 35, 35, 200 };
    Color border = ready ? Color{ 120, 215, 255, 230 } : Color{ 180, 120, 120, 180 };

    DrawRectangle(x, y, width, height, bg);
    DrawRectangleLines(x, y, width, height, border);
    DrawText(key, x + 8, y + 6, 16, ready ? GOLD : LIGHTGRAY);
    DrawText(name, x + 8, y + 26, 12, WHITE);
    if (!ready) {
        DrawText(TextFormat("%.1fs", cd), x + width - 40, y + 6, 14, Color{ 255, 180, 140, 255 });
    }
}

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

static bool DrawItemSlot(Rectangle rect, const ItemInstance& item, const char* hint) {
    const ItemDef& def = GetItemDef(item.id);
    Color rColor = GetRarityColor(def.rarity);
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, rect);

    Color bg = hovered ? Color{ 44, 54, 72, 240 } : Color{ 26, 32, 44, 225 };
    DrawRectangleRec(rect, bg);
    DrawRectangleLinesEx(rect, hovered ? 2.0f : 1.0f, rColor);

    DrawText(def.name, static_cast<int>(rect.x) + 8, static_cast<int>(rect.y) + 6, 14, rColor);
    DrawText(TextFormat("%s | x%d | %dg", GetRarityName(def.rarity), item.quantity, def.valueGold),
             static_cast<int>(rect.x) + 8, static_cast<int>(rect.y) + 25, 11, Color{ 210, 218, 228, 255 });
    if (hovered && hint) {
        DrawText(hint, static_cast<int>(rect.x + rect.width) - 62, static_cast<int>(rect.y) + 6, 11, GOLD);
    }

    return hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

int main() {
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_MAXIMIZED);
    InitWindow(1280, 720, "Arcane Heist - Phase 6");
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
    bool showDebugHud = true;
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

        // Atualiza rede ENet (20 Hz)
        net.Update(dt);
        netSendTimer += dt;
        if (net.IsConnected() && netSendTimer >= 0.05f) {
            netSendTimer = 0.0f;
            net.SendLocalState(player.position, player.yaw, player.pitch, player.activeClass, isHub);
        }
        // Replica feitiços apenas de jogadores no mesmo mapa (Hub vs Ilhas)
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
                p.damage = 0.0f; // visual/relay
                p.color = isFire ? Color{ 255, 128, 40, 255 } : Color{ 165, 92, 255, 255 };
                p.ownerClass = ev.activeClass;
                magic.projectiles.push_back(p);
            }
        }

        if (uiOpen && !cursorEnabled) {
            EnableCursor();
            cursorEnabled = true;
        } else if (!uiOpen && cursorEnabled) {
            DisableCursor();
            cursorEnabled = false;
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

        if (!uiOpen && (isHub || game.phase == RunPhase::Playing)) {
            DrawCircle(sw / 2, sh / 2, 3.0f, Color{ 255, 255, 255, 220 });
        }

        // FPS sempre visível
        DrawText(TextFormat("FPS: %d", GetFPS()), 16, 16, 20, DARKBLUE);

        if (showDebugHud) {
            DrawText(
                TextFormat("Local: %s | Camera: %s [V] | Classe: %s [1/2]",
                           isHub ? "ESCONDERIJO" : "ILHAS",
                           viewMode == CameraModeView::FirstPerson ? "1P" : "3P",
                           MagicSystem::GetClassName(player.activeClass)),
                16, 42, 18, BLACK
            );
            DrawText(isHub
                         ? "WASD: mover | F: usar estacao | F5: Host | F6: Join | F7: Sair da rede | Alt+Q: sair"
                         : "LMB: atacar | Q/E: skills | F: cofre | I/Tab: mochila | F5: Host | F6: Join | Alt+Q: sair",
                     16, 68, 15, DARKGRAY);
            DrawText(
                TextFormat("ENet: %s (%d peers) | Save: save.dat | Banco: %d ouro",
                           net.GetStatusText(), net.GetPeerCount(), game.save.bankGold),
                16, 92, 16, net.IsConnected() ? DARKGREEN : DARKGRAY
            );
        }

        if (isHub && !uiOpen && hubPrompt) {
            int tw = MeasureText(hubPrompt, 20);
            DrawRectangle(sw / 2 - tw / 2 - 14, sh - 140, tw + 28, 36, Color{ 20, 26, 36, 205 });
            DrawRectangleLines(sw / 2 - tw / 2 - 14, sh - 140, tw + 28, 36, GOLD);
            DrawText(hubPrompt, sw / 2 - tw / 2, sh - 131, 20, GOLD);
        }

        if (isHub && hubStation == HubStation::Stash) {
            const int pw = 420;
            const int ph = 420;
            const int px = sw / 2 - pw / 2;
            const int py = sh / 2 - ph / 2;
            DrawRectangle(px, py, pw, ph, Color{ 20, 26, 36, 238 });
            DrawRectangleLines(px, py, pw, ph, GOLD);
            DrawText(TextFormat("BAU PERMANENTE — Banco: %d ouro", game.save.bankGold), px + 18, py + 16, 18, GOLD);
            DrawText("Clique no item para vender (1 un.) | [F]/[ESC] fechar", px + 18, py + 40, 12, LIGHTGRAY);

            if (game.save.stashItems.empty()) {
                DrawText("(nenhum item extraido ainda)", px + 18, py + 84, 16, GRAY);
            } else {
                for (int i = 0; i < static_cast<int>(game.save.stashItems.size()); ++i) {
                    Rectangle slot{ static_cast<float>(px + 14), static_cast<float>(py + 66 + i * 48), static_cast<float>(pw - 28), 42.0f };
                    if (slot.y + slot.height > py + ph - 12) break;
                    if (DrawItemSlot(slot, game.save.stashItems[i], "VENDER")) {
                        if (game.save.SellFromStash(i)) {
                            game.save.Save();
                            break;
                        }
                    }
                }
            }
        }

        if (isHub && hubStation == HubStation::Forge) {
            const int pw = 540;
            const int ph = 300;
            const int px = sw / 2 - pw / 2;
            const int py = sh / 2 - ph / 2;
            DrawRectangle(px, py, pw, ph, Color{ 24, 24, 42, 238 });
            DrawRectangleLines(px, py, pw, ph, Color{ 185, 115, 255, 230 });
            DrawText("FORJA & ALTAR DE UPGRADES", px + 24, py + 20, 22, Color{ 205, 155, 255, 255 });
            DrawText(TextFormat("Banco: %d ouro | Runs: %d | Extracoes: %d | Abates: %d",
                                game.save.bankGold, game.save.totalRuns, game.save.totalExtractions, game.save.totalKills),
                     px + 24, py + 54, 14, Color{ 210, 225, 240, 255 });
            DrawText(TextFormat("Classe: [1] Mago de Fogo%s  |  [2] Guerreiro de Gravidade%s",
                                player.activeClass == ClassType::FireMage ? "*" : "",
                                player.activeClass == ClassType::GravityWarrior ? "*" : ""),
                     px + 24, py + 88, 15, SKYBLUE);
            DrawText(TextFormat("[Z] +20 HP Max (Nv.%d -> %.0f) — %d ouro",
                                game.save.hpLevel, game.save.GetMaxHp(), game.save.GetUpgradeCost(game.save.hpLevel)),
                     px + 24, py + 132, 16, WHITE);
            DrawText(TextFormat("[X] +20 Mana Max (Nv.%d -> %.0f) — %d ouro",
                                game.save.manaLevel, game.save.GetMaxMana(), game.save.GetUpgradeCost(game.save.manaLevel)),
                     px + 24, py + 162, 16, WHITE);
            DrawText(TextFormat("[C] +20%% Dano (Nv.%d -> %.0f%%) — %d ouro",
                                game.save.damageLevel, game.save.GetDamageMultiplier() * 100.0f, game.save.GetUpgradeCost(game.save.damageLevel)),
                     px + 24, py + 192, 16, WHITE);
            DrawText("[F] ou [ESC] para fechar", px + 24, py + 252, 15, LIGHTGRAY);
        }

        if (game.phase == RunPhase::Playing) {
            const int mins = static_cast<int>(game.collapseTimer) / 60;
            const int secs = static_cast<int>(game.collapseTimer) % 60;
            Color timerColor = (game.collapseTimer < 25.0f) ? Color{ 220, 45, 45, 255 } : Color{ 25, 35, 50, 255 };
            DrawRectangle(sw - 266, 14, 250, 86, Color{ 255, 255, 255, 190 });
            DrawRectangleLines(sw - 266, 14, 250, 86, Color{ 40, 55, 80, 200 });
            DrawText(TextFormat("Colapso: %02d:%02d", mins, secs), sw - 254, 22, 18, timerColor);
            DrawText(TextFormat("Alarme: %d / 3", game.alarmLevel), sw - 254, 46, 16, (game.alarmLevel >= 2) ? MAROON : DARKGRAY);
            DrawText(TextFormat("Ouro: %d | Itens: %d/%d", game.bagGold, static_cast<int>(game.backpack.items.size()), game.backpack.maxSlots),
                     sw - 254, 70, 14, Color{ 140, 95, 15, 255 });

            if (game.statusTimer > 0.0f) {
                int msgW = MeasureText(game.statusMessage, 20);
                DrawRectangle(sw / 2 - msgW / 2 - 14, 22, msgW + 28, 34, Color{ 20, 26, 36, 185 });
                DrawText(game.statusMessage, sw / 2 - msgW / 2, 29, 20, Color{ 255, 238, 170, 255 });
            }

            if (game.openVaultIndex == -1 && !game.inventoryOpen) {
                if (game.nearClosedVault) {
                    DrawProgressBar(sw / 2 - 130, sh - 130, 260, 18, game.activeVaultProgress, GOLD, "Segure [F] para destrancar o cofre");
                } else if (game.nearOpenedVault) {
                    int tw = MeasureText("Pressione [F] para abrir o cofre", 18);
                    DrawRectangle(sw / 2 - tw / 2 - 10, sh - 142, tw + 20, 30, Color{ 20, 26, 36, 195 });
                    DrawText("Pressione [F] para abrir o cofre", sw / 2 - tw / 2, sh - 135, 18, GOLD);
                } else if (game.playerInPortal || game.extractProgress > 0.0f) {
                    DrawProgressBar(sw / 2 - 130, sh - 130, 260, 18, game.extractProgress, Color{ 70, 220, 250, 255 }, "Extraindo... permaneca no portal!");
                }
            }

            if (game.openVaultIndex != -1 || game.inventoryOpen) {
                const int panelW = 300;
                const int panelH = 380;
                const int gap = 24;
                const bool hasVault = (game.openVaultIndex >= 0 && game.openVaultIndex < static_cast<int>(game.vaults.size()));
                const int totalW = hasVault ? (panelW * 2 + gap) : panelW;
                const int startX = sw / 2 - totalW / 2;
                const int startY = sh / 2 - panelH / 2;

                if (hasVault) {
                    Vault& v = game.vaults[game.openVaultIndex];
                    DrawRectangle(startX, startY, panelW, panelH, Color{ 18, 24, 34, 232 });
                    DrawRectangleLines(startX, startY, panelW, panelH, GOLD);
                    DrawText(v.isMain ? "COFRE PRINCIPAL" : "COFRE", startX + 14, startY + 12, 18, GOLD);
                    DrawText("Clique para pegar", startX + 14, startY + 34, 12, LIGHTGRAY);

                    if (v.loot.empty()) {
                        DrawText("(vazio)", startX + 14, startY + 70, 16, GRAY);
                    } else {
                        for (int i = 0; i < static_cast<int>(v.loot.size()); ++i) {
                            Rectangle slot{ static_cast<float>(startX + 12), static_cast<float>(startY + 58 + i * 48), static_cast<float>(panelW - 24), 42.0f };
                            if (DrawItemSlot(slot, v.loot[i], "PEGAR")) {
                                if (game.backpack.AddItem(v.loot[i].id, v.loot[i].quantity)) {
                                    v.loot.erase(v.loot.begin() + i);
                                    break;
                                } else {
                                    game.ShowMessage("Mochila cheia!", 1.8f);
                                }
                            }
                        }
                    }
                }

                const int bx = hasVault ? (startX + panelW + gap) : startX;
                DrawRectangle(bx, startY, panelW, panelH, Color{ 18, 24, 34, 232 });
                DrawRectangleLines(bx, startY, panelW, panelH, SKYBLUE);
                DrawText(TextFormat("MOCHILA (%d/%d)", static_cast<int>(game.backpack.items.size()), game.backpack.maxSlots),
                         bx + 14, startY + 12, 18, SKYBLUE);
                DrawText("Clique para descartar | [I]/[ESC] fechar", bx + 14, startY + 34, 12, LIGHTGRAY);

                if (game.backpack.items.empty()) {
                    DrawText("(mochila vazia)", bx + 14, startY + 70, 16, GRAY);
                } else {
                    for (int i = 0; i < static_cast<int>(game.backpack.items.size()); ++i) {
                        Rectangle slot{ static_cast<float>(bx + 12), static_cast<float>(startY + 58 + i * 48), static_cast<float>(panelW - 24), 42.0f };
                        if (slot.y + slot.height > startY + panelH - 8) break;
                        if (DrawItemSlot(slot, game.backpack.items[i], "LARGAR")) {
                            game.backpack.RemoveAt(i);
                            break;
                        }
                    }
                }
            }

            const int barX = 16;
            const int barY = sh - 68;
            DrawBar(barX, barY, 220, 20, player.hp, player.maxHp, Color{ 214, 72, 72, 255 }, "HP");
            DrawBar(barX, barY + 26, 220, 20, player.mana, player.maxMana, Color{ 68, 148, 238, 255 }, "MANA");

            const int slotW = 148;
            const int slotH = 48;
            const int slotStartX = sw - (slotW * 3 + 20 + 16);
            const int slotY = sh - 68;
            DrawCooldownSlot(slotStartX, slotY, slotW, slotH, "LMB", MagicSystem::GetPrimaryName(player.activeClass), magic.primaryCooldown);
            DrawCooldownSlot(slotStartX + slotW + 10, slotY, slotW, slotH, "Q", MagicSystem::GetUtility1Name(player.activeClass), magic.utility1Cooldown);
            DrawCooldownSlot(slotStartX + (slotW + 10) * 2, slotY, slotW, slotH, "E", MagicSystem::GetUtility2Name(player.activeClass), magic.utility2Cooldown);
        }

        if (game.phase == RunPhase::Extracted || game.phase == RunPhase::Defeated) {
            DrawRectangle(0, 0, sw, sh, Color{ 10, 14, 22, 165 });
            const bool won = (game.phase == RunPhase::Extracted);
            const char* title = won ? "EXTRAIDO!" : "DERROTADO";
            Color titleColor = won ? Color{ 90, 235, 195, 255 } : Color{ 255, 90, 95, 255 };
            int tw = MeasureText(title, 48);
            DrawText(title, sw / 2 - tw / 2, sh / 2 - 70, 48, titleColor);

            const char* summary = won
                ? TextFormat("Saque salvo: %d ouro | %d itens | Banco: %d",
                             game.bagGold, static_cast<int>(game.backpack.items.size()), game.save.bankGold)
                : TextFormat("Saque perdido: %d ouro | %d itens | Banco: %d",
                             game.bagGold, static_cast<int>(game.backpack.items.size()), game.save.bankGold);
            int swText = MeasureText(summary, 22);
            DrawText(summary, sw / 2 - swText / 2, sh / 2 - 10, 22, WHITE);

            const char* retry = "[R] Nova Run   |   [H] Ir para o Esconderijo   |   Alt+Q Sair";
            int rw = MeasureText(retry, 20);
            DrawText(retry, sw / 2 - rw / 2, sh / 2 + 34, 20, GOLD);
        }

        EndDrawing();
    }

    audio.Shutdown();
    renderer.Shutdown();
    CloseWindow();
    return 0;
}
