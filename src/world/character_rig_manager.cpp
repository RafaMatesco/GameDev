#include "character_rig_manager.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace grimor {

namespace {

constexpr float kAnimFps = 30.0f;

const char *ClipNameFor(CharAnimClip c) {
  switch (c) {
  case CharAnimClip::Idle:       return "Idle_Loop";
  case CharAnimClip::Walk:       return "Walk_Loop";
  case CharAnimClip::Jog:        return "Jog_Fwd_Loop";
  case CharAnimClip::Sprint:     return "Sprint_Loop";
  case CharAnimClip::Jump:       return "Jump_Loop";
  case CharAnimClip::Cast:       return "Spell_Simple_Shoot";
  case CharAnimClip::SwordSlash: return "Sword_Attack";
  case CharAnimClip::Interact:   return "Interact";
  case CharAnimClip::Talk:       return "Idle_Talking_Loop";
  default:                       return "Idle_Loop";
  }
}

const ModelAnimation *FindClip(const ModelAnimation *anims, int count,
                               const char *name) {
  if (!anims || count <= 0 || !name)
    return nullptr;
  for (int i = 0; i < count; ++i) {
    if (std::strcmp(anims[i].name, name) == 0)
      return &anims[i];
  }
  return nullptr;
}

} // namespace

void CharacterRigManager::LoadSkinnedPart(const std::filesystem::path &path,
                                          const ModelAnimation *srcAnims,
                                          int srcCount,
                                          engine::AssetManager &assets,
                                          engine::RenderingServer &renderer,
                                          SkinnedPart &out) {
  const std::string pStr = path.string();
  out.handle = renderer.LoadStaticModel(pStr.c_str());
  Model *m = assets.GetModel(out.handle);
  if (!m)
    return;

  out.handRBoneIdx = -1;
  for (int b = 0; b < m->boneCount; ++b) {
    if (std::strcmp(m->bones[b].name, "hand_r") == 0) {
      out.handRBoneIdx = b;
      break;
    }
  }

  for (size_t i = 0; i < kClipCount; ++i) {
    const char *cname = ClipNameFor(static_cast<CharAnimClip>(i));
    const ModelAnimation *src = FindClip(srcAnims, srcCount, cname);
    if (!src)
      src = FindClip(srcAnims, srcCount, "Idle_Loop");
    if (src &&
        engine::RenderingServer::RemapAnimationToModel(*m, *src, out.clips[i])) {
      out.hasClip[i] = true;
    }
  }
}

void CharacterRigManager::UnloadSkinnedPart(SkinnedPart &part,
                                            engine::AssetManager &assets) {
  for (size_t i = 0; i < kClipCount; ++i) {
    if (part.hasClip[i]) {
      engine::RenderingServer::UnloadRemappedAnimation(part.clips[i]);
      part.hasClip[i] = false;
    }
  }
  if (part.handle.IsValid()) {
    assets.Release(part.handle);
    part.handle = {};
  }
}

