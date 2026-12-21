#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#endif
#include <enet/enet.h>

#include "raylib.h"
#include "camera.h"
#include "magic.h"
#include "player.h"
#include "renderer.h"
#include "world.h"

#include <cstdio>

static void DrawBar(int x, int y, int width, int height, float value, float maxValue, Color fillColor, const char* label) {
    float ratio = (maxValue > 0.0f) ? (value / maxValue) : 0.0f;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    DrawRectangle(x, y, width, height, Color{ 25, 30, 38, 190 });
    DrawRectangle(x + 2, y + 2, static_cast<int>((width - 4) * ratio), height - 4, fillColor);
    DrawRectangleLines(x, y, width, height, Color{ 255, 255, 255, 160 });
    DrawText(TextFormat("%s %.0f/%.0f", label, value, maxValue), x + 8, y + 3, 14, WHITE);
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

int main() {
    const bool enetOk = (enet_initialize() == 0);
    if (!enetOk) {
        std::fprintf(stderr, "Aviso: falha ao inicializar ENet.\n");
    }

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_MAXIMIZED);
    InitWindow(1280, 720, "Arcane Heist - Phase 2");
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
    Renderer renderer;
    renderer.Init();

    CameraModeView viewMode = CameraModeView::ThirdPerson;
    bool showDebugHud = true;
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
        if (IsKeyPressed(KEY_V)) {
            viewMode = (viewMode == CameraModeView::FirstPerson)
                ? CameraModeView::ThirdPerson
                : CameraModeView::FirstPerson;
        }

        // Troca rápida de classe para teste
        if (IsKeyPressed(KEY_ONE)) {
            player.activeClass = ClassType::FireMage;
        } else if (IsKeyPressed(KEY_TWO)) {
            player.activeClass = ClassType::GravityWarrior;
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

        magic.Update(world, dt);
        Camera3D camera = BuildPlayerCamera(player, world, viewMode);

        BeginDrawing();
        ClearBackground(Color{ 148, 194, 236, 255 });

        BeginMode3D(camera);
        renderer.DrawScene(world, player, magic, camera, viewMode == CameraModeView::ThirdPerson);
        EndMode3D();

        const int sw = GetScreenWidth();
        const int sh = GetScreenHeight();

        // Mira simples no centro
        DrawCircle(sw / 2, sh / 2, 3.0f, Color{ 255, 255, 255, 220 });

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
            DrawText("LMB: atacar | Q/E: habilidades | F3: debug HUD | F11: tela cheia | Alt+Q: sair", 16, 68, 16, DARKGRAY);
            DrawText(
                TextFormat("ENet: %s", enetOk ? "OK" : "ERRO"),
                16, 92, 16, enetOk ? DARKGREEN : RED
            );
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

        EndDrawing();
    }

    renderer.Shutdown();
    CloseWindow();
    if (enetOk) {
        enet_deinitialize();
    }
    return 0;
}
