#pragma once

#include "raylib.h"
#include "player.h"
#include "world.h"

enum class CameraModeView {
    FirstPerson,
    ThirdPerson
};

Camera3D BuildPlayerCamera(const Player& player, const World& world, CameraModeView mode, float shoulderSide = 1.0f);