bool CharacterRigManager::Init(const std::filesystem::path &assetsRoot,
                               engine::AssetManager &assets,
                               engine::RenderingServer &renderer) {
  const std::filesystem::path animPath =
      assetsRoot / "animations" / "UAL1_Standard.glb";
  if (!std::filesystem::exists(animPath))
    return false;

  int animCount = 0;
  ModelAnimation *srcAnims =
      LoadModelAnimations(animPath.string().c_str(), &animCount);
  if (!srcAnims || animCount <= 0)
    return false;

  const auto modelsDir = assetsRoot / "models";
  LoadSkinnedPart(modelsDir / "Superhero_Female_FullBody.gltf", srcAnims,
                  animCount, assets, renderer, femBody_);
  LoadSkinnedPart(modelsDir / "Female_Ranger.gltf", srcAnims, animCount, assets,
                  renderer, femRanger_);
  LoadSkinnedPart(modelsDir / "Female_Peasant.gltf", srcAnims, animCount,
                  assets, renderer, femPeasant_);
  LoadSkinnedPart(modelsDir / "Hair_Long.gltf", srcAnims, animCount, assets,
                  renderer, femHair_);

  LoadSkinnedPart(modelsDir / "Superhero_Male_FullBody.gltf", srcAnims,
                  animCount, assets, renderer, maleBody_);
  LoadSkinnedPart(modelsDir / "Male_Ranger.gltf", srcAnims, animCount, assets,
                  renderer, maleRanger_);
  LoadSkinnedPart(modelsDir / "Male_Peasant.gltf", srcAnims, animCount, assets,
                  renderer, malePeasant_);
  LoadSkinnedPart(modelsDir / "Hair_SimpleParted.gltf", srcAnims, animCount,
                  assets, renderer, maleHair_);

  UnloadModelAnimations(srcAnims, animCount);

  // Gera máscaras GPU de Auto Body Masking (elimina 100% do clipping pele/roupa)
  if (const Model *fb = assets.GetModel(femBody_.handle)) {
    if (const Model *fr = assets.GetModel(femRanger_.handle)) {
      engine::OccluderInput occ{fr, 0u};
      femRangerMask_ =
          engine::RenderingServer::BuildOcclusionMaskGPU(*fb, &occ, 1);
    }
    if (const Model *fp = assets.GetModel(femPeasant_.handle)) {
      engine::OccluderInput occ{fp, 0u};
      femPeasantMask_ =
          engine::RenderingServer::BuildOcclusionMaskGPU(*fb, &occ, 1);
    }
  }
  if (const Model *mb = assets.GetModel(maleBody_.handle)) {
    if (const Model *mr = assets.GetModel(maleRanger_.handle)) {
      engine::OccluderInput occ{mr, 0u};
      maleRangerMask_ =
          engine::RenderingServer::BuildOcclusionMaskGPU(*mb, &occ, 1);
    }
    if (const Model *mp = assets.GetModel(malePeasant_.handle)) {
      engine::OccluderInput occ{mp, 0u};
      malePeasantMask_ =
          engine::RenderingServer::BuildOcclusionMaskGPU(*mb, &occ, 1);
    }
  }

  const auto weapDir = assetsRoot / "weapons";
  staffHandle_ = renderer.LoadStaticModel((weapDir / "staff.gltf").string().c_str());
  swordHandle_ =
      renderer.LoadStaticModel((weapDir / "sword_1handed.gltf").string().c_str());

  ready_ = femBody_.handle.IsValid() && maleBody_.handle.IsValid();
  return ready_;
}

void CharacterRigManager::Shutdown(engine::AssetManager &assets) {
  engine::RenderingServer::UnloadOcclusionMaskGPU(femRangerMask_);
  engine::RenderingServer::UnloadOcclusionMaskGPU(femPeasantMask_);
  engine::RenderingServer::UnloadOcclusionMaskGPU(maleRangerMask_);
  engine::RenderingServer::UnloadOcclusionMaskGPU(malePeasantMask_);

  UnloadSkinnedPart(femBody_, assets);
  UnloadSkinnedPart(femRanger_, assets);
  UnloadSkinnedPart(femPeasant_, assets);
  UnloadSkinnedPart(femHair_, assets);
  UnloadSkinnedPart(maleBody_, assets);
  UnloadSkinnedPart(maleRanger_, assets);
  UnloadSkinnedPart(malePeasant_, assets);
  UnloadSkinnedPart(maleHair_, assets);

  if (staffHandle_.IsValid()) {
    assets.Release(staffHandle_);
    staffHandle_ = {};
  }
  if (swordHandle_.IsValid()) {
    assets.Release(swordHandle_);
    swordHandle_ = {};
  }
  ready_ = false;
}

void CharacterRigManager::AnimatePart(SkinnedPart &part,
                                      engine::AssetManager &assets,
                                      CharAnimClip clip, float animTimeSec,
                                      int &outFrame) {
  outFrame = 0;
  Model *m = assets.GetModel(part.handle);
  const size_t ci = static_cast<size_t>(clip);
  if (!m || ci >= kClipCount || !part.hasClip[ci])
    return;
  const ModelAnimation &anim = part.clips[ci];
  if (anim.frameCount > 1) {
    int f = static_cast<int>(std::floor(animTimeSec * kAnimFps)) % anim.frameCount;
    if (f < 0)
      f += anim.frameCount;
    outFrame = f;
  }
  engine::RenderingServer::UpdateSkinnedModel(*m, anim, outFrame);
}

