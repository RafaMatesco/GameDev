#pragma once

#include "raylib.h"
#include "game.h"
#include "magic.h"
#include "net.h"
#include "player.h"
#include "world.h"

#include <array>
#include <vector>

enum class AnimState {
    Idle = 0,
    Run = 1,
    Jump = 2,
    Cast = 3,
    Walk = 4,
    Hit = 5,
    Count = 6
};

struct AnimatedRigModel {
    Model model{};
    std::array<ModelAnimation, static_cast<size_t>(AnimState::Count)> anims{};
    std::array<bool, static_cast<size_t>(AnimState::Count)> hasAnim{};
    std::vector<bool> hideIn1P;
    int handSlotBoneIdx = -1;
    bool loaded = false;
};

class Renderer {
public:
    void Init();
    void Shutdown();

    void DrawScene(const World& world, const Player& player, const MagicSystem& magic, const ExtractionState& game,
                   const Camera3D& camera, bool drawPlayerModel,
                   const std::unordered_map<uint32_t, RemotePlayer>* remotePlayers = nullptr, bool isHub = false,
                   bool isFirstPerson = false);
    uint8_t GetLocalAnimState() const { return static_cast<uint8_t>(localAnimState_); }

private:
    enum class RigKind {
        Mage = 0,
        Knight = 1,
        Rogue = 2,
        Ranger = 3,
        SkeletonWarrior = 4,
        SkeletonRogue = 5,
        SkeletonMage = 6,
        Count = 7
    };

    enum class WeaponKind {
        Staff = 0,
        Sword = 1,
        Dagger = 2,
        Wand = 3,
        Count = 4
    };

    enum class PropKind {
        Chest = 0,
        ChestGold = 1,
        Pillar = 2,
        Column = 3,
        TableForge = 4,
        TableAlchemy = 5,
        Barrel = 6,
        Crates = 7,
        Banner = 8,
        Torch = 9,
        Tree1 = 10,
        Tree2 = 11,
        Rock1 = 12,
        Rock2 = 13,
        Bush = 14,
        Count = 15
    };

    void LoadRigModel(RigKind kind, const char* modelPath,
                      const ModelAnimation* generalAnims, int generalCount,
                      const ModelAnimation* moveAnims, int moveCount,
                      const ModelAnimation* rangedAnims = nullptr, int rangedCount = 0);
    void LoadWeaponModel(WeaponKind kind, const char* modelPath);
    void LoadPropModel(PropKind kind, const char* modelPath);
    static bool RemapAnimationToModel(const Model& model, const ModelAnimation& src, ModelAnimation& dst);
    static void UnloadRemappedAnimation(ModelAnimation& anim);

    Shader toonShader_{};
    Texture2D atlasTexture_{};
    std::array<AnimatedRigModel, static_cast<size_t>(RigKind::Count)> playerRigs_{};
    std::array<Model, static_cast<size_t>(WeaponKind::Count)> weaponModels_{};
    std::array<bool, static_cast<size_t>(WeaponKind::Count)> weaponLoaded_{};
    std::array<Model, static_cast<size_t>(PropKind::Count)> propModels_{};
    std::array<bool, static_cast<size_t>(PropKind::Count)> propLoaded_{};
    int viewPosLoc_ = -1;
    int lightDirLoc_ = -1;
    bool shaderReady_ = false;
    bool atlasReady_ = false;

    // Estado de animação do jogador local
    AnimState localAnimState_ = AnimState::Idle;
    float localAnimTime_ = 0.0f;
    float castAnimTimer_ = 0.0f;
    float castAnimDuration_ = 0.35f;
    float prevPrimaryCd_ = 0.0f;
    float prevUtility1Cd_ = 0.0f;
    float prevUtility2Cd_ = 0.0f;
};
