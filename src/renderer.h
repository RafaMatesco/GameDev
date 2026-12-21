#pragma once

#include "raylib.h"
#include "game.h"
#include "magic.h"
#include "net.h"
#include "player.h"
#include "world.h"

class Renderer {
public:
    void Init();
    void Shutdown();

    void DrawScene(const World& world, const Player& player, const MagicSystem& magic, const ExtractionState& game,
                   const Camera3D& camera, bool drawPlayerModel,
                   const std::unordered_map<uint32_t, RemotePlayer>* remotePlayers = nullptr, bool isHub = false);

private:
    Shader toonShader_{};
    Texture2D atlasTexture_{};
    Model customPlayerModel_{};
    int viewPosLoc_ = -1;
    int lightDirLoc_ = -1;
    bool shaderReady_ = false;
    bool atlasReady_ = false;
    bool hasCustomPlayerModel_ = false;
};
