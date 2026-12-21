#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#endif
#include <enet/enet.h>

#include "raylib.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

enum class CameraModeView {
    FirstPerson,
    ThirdPerson
};

struct Player {
    Vector3 position{ 0.0f, 0.0f, 6.0f };
    Vector3 velocity{ 0.0f, 0.0f, 0.0f };
    float yaw = 0.0f;   // radianos (rotação horizontal)
    float pitch = -0.15f; // radianos (rotação vertical)
    bool grounded = true;

    static constexpr float kHeight = 1.8f;
    static constexpr float kEyeHeight = 1.55f;
    static constexpr float kRadius = 0.45f;
    static constexpr float kWalkSpeed = 6.5f;
    static constexpr float kSprintSpeed = 10.5f;
    static constexpr float kJumpSpeed = 7.8f;
    static constexpr float kGravity = 20.0f;
};

static Vector3 GetForwardXZ(float yaw) {
    return Vector3{ std::sin(yaw), 0.0f, -std::cos(yaw) };
}

static Vector3 GetRightXZ(float yaw) {
    return Vector3{ std::cos(yaw), 0.0f, std::sin(yaw) };
}

static void UpdatePlayer(Player& player, float dt) {
    constexpr float kMouseSensitivity = 0.0025f;
    Vector2 mouseDelta = GetMouseDelta();
    player.yaw += mouseDelta.x * kMouseSensitivity;
    player.pitch -= mouseDelta.y * kMouseSensitivity;
    player.pitch = std::clamp(player.pitch, -1.25f, 1.15f);

    Vector3 forward = GetForwardXZ(player.yaw);
    Vector3 right = GetRightXZ(player.yaw);

    Vector3 moveDir{ 0.0f, 0.0f, 0.0f };
    if (IsKeyDown(KEY_W)) moveDir = Vector3Add(moveDir, forward);
    if (IsKeyDown(KEY_S)) moveDir = Vector3Subtract(moveDir, forward);
    if (IsKeyDown(KEY_D)) moveDir = Vector3Add(moveDir, right);
    if (IsKeyDown(KEY_A)) moveDir = Vector3Subtract(moveDir, right);

    float speed = IsKeyDown(KEY_LEFT_SHIFT) ? Player::kSprintSpeed : Player::kWalkSpeed;
    if (Vector3LengthSqr(moveDir) > 0.0f) {
        moveDir = Vector3Normalize(moveDir);
        player.velocity.x = moveDir.x * speed;
        player.velocity.z = moveDir.z * speed;
    } else {
        player.velocity.x = 0.0f;
        player.velocity.z = 0.0f;
    }

    if (player.grounded && IsKeyPressed(KEY_SPACE)) {
        player.velocity.y = Player::kJumpSpeed;
        player.grounded = false;
    }

    player.velocity.y -= Player::kGravity * dt;
    player.position = Vector3Add(player.position, Vector3Scale(player.velocity, dt));

    // Limite simples da arena de teste
    constexpr float kArenaHalf = 19.0f;
    player.position.x = std::clamp(player.position.x, -kArenaHalf, kArenaHalf);
    player.position.z = std::clamp(player.position.z, -kArenaHalf, kArenaHalf);

    // Chão simples
    if (player.position.y <= 0.0f) {
        player.position.y = 0.0f;
        player.velocity.y = 0.0f;
        player.grounded = true;
    }
}

static Camera3D BuildCamera(const Player& player, CameraModeView mode) {
    Camera3D cam{};
    cam.up = Vector3{ 0.0f, 1.0f, 0.0f };
    cam.fovy = (mode == CameraModeView::FirstPerson) ? 75.0f : 65.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    Vector3 lookDir{
        std::cos(player.pitch) * std::sin(player.yaw),
        std::sin(player.pitch),
        -std::cos(player.pitch) * std::cos(player.yaw)
    };
    Vector3 right = GetRightXZ(player.yaw);
    Vector3 eye = Vector3Add(player.position, Vector3{ 0.0f, Player::kEyeHeight, 0.0f });

    if (mode == CameraModeView::FirstPerson) {
        cam.position = eye;
        cam.target = Vector3Add(eye, lookDir);
    } else {
        // Câmera 3P sobre o ombro direito
        constexpr float kDistance = 4.6f;
        constexpr float kShoulderOffset = 0.75f;
        Vector3 offset = Vector3Add(
            Vector3Scale(lookDir, -kDistance),
            Vector3Scale(right, kShoulderOffset)
        );
        cam.position = Vector3Add(eye, offset);
        if (cam.position.y < 0.35f) cam.position.y = 0.35f;
        cam.target = Vector3Add(eye, Vector3Scale(lookDir, 6.0f));
    }

    return cam;
}

