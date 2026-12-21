#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#endif
#include <enet/enet.h>

#include "raylib.h"
#include "camera.h"
#include "player.h"
#include "renderer.h"
#include "world.h"

#include <cstdio>

int main() {
    const bool enetOk = (enet_initialize() == 0);
    if (!enetOk) {
        std::fprintf(stderr, "Aviso: falha ao inicializar ENet.\n");
    }

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "Arcane Heist - Phase 1");
    SetExitKey(KEY_NULL); // evita fechar ao apertar ESC sem querer
    SetTargetFPS(0);      // destravado para testar 144+ FPS
    DisableCursor();

    World world = World::CreateTestArena();
    Player player{};
    Renderer renderer;
    renderer.Init();

    CameraModeView viewMode = CameraModeView::ThirdPerson;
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
        if (IsKeyPressed(KEY_V)) {
            viewMode = (viewMode == CameraModeView::FirstPerson)
                ? CameraModeView::ThirdPerson
                : CameraModeView::FirstPerson;
        }

        player.Update(world, dt);
        Camera3D camera = BuildPlayerCamera(player, world, viewMode);

        BeginDrawing();
        ClearBackground(Color{ 148, 194, 236, 255 });

        BeginMode3D(camera);
        renderer.DrawScene(world, player, camera, viewMode == CameraModeView::ThirdPerson);
        EndMode3D();

        // Mira simples no centro
        DrawCircle(GetScreenWidth() / 2, GetScreenHeight() / 2, 3.0f, Color{ 255, 255, 255, 220 });

        // HUD mínima
        DrawText(TextFormat("FPS: %d", GetFPS()), 16, 16, 20, DARKBLUE);
        DrawText(
            TextFormat("Camera: %s [V] | Grounded: %s",
                       viewMode == CameraModeView::FirstPerson ? "1P" : "3P",
                       player.grounded ? "sim" : "nao"),
            16, 42, 18, BLACK
        );
        DrawText("WASD: mover | Shift: correr | Espaco: pular | F11: tela cheia | Alt+Q: sair", 16, 68, 16, DARKGRAY);
        DrawText(
            TextFormat("ENet: %s", enetOk ? "OK" : "ERRO"),
            16, 92, 16, enetOk ? DARKGREEN : RED
        );

        EndDrawing();
    }

    renderer.Shutdown();
    CloseWindow();
    if (enetOk) {
        enet_deinitialize();
    }
    return 0;
}
