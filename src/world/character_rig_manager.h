#pragma once

#include "engine/servers/asset_manager.h"
#include "engine/servers/rendering_server.h"

#include <array>
#include <filesystem>
#include <string>

namespace grimor {

enum class CharAnimClip : uint8_t {
  Idle = 0,
  Walk,
  Jog,
  Sprint,
  Jump,
  Cast,
  SwordSlash,
  Interact,
  Talk,
  Count
};

// Gerencia os modelos 3D skinned reais (corpo + roupa modular com
// Auto Body Masking GPU + cabelo + arma em hand_r) e animações UAL1_Standard.
// Zero alocações no hot path.
class CharacterRigManager {
public:
  bool Init(const std::filesystem::path &assetsRoot,
            engine::AssetManager &assets, engine::RenderingServer &renderer);
  void Shutdown(engine::AssetManager &assets);
  bool IsReady() const { return ready_; }

  // Submete personagem feminino (Jogador) com roupa Ranger ou Peasant (Claustro)
  void SubmitPlayer(engine::RenderingServer &renderer,
                    engine::AssetManager &assets, Vector3 pos, float yawDeg,
                    CharAnimClip clip, float animTimeSec, bool inCloister,
                    Color outfitTint, bool useSword, Color weaponTint);

  // Submete personagem masculino (Inquisidores, Runógrafo, Peers Remotos)
  void SubmitMaleNpc(engine::RenderingServer &renderer,
                     engine::AssetManager &assets, Vector3 pos, float yawDeg,
                     CharAnimClip clip, float animTimeSec, bool peasantOutfit,
                     Color outfitTint, bool holdStaff);

private:
  static constexpr size_t kClipCount = static_cast<size_t>(CharAnimClip::Count);

  struct SkinnedPart {
    engine::ModelHandle handle{};
    std::array<ModelAnimation, kClipCount> clips{};
    std::array<bool, kClipCount> hasClip{};
    int handRBoneIdx = -1;
  };

  void LoadSkinnedPart(const std::filesystem::path &path,
                       const ModelAnimation *srcAnims, int srcCount,
                       engine::AssetManager &assets,
                       engine::RenderingServer &renderer, SkinnedPart &out);
  void UnloadSkinnedPart(SkinnedPart &part, engine::AssetManager &assets);
  void AnimatePart(SkinnedPart &part, engine::AssetManager &assets,
                   CharAnimClip clip, float animTimeSec, int &outFrame);
  void SubmitWeaponOnHandR(const SkinnedPart &bodyPart,
                           engine::ModelHandle weaponHandle,
                           engine::RenderingServer &renderer,
                           engine::AssetManager &assets, Vector3 actorPos,
                           float yawDeg, CharAnimClip clip, int frame,
                           float scale, Color tint) const;

  SkinnedPart femBody_{};
  SkinnedPart femRanger_{};
  SkinnedPart femPeasant_{};
  SkinnedPart femHair_{};

  SkinnedPart maleBody_{};
  SkinnedPart maleRanger_{};
  SkinnedPart malePeasant_{};
  SkinnedPart maleHair_{};

  engine::ModelOcclusionMask femRangerMask_{};
  engine::ModelOcclusionMask femPeasantMask_{};
  engine::ModelOcclusionMask maleRangerMask_{};
  engine::ModelOcclusionMask malePeasantMask_{};

  engine::ModelHandle staffHandle_{};
  engine::ModelHandle swordHandle_{};
  bool ready_ = false;
};

} // namespace grimor
