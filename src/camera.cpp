#include "camera.h"
#include "raymath.h"

#include <cmath>

Camera3D BuildPlayerCamera(const Player& player, const World& world, CameraModeView mode, float shoulderSide) {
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
        // Câmera 1P na altura dos olhos (cabeça/chapéu são ocultados no cliente local em Renderer)
        Vector3 forwardXZ = GetForwardXZ(player.yaw);
        cam.position = Vector3Add(eye, Vector3Add(Vector3Scale(forwardXZ, 0.16f), Vector3{ 0.0f, 0.06f, 0.0f }));
        cam.target = Vector3Add(cam.position, lookDir);
    } else {
        // Câmera 3P sobre o ombro (direito/esquerdo via shoulderSide) sem o personagem tampar a mira
        constexpr float kDistance = 4.3f;
        constexpr float kShoulderOffset = 0.95f;
        constexpr float kHeightOffset = 0.38f;
        Vector3 pivot = Vector3Add(eye, Vector3Add(Vector3Scale(right, kShoulderOffset * shoulderSide),
                                                   Vector3{ 0.0f, kHeightOffset, 0.0f }));
        Vector3 desiredPos = Vector3Add(pivot, Vector3Scale(lookDir, -kDistance));
        cam.position = world.ResolveCameraCollision(eye, desiredPos, 0.30f);
        cam.target = Vector3Add(pivot, Vector3Scale(lookDir, 24.0f));
    }

    return cam;
}