static void DrawTestArena() {
    // Plataforma flutuante principal
    DrawCube(Vector3{ 0.0f, -0.5f, 0.0f }, 40.0f, 1.0f, 40.0f, Color{ 218, 224, 232, 255 });
    DrawGrid(20, 2.0f);

    // Cofre central (placeholder)
    DrawCube(Vector3{ 0.0f, 1.5f, -6.0f }, 3.5f, 3.0f, 3.5f, Color{ 230, 175, 70, 255 });
    DrawCubeWires(Vector3{ 0.0f, 1.5f, -6.0f }, 3.5f, 3.0f, 3.5f, Color{ 120, 80, 25, 255 });

    // Pilares de referência para testar paralaxe e 1P/3P
    const Vector3 pillars[] = {
        { -10.0f, 2.5f, -10.0f },
        {  10.0f, 2.5f, -10.0f },
        { -10.0f, 2.5f,  10.0f },
        {  10.0f, 2.5f,  10.0f },
    };
    for (const auto& p : pillars) {
        DrawCube(p, 2.0f, 5.0f, 2.0f, Color{ 140, 160, 185, 255 });
        DrawCubeWires(p, 2.0f, 5.0f, 2.0f, Color{ 80, 95, 115, 255 });
    }

    // Portal de extração (placeholder)
    DrawCylinder(Vector3{ 0.0f, 0.1f, 14.0f }, 2.2f, 2.2f, 0.2f, 24, Color{ 90, 200, 230, 255 });
    DrawCylinderWires(Vector3{ 0.0f, 0.1f, 14.0f }, 2.2f, 2.2f, 0.2f, 24, Color{ 30, 110, 160, 255 });
}

static void DrawPlayerModel(const Player& player) {
    Vector3 bodyCenter = Vector3Add(player.position, Vector3{ 0.0f, 0.85f, 0.0f });
    DrawCapsule(
        Vector3Add(player.position, Vector3{ 0.0f, 0.35f, 0.0f }),
        Vector3Add(player.position, Vector3{ 0.0f, 1.35f, 0.0f }),
        Player::kRadius,
        10,
        6,
        Color{ 70, 110, 200, 255 }
    );
    // Cabeça
    DrawSphere(Vector3Add(bodyCenter, Vector3{ 0.0f, 0.72f, 0.0f }), 0.28f, Color{ 245, 220, 195, 255 });
}

int main() {
    const bool enetOk = (enet_initialize() == 0);
    if (!enetOk) {
        std::fprintf(stderr, "Aviso: falha ao inicializar ENet.\n");
    }

    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(1280, 720, "Arcane Heist - Prototype");
    SetTargetFPS(0); // destravado para testar 144+ FPS
    DisableCursor();

    Player player{};
    CameraModeView viewMode = CameraModeView::ThirdPerson;

    while (!WindowShouldClose()) {
        const float dt = GetFrameTime();

        if (IsKeyPressed(KEY_V)) {
            viewMode = (viewMode == CameraModeView::FirstPerson)
                ? CameraModeView::ThirdPerson
                : CameraModeView::FirstPerson;
        }

        UpdatePlayer(player, dt);
        Camera3D camera = BuildCamera(player, viewMode);

        BeginDrawing();
        ClearBackground(Color{ 150, 195, 235, 255 });

        BeginMode3D(camera);
        DrawTestArena();
        if (viewMode == CameraModeView::ThirdPerson) {
            DrawPlayerModel(player);
        }
        EndMode3D();

        // Mira simples no centro
        DrawCircle(GetScreenWidth() / 2, GetScreenHeight() / 2, 3.0f, Color{ 255, 255, 255, 220 });

        // HUD mínima
        DrawText(TextFormat("FPS: %d", GetFPS()), 16, 16, 20, DARKBLUE);
        DrawText(
            TextFormat("Camera: %s [V]", viewMode == CameraModeView::FirstPerson ? "1P" : "3P"),
            16, 42, 18, BLACK
        );
        DrawText("WASD: mover | Shift: correr | Espaco: pular | ESC: sair", 16, 68, 16, DARKGRAY);
        DrawText(
            TextFormat("ENet: %s", enetOk ? "OK" : "ERRO"),
            16, 92, 16, enetOk ? DARKGREEN : RED
        );

        EndDrawing();
    }

    CloseWindow();
    if (enetOk) {
        enet_deinitialize();
    }
    return 0;
}
