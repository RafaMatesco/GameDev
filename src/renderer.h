#pragma once

#include "raylib.h"
#include "game.h"
#include "magic.h"
#include "player.h"
#include "world.h"

class Renderer {
public:
    void Init();
    void Shutdown();

    void DrawScene(const World& world, const Player& player, const MagicSystem& magic, const ExtractionState& game, const Camera3D& camera, bool drawPlayerModel);

private:
    Shader toonShader_{};
    int viewPosLoc_ = -1;
    int lightDirLoc_ = -1;
    bool shaderReady_ = false;
};