void CharacterRigManager::SubmitWeaponOnHandR(
    const SkinnedPart &bodyPart, engine::ModelHandle weaponHandle,
    engine::RenderingServer &renderer, engine::AssetManager &, Vector3 actorPos,
    float yawDeg, CharAnimClip clip, int frame, float scale, Color tint) const {
  if (!weaponHandle.IsValid() || bodyPart.handRBoneIdx < 0)
    return;
  const size_t ci = static_cast<size_t>(clip);
  if (ci >= kClipCount || !bodyPart.hasClip[ci])
    return;
  const ModelAnimation &anim = bodyPart.clips[ci];
  if (!anim.framePoses || frame < 0 || frame >= anim.frameCount ||
      bodyPart.handRBoneIdx >= anim.boneCount)
    return;

  const Transform &bt = anim.framePoses[frame][bodyPart.handRBoneIdx];
  const Matrix grip = MatrixMultiply(MatrixScale(scale, scale, scale),
                                     MatrixRotateX(90.0f * DEG2RAD));
  const Matrix boneMat = MatrixMultiply(
      MatrixMultiply(MatrixScale(bt.scale.x, bt.scale.y, bt.scale.z),
                     QuaternionToMatrix(bt.rotation)),
      MatrixTranslate(bt.translation.x, bt.translation.y, bt.translation.z));
  const Matrix actorWorld = MatrixMultiply(
      MatrixRotateY(yawDeg * DEG2RAD),
      MatrixTranslate(actorPos.x, actorPos.y, actorPos.z));
  const Matrix wMat = MatrixMultiply(MatrixMultiply(grip, boneMat), actorWorld);

  // Decompõe posição, rotação e escala para StaticMeshCmd
  Vector3 wPos{wMat.m12, wMat.m13, wMat.m14};
  Vector3 colX{wMat.m0, wMat.m1, wMat.m2};
  Vector3 colY{wMat.m4, wMat.m5, wMat.m6};
  Vector3 colZ{wMat.m8, wMat.m9, wMat.m10};
  Vector3 wScale{Vector3Length(colX), Vector3Length(colY), Vector3Length(colZ)};
  Matrix rMat = MatrixIdentity();
  if (wScale.x > 1e-5f) { rMat.m0 = colX.x / wScale.x; rMat.m1 = colX.y / wScale.x; rMat.m2 = colX.z / wScale.x; }
  if (wScale.y > 1e-5f) { rMat.m4 = colY.x / wScale.y; rMat.m5 = colY.y / wScale.y; rMat.m6 = colY.z / wScale.y; }
  if (wScale.z > 1e-5f) { rMat.m8 = colZ.x / wScale.z; rMat.m9 = colZ.y / wScale.z; rMat.m10 = colZ.z / wScale.z; }
  Vector3 axis{0, 1, 0};
  float angleRad = 0.0f;
  QuaternionToAxisAngle(QuaternionFromMatrix(rMat), &axis, &angleRad);

  engine::StaticMeshCmd cmd;
  cmd.model = weaponHandle;
  cmd.position = wPos;
  cmd.rotationAxis = (Vector3LengthSqr(axis) > 1e-6f) ? axis : Vector3{0, 1, 0};
  cmd.rotationDeg = angleRad * RAD2DEG;
  cmd.scale = wScale;
  cmd.tint = tint;
  cmd.cullRadius = 2.5f;
  renderer.SubmitStaticMesh(cmd);
}

