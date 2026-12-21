#include "camera.h"
#include "raymath.h"

#include <cmath>

Camera3D BuildPlayerCamera(const Player& player, const World& world, CameraModeView mode) {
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
        // Câmera 3P sobre o ombro direito com colisão contra paredes/pilares
        constexpr float kDistance = 4.6f;
        constexpr float kShoulderOffset = 0.75f;
        Vector3 offset = Vector3Add(
            Vector3Scale(lookDir, -kDistance),
            Vector3Scale(right, kShoulderOffset)
        );
        Vector3 desiredPos = Vector3Add(eye, offset);
        cam.position = world.ResolveCameraCollision(eye, desiredPos, 0.30f);
        cam.target = Vector3Add(eye, Vector3Scale(lookDir, 6.0f));
    }

    return cam;
}
