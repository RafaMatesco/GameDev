#pragma once

#include "../data/game_types.h"
#include "../net/net.h"
#include "../systems/extraction_state.h"
#include "../systems/magic.h"
#include "../systems/player.h"
#include "../systems/player_anim.h"
#include "../world/world.h"
#include "engine/servers/asset_manager.h"
#include "engine/servers/rendering_server.h"

#include <array>
#include <unordered_map>

// Adaptador Visual da Camada de Jogo (GameSceneView):
// Registra os assets 3D de Arcane Heist via Handles no RenderingServer e traduz o estado
// das entidades do jogo em comandos puros de renderização (StaticMeshCmd, SkinnedActorCmd, VFX).
class GameSceneView {
public:
    void Init(engine::AssetManager& assets, engine::RenderingServer& renderer);

    void Render3DScene(engine::RenderingServer& renderer,
                       const World& world,
                       const Player& renderPlayer,
                       const PlayerAnimController& playerAnim,
                       const MagicSystem& magic,
                       const ExtractionState& game,
                       const Camera3D& camera,
                       int viewportW,
                       int viewportH,
                       double elapsedSec,
                       bool drawLocalPlayer,
                       bool isFirstPerson,
                       bool isHub,
                       const std::unordered_map<uint32_t, RemotePlayer>& remotePlayers,
                       const std::vector<TacticalPing>& pings) const;

private:
    void SubmitCharacter(engine::RenderingServer& renderer,
                         const Vector3& pos,
                         float yawRad,
                         ClassType cls,
                         AnimState animState,
                         bool useCastProgress,
                         float castProgress01,
                         float animTimeSec,
                         bool hideHead1P) const;

    std::array<engine::RigHandle, static_cast<size_t>(OutfitRigId::Count)> outfitRigs_{};
    engine::RigHandle monsterPuglinRig_{};
    engine::RigHandle monsterImpRig_{};
    engine::RigHandle headMaleRig_{};
    engine::RigHandle headFemaleRig_{};
    engine::RigHandle hairMaleRig_{};
    engine::RigHandle hairFemaleRig_{};

    std::array<engine::ModelHandle, static_cast<size_t>(WeaponVisualId::Count)> weaponModels_{};
    std::array<engine::ModelHandle, static_cast<size_t>(SceneryModelId::Count)> sceneryModels_{};
};