void CharacterRigManager::SubmitPlayer(engine::RenderingServer &renderer,
                                       engine::AssetManager &assets,
                                       Vector3 pos, float yawDeg,
                                       CharAnimClip clip, float animTimeSec,
                                       bool inCloister, Color outfitTint,
                                       bool useSword, Color weaponTint) {
  if (!ready_)
    return;
  int frame = 0;
  AnimatePart(femBody_, assets, clip, animTimeSec, frame);

  SkinnedPart &outfit = inCloister ? femPeasant_ : femRanger_;
  const auto &mask = inCloister ? femPeasantMask_ : femRangerMask_;
  int dummyFrame = 0;
  AnimatePart(outfit, assets, clip, animTimeSec, dummyFrame);
  AnimatePart(femHair_, assets, clip, animTimeSec, dummyFrame);

  engine::StaticMeshCmd bodyCmd;
  bodyCmd.model = femBody_.handle;
  bodyCmd.position = pos;
  bodyCmd.rotationAxis = {0, 1, 0};
  bodyCmd.rotationDeg = yawDeg;
  bodyCmd.scale = {1, 1, 1};
  bodyCmd.tint = WHITE;
  bodyCmd.occlusionMask = mask.IsActive() ? &mask : nullptr;
  bodyCmd.cullRadius = 2.5f;
  renderer.SubmitStaticMesh(bodyCmd);

  engine::StaticMeshCmd outCmd = bodyCmd;
  outCmd.model = outfit.handle;
  outCmd.occlusionMask = nullptr;
  outCmd.surfaceOffset = 0.002f;
  outCmd.tint = outfitTint;
  renderer.SubmitStaticMesh(outCmd);

  engine::StaticMeshCmd hairCmd = bodyCmd;
  hairCmd.model = femHair_.handle;
  hairCmd.occlusionMask = nullptr;
  hairCmd.tint = Color{45, 38, 52, 255};
  renderer.SubmitStaticMesh(hairCmd);

  if (!inCloister) {
    SubmitWeaponOnHandR(femBody_, useSword ? swordHandle_ : staffHandle_,
                        renderer, assets, pos, yawDeg, clip, frame,
                        useSword ? 0.58f : 0.62f, weaponTint);
  }
}

void CharacterRigManager::SubmitMaleNpc(engine::RenderingServer &renderer,
                                        engine::AssetManager &assets,
                                        Vector3 pos, float yawDeg,
                                        CharAnimClip clip, float animTimeSec,
                                        bool peasantOutfit, Color outfitTint,
                                        bool holdStaff) {
  if (!ready_)
    return;
  int frame = 0;
  AnimatePart(maleBody_, assets, clip, animTimeSec, frame);

  SkinnedPart &outfit = peasantOutfit ? malePeasant_ : maleRanger_;
  const auto &mask = peasantOutfit ? malePeasantMask_ : maleRangerMask_;
  int dummyFrame = 0;
  AnimatePart(outfit, assets, clip, animTimeSec, dummyFrame);
  AnimatePart(maleHair_, assets, clip, animTimeSec, dummyFrame);

  engine::StaticMeshCmd bodyCmd;
  bodyCmd.model = maleBody_.handle;
  bodyCmd.position = pos;
  bodyCmd.rotationAxis = {0, 1, 0};
  bodyCmd.rotationDeg = yawDeg;
  bodyCmd.scale = {1, 1, 1};
  bodyCmd.tint = WHITE;
  bodyCmd.occlusionMask = mask.IsActive() ? &mask : nullptr;
  bodyCmd.cullRadius = 2.5f;
  renderer.SubmitStaticMesh(bodyCmd);

  engine::StaticMeshCmd outCmd = bodyCmd;
  outCmd.model = outfit.handle;
  outCmd.occlusionMask = nullptr;
  outCmd.surfaceOffset = 0.002f;
  outCmd.tint = outfitTint;
  renderer.SubmitStaticMesh(outCmd);

  engine::StaticMeshCmd hairCmd = bodyCmd;
  hairCmd.model = maleHair_.handle;
  hairCmd.occlusionMask = nullptr;
  hairCmd.tint = Color{42, 42, 48, 255};
  renderer.SubmitStaticMesh(hairCmd);

  if (holdStaff) {
    SubmitWeaponOnHandR(maleBody_, staffHandle_, renderer, assets, pos, yawDeg,
                        clip, frame, 0.62f, Color{200, 120, 145, 255});
  }
}

} // namespace grimor
