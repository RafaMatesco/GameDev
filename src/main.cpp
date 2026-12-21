#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#endif
#include <enet/enet.h>

#include "raylib.h"
#include "camera.h"
#include "game.h"
#include "inventory.h"
#include "magic.h"
#include "player.h"
#include "renderer.h"
#include "world.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>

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
    player.position = Vector3{ 0.0f, 0.0f, 6.0f };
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

// Desenha um slot clicável de item; retorna true se clicado com botão esquerdo.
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
        DrawText(hint, static_cast<int>(rect.x + rect.width) - 56, static_cast<int>(rect.y) + 6, 11, GOLD);
    }

    return hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

int main() {
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    const bool enetOk = (enet_initialize() == 0);
    if (!enetOk) {
        std::fprintf(stderr, "Aviso: falha ao inicializar ENet.\n");
    }

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_MAXIMIZED);
    InitWindow(1280, 720, "Arcane Heist - Phase 4.5");
    {
        const int monitor = GetCurrentMonitor();
        const int monW = GetMonitorWidth(monitor);
        const int monH = GetMonitorHeight(monitor);
        if (monW > 0 && monH > 0) {
            SetWindowSize(monW, monH);
        }
        MaximizeWindow();
    }
    SetExitKey(KEY_NULL); // evita fechar ao apertar ESC sem querer
    SetTargetFPS(0);      // destravado para testar 144+ FPS
    DisableCursor();

    World world = World::CreateTestArena();
    Player player{};
    MagicSystem magic{};
    ExtractionState game{};
    game.save.Load();
    ResetEntireRun(player, magic, game, false); // começa no Hub

    Renderer renderer;
    renderer.Init();

    CameraModeView viewMode = CameraModeView::ThirdPerson;
    bool showDebugHud = true;
    bool cursorEnabled = false;
    bool shouldQuit = false;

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

        // Troca de classe funciona no Hub e em partida
        if (IsKeyPressed(KEY_ONE)) {
            player.activeClass = ClassType::FireMage;
        } else if (IsKeyPressed(KEY_TWO)) {
            player.activeClass = ClassType::GravityWarrior;
        }

        if (game.phase == RunPhase::Hub) {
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

            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
                ResetEntireRun(player, magic, game, true);
            }
        } else if (game.phase == RunPhase::Playing) {
            // Abrir/fechar mochila (I ou Tab)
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

            const bool uiOpen = (game.openVaultIndex != -1 || game.inventoryOpen);

            // Gerencia cursor conforme UI aberta/fechada
            if (uiOpen && !cursorEnabled) {
                EnableCursor();
                cursorEnabled = true;
            } else if (!uiOpen && cursorEnabled) {
                DisableCursor();
                cursorEnabled = false;
            }

            if (!uiOpen) {
                if (IsKeyPressed(KEY_V)) {
                    viewMode = (viewMode == CameraModeView::FirstPerson)
                        ? CameraModeView::ThirdPerson
                        : CameraModeView::FirstPerson;
                }
                player.Update(world, magic.tempPlatforms, dt);
                Vector3 aimDir = player.GetAimDirection();

                if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                    magic.TryCastPrimary(player, aimDir);
                }
                if (!altHeld && IsKeyPressed(KEY_Q)) {
                    magic.TryCastUtility1(player, aimDir);
                }
                if (IsKeyPressed(KEY_E)) {
                    magic.TryCastUtility2(player, aimDir);
                }
            }

            // O mundo continua rodando mesmo com cofre/mochila abertos!
            magic.Update(world, dt);
            game.Update(player, world, magic, dt);
        } else {
            if (cursorEnabled) {
                DisableCursor();
                cursorEnabled = false;
            }
            if (IsKeyPressed(KEY_R)) {
                ResetEntireRun(player, magic, game, true);
            } else if (IsKeyPressed(KEY_H)) {
                ResetEntireRun(player, magic, game, false);
            }
        }

        Camera3D camera = BuildPlayerCamera(player, world, viewMode);

        BeginDrawing();
        ClearBackground(Color{ 148, 194, 236, 255 });

        BeginMode3D(camera);
        renderer.DrawScene(world, player, magic, game, camera, viewMode == CameraModeView::ThirdPerson);
        EndMode3D();

        const int sw = GetScreenWidth();
        const int sh = GetScreenHeight();

        // Mira simples no centro
        if (game.phase == RunPhase::Playing && game.openVaultIndex == -1 && !game.inventoryOpen) {
            DrawCircle(sw / 2, sh / 2, 3.0f, Color{ 255, 255, 255, 220 });
        }

        // FPS sempre visível
        DrawText(TextFormat("FPS: %d", GetFPS()), 16, 16, 20, DARKBLUE);

        // HUD de debug (alternada com F3)
        if (showDebugHud) {
            DrawText(
                TextFormat("Camera: %s [V] | Classe: %s [1/2]",
                           viewMode == CameraModeView::FirstPerson ? "1P" : "3P",
                           MagicSystem::GetClassName(player.activeClass)),
                16, 42, 18, BLACK
            );
            DrawText("LMB: atacar | Q/E: skills | F: cofre | I/Tab: mochila | F3: debug | F11: tela cheia | Alt+Q: sair", 16, 68, 15, DARKGRAY);
            DrawText(
                TextFormat("ENet: %s | Save: save.dat", enetOk ? "OK" : "ERRO"),
                16, 92, 16, enetOk ? DARKGREEN : RED
            );
        }

        // HUD de extração em partida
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

            // Interface de Cofre + Mochila (jogo continua rodando!)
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

                // Painel da Mochila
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

            // HUD inferior (vida, mana e cooldowns)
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

        // Overlay do Hub (Esconderijo + Baú Permanente)
        if (game.phase == RunPhase::Hub) {
            DrawRectangle(0, 0, sw, sh, Color{ 12, 18, 28, 165 });
            const int pw = 660;
            const int ph = 420;
            const int px = sw / 2 - pw / 2;
            const int py = sh / 2 - ph / 2;
            DrawRectangle(px, py, pw, ph, Color{ 24, 32, 46, 235 });
            DrawRectangleLines(px, py, pw, ph, Color{ 110, 190, 240, 220 });

            DrawText("ARCANE HEIST — ESCONDERIJO", px + 28, py + 24, 24, GOLD);
            DrawText(
                TextFormat("Banco: %d ouro  |  Runs: %d  |  Extracoes: %d  |  Abates: %d",
                           game.save.bankGold, game.save.totalRuns, game.save.totalExtractions, game.save.totalKills),
                px + 28, py + 62, 15, Color{ 210, 225, 240, 255 }
            );

            DrawText("Classe:", px + 28, py + 98, 18, SKYBLUE);
            DrawText(
                TextFormat("[1] Mago de Fogo%s    [2] Guerreiro de Gravidade%s",
                           player.activeClass == ClassType::FireMage ? " (ATIVO)" : "",
                           player.activeClass == ClassType::GravityWarrior ? " (ATIVO)" : ""),
                px + 28, py + 124, 16, WHITE
            );

            DrawText("Upgrades Permanentes (salvos em save.dat):", px + 28, py + 166, 18, SKYBLUE);
            DrawText(
                TextFormat("[Z] +20 HP Max (Nv.%d -> %.0f) — %d ouro",
                           game.save.hpLevel, game.save.GetMaxHp(), game.save.GetUpgradeCost(game.save.hpLevel)),
                px + 28, py + 196, 15, WHITE
            );
            DrawText(
                TextFormat("[X] +20 Mana Max (Nv.%d -> %.0f) — %d ouro",
                           game.save.manaLevel, game.save.GetMaxMana(), game.save.GetUpgradeCost(game.save.manaLevel)),
                px + 28, py + 222, 15, WHITE
            );
            DrawText(
                TextFormat("[C] +20%% Dano (Nv.%d -> %.0f%%) — %d ouro",
                           game.save.damageLevel, game.save.GetDamageMultiplier() * 100.0f, game.save.GetUpgradeCost(game.save.damageLevel)),
                px + 28, py + 248, 15, WHITE
            );

            // Lista resumida do Baú Permanente
            DrawText(TextFormat("Bau Permanente (%d tipos):", static_cast<int>(game.save.stashItems.size())), px + 28, py + 286, 16, GOLD);
            if (game.save.stashItems.empty()) {
                DrawText("(nenhum item extraido ainda)", px + 28, py + 312, 14, GRAY);
            } else {
                int col = 0;
                int row = 0;
                for (const auto& item : game.save.stashItems) {
                    const ItemDef& def = GetItemDef(item.id);
                    DrawText(TextFormat("%s x%d", def.name, item.quantity),
                             px + 28 + col * 205, py + 312 + row * 20, 14, GetRarityColor(def.rarity));
                    col++;
                    if (col >= 3) { col = 0; row++; }
                    if (row >= 3) break;
                }
            }

            const char* startTxt = "Pressione [ENTER] ou [ESPACO] para iniciar a run!";
            int stw = MeasureText(startTxt, 20);
            DrawText(startTxt, sw / 2 - stw / 2, py + ph - 40, 20, Color{ 100, 240, 195, 255 });
        }

        // Tela de fim de run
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

            const char* retry = "[R] Nova Run   |   [H] Hub / Bau   |   Alt+Q Sair";
            int rw = MeasureText(retry, 20);
            DrawText(retry, sw / 2 - rw / 2, sh / 2 + 34, 20, GOLD);
        }

        EndDrawing();
    }

    renderer.Shutdown();
    CloseWindow();
    if (enetOk) {
        enet_deinitialize();
    }
    return 0;
}
