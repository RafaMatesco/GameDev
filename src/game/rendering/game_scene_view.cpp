#include "game_scene_view.h"
#include "../data/game_catalog.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>

void GameSceneView::Init(engine::AssetManager& assets, engine::RenderingServer& renderer) {
    const engine::AnimationSetHandle ual1 = assets.LoadAnimations("assets/animations/UAL1_Standard.glb");
    const engine::AnimationSetHandle ual2 = assets.LoadAnimations("assets/animations/UAL2_Standard.glb");

    static constexpr engine::RigClipMapping kStandardClips[] = {
        { static_cast<uint8_t>(AnimState::Idle), "Idle_Loop",          "Idle_FoldArms_Loop" },
        { static_cast<uint8_t>(AnimState::Run),  "Sprint_Loop",        "Walk_Loop" },
        { static_cast<uint8_t>(AnimState::Jump), "Jump_Loop",          "NinjaJump_Idle_Loop" },
        { static_cast<uint8_t>(AnimState::Cast), "Spell_Simple_Shoot", "Melee_Hook" },
        { static_cast<uint8_t>(AnimState::Walk), "Walk_Loop",          "Walk_Carry_Loop" },
        { static_cast<uint8_t>(AnimState::Hit),  "Hit_Chest",          "Hit_Knockback" },
    };

    auto makeRigDesc = [&](const char* path, bool headOnly = false) {
        engine::RigLoadDesc d{};
        d.modelPath        = path;
        d.primaryAnimSet   = ual1;
        d.fallbackAnimSet  = ual2;
        d.clips            = kStandardClips;
        d.clipCount        = sizeof(kStandardClips) / sizeof(kStandardClips[0]);
        d.clipBelowHeight  = headOnly;
        d.minVertexY       = 1.42f;
        return d;
    };

    for (size_t i = 0; i < static_cast<size_t>(OutfitRigId::Count); ++i) {
        const char* path = GetOutfitModelPath(static_cast<OutfitRigId>(i));
        outfitRigs_[i] = renderer.LoadRig(makeRigDesc(path, false));
    }
    monsterPuglinRig_ = renderer.LoadRig(makeRigDesc("assets/models/puglin.glb", false));
    monsterImpRig_    = renderer.LoadRig(makeRigDesc("assets/models/imp.glb", false));
    headMaleRig_      = renderer.LoadRig(makeRigDesc("assets/models/Superhero_Male_FullBody.gltf", true));
    headFemaleRig_    = renderer.LoadRig(makeRigDesc("assets/models/Superhero_Female_FullBody.gltf", true));
    hairMaleRig_      = renderer.LoadRig(makeRigDesc("assets/models/Hair_SimpleParted.gltf", false));
    hairFemaleRig_    = renderer.LoadRig(makeRigDesc("assets/models/Hair_Long.gltf", false));

    assets.Release(ual1);
    assets.Release(ual2);

    for (size_t i = 0; i < static_cast<size_t>(WeaponVisualId::Count); ++i) {
        weaponModels_[i] = renderer.LoadStaticModel(GetWeaponModelPath(static_cast<WeaponVisualId>(i)));
    }
    for (size_t i = 0; i < static_cast<size_t>(SceneryModelId::Count); ++i) {
        sceneryModels_[i] = renderer.LoadStaticModel(GetSceneryModelPath(static_cast<SceneryModelId>(i)));
    }
}

void GameSceneView::SubmitCharacter(engine::RenderingServer& renderer,
                                    const Vector3& pos,
                                    float yawRad,
                                    ClassType cls,
                                    AnimState animState,
                                    bool useCastProgress,
                                    float castProgress01,
                                    float animTimeSec,
                                    bool hideHead1P) const {
    const ClassGrimoireDef& def = GetClassDef(cls);

    engine::SkinnedActorCmd cmd{};
    cmd.bodyRig   = outfitRigs_[static_cast<size_t>(def.outfitRig)];
    cmd.headRig   = def.femaleBody ? headFemaleRig_ : headMaleRig_;
    cmd.hairRig   = def.hasHood ? engine::RigHandle{} : (def.femaleBody ? hairFemaleRig_ : hairMaleRig_);
    cmd.weaponModel = weaponModels_[static_cast<size_t>(def.weaponVisual)];
    cmd.weaponScale = (def.weaponVisual == WeaponVisualId::Staff) ? 0.72f : 0.54f;

    cmd.position = pos;
    cmd.yawDeg   = 180.0f - yawRad * RAD2DEG;
    cmd.scale    = 1.0f;
    cmd.bodyTint = def.modelTint;

    cmd.clipSlot = static_cast<uint8_t>(animState);
    cmd.useNormalizedClipProgress = useCastProgress;
    cmd.clipProgress01  = castProgress01;
    cmd.animPhaseFrames = animTimeSec * 30.0f;
    cmd.hideHeadSubmeshes = hideHead1P;
    cmd.cullRadius  = 2.2f;
    cmd.maxDrawDist = 110.0f;

    renderer.SubmitSkinnedActor(cmd);
}

void GameSceneView::Render3DScene(engine::RenderingServer& renderer,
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
                                  const std::vector<TacticalPing>& pings) const {
    const Color skyColor = isHub
        ? Color{ 165, 208, 232, 255 }
        : (game.eclipseTimer > 0.0f
            ? Color{ 24, 16, 42, 255 }
            : GetContractDef(game.activeContract).skyColor);

    renderer.BeginScene(camera, skyColor, viewportW, viewportH);

    const float time = static_cast<float>(elapsedSec);
    constexpr float kBaseSceneryCull = 140.0f;
    constexpr float kEntityCullDist  = 98.0f;

    // 1) Cenário modular estático (submetido ao OpaqueSceneryPass com Frustum Culling + ordenação por modelo)
    for (const auto& inst : world.scenery) {
        const engine::ModelHandle mh = sceneryModels_[static_cast<size_t>(inst.model)];
        if (!mh.IsValid()) continue;
        const float maxDist = (inst.cullRadius < 3.0f) ? 62.0f : (kBaseSceneryCull + inst.cullRadius * 4.5f);
        renderer.SubmitStaticMesh(engine::StaticMeshCmd{
            mh, inst.position, inst.rotationAxis, inst.rotationDeg, inst.scale, inst.tint, inst.cullRadius, maxDist
        });
    }

    // 2) Cofres 3D interativos
    if (!isHub) {
        for (const auto& v : game.vaults) {
            const SceneryModelId ck = v.isMain ? SceneryModelId::ChestGold : SceneryModelId::ChestWood;
            const engine::ModelHandle mh = sceneryModels_[static_cast<size_t>(ck)];
            if (!mh.IsValid()) continue;

            const float baseSc = v.isMain ? 1.15f : 1.05f;
            float scX = baseSc, scY = baseSc, scZ = baseSc;
            if (!v.opened && v.openProgress > 0.0f) {
                const float pulse = std::sin(time * 28.0f) * 0.06f * v.openProgress;
                scX += pulse;
                scY += 0.14f * v.openProgress - pulse;
                scZ += pulse;
            } else if (v.opened) {
                scY *= 0.90f;
            }
            const Color tint = v.opened ? Color{ 140, 145, 156, 255 } : WHITE;
            const Vector3 cPos{ v.position.x, v.position.y - 0.35f, v.position.z };
            renderer.SubmitStaticMesh(engine::StaticMeshCmd{
                mh, cPos, Vector3{ 0.0f, 1.0f, 0.0f }, 0.0f, Vector3{ scX, scY, scZ }, tint, 2.2f, kEntityCullDist
            });
        }
    }

    // 3) Pontes de Luz Temporárias (submetidas ao TranslucentMeshPass back-to-front)
    const engine::ModelHandle slabHandle = sceneryModels_[static_cast<size_t>(SceneryModelId::RockSlabSquare)];
    if (slabHandle.IsValid()) {
        for (const auto& plat : magic.tempPlatforms) {
            const float alpha = (plat.lifetime < 1.5f) ? (plat.lifetime / 1.5f) : 1.0f;
            const Color c{ 255, 236, 140, static_cast<unsigned char>(225.0f * alpha) };
            renderer.SubmitTranslucentMesh(engine::StaticMeshCmd{
                slabHandle, plat.center, Vector3{ 0.0f, 1.0f, 0.0f }, 0.0f,
                Vector3{ plat.size.x * 0.5f, 1.2f, plat.size.z * 0.5f }, c, 3.2f, 130.0f
            });
        }
    }

    // 4) Guardiões 3D (submetidos ao SkinnedActorsPass orientados a EnemyArchetypeDef)
    if (!isHub) {
        for (size_t ei = 0; ei < game.enemies.size(); ++ei) {
            const auto& e = game.enemies[ei];
            if (!e.alive) continue;

            const EnemyArchetypeDef& arch = GetEnemyArchetype(e.kind);
            const AnimState eAnim = (e.hitFlashTimer > 0.0f) ? AnimState::Hit
                                  : (e.kind == EnemyKind::Scout) ? AnimState::Run
                                  : AnimState::Walk;
            const Vector3 lookTarget = (Vector3Distance(e.position, renderPlayer.position) < 24.0f)
                ? renderPlayer.position
                : (e.goingToB ? e.patrolB : e.patrolA);

            engine::SkinnedActorCmd cmd{};
            cmd.bodyRig  = arch.usesImpModel ? monsterImpRig_ : monsterPuglinRig_;
            cmd.position = e.position;
            cmd.yawDeg   = std::atan2(lookTarget.x - e.position.x, lookTarget.z - e.position.z) * RAD2DEG;
            cmd.scale    = arch.visualScale;
            cmd.bodyTint = (e.hitFlashTimer > 0.0f) ? Color{ 255, 120, 120, 255 } : arch.modelTint;
            cmd.clipSlot = static_cast<uint8_t>(eAnim);
            cmd.animPhaseFrames = time * arch.animFps + static_cast<float>(ei) * 7.0f;
            cmd.cullRadius  = 1.8f;
            cmd.maxDrawDist = kEntityCullDist;
            renderer.SubmitSkinnedActor(cmd);
        }
    }

    // 5) Jogador Local e Jogadores Remotos
    if (drawLocalPlayer) {
        SubmitCharacter(renderer, renderPlayer.position, renderPlayer.yaw, renderPlayer.activeClass,
                        playerAnim.GetState(), playerAnim.IsCasting(), playerAnim.GetCastProgress01(),
                        playerAnim.GetAnimTime(), isFirstPerson);
    }

    for (const auto& [id, rp] : remotePlayers) {
        if (rp.isHub != isHub) continue;
        const AnimState rAnim = (rp.animState < static_cast<uint8_t>(AnimState::Count))
            ? static_cast<AnimState>(rp.animState)
            : AnimState::Idle;
        SubmitCharacter(renderer, rp.position, rp.yaw, rp.activeClass, rAnim, false, 0.0f, time, false);
    }

    // 6) VFX Mágicos & Pings Táticos (UnlitVfxPass)
    if (!isHub) {
        for (const auto& ep : game.enemyProjectiles) {
            renderer.SubmitVfxOrb(engine::VfxOrbCmd{
                ep.position, ep.radius, ep.color, Color{ 255, 235, 235, 220 }, 0.45f
            });
        }
    }
    for (const auto& proj : magic.projectiles) {
        renderer.SubmitVfxOrb(engine::VfxOrbCmd{
            proj.position, proj.radius, proj.color, Color{ 255, 255, 255, 200 }, 0.50f
        });
    }
    for (const auto& wave : magic.shockwaves) {
        const float alpha = std::clamp(wave.lifetime / wave.maxLifetime, 0.0f, 1.0f);
        Color c = wave.color;
        c.a = static_cast<unsigned char>(220.0f * alpha);
        renderer.SubmitVfxWireCylinder(engine::VfxWireCylinderCmd{
            wave.center, wave.radius, wave.radius, 0.12f, 28, c
        });
    }
    for (const auto& pt : magic.particles) {
        const float t = std::clamp(pt.lifetime / pt.maxLifetime, 0.0f, 1.0f);
        Color c = pt.color;
        c.a = static_cast<unsigned char>(240.0f * t);
        renderer.SubmitVfxParticle(pt.position, pt.radius * t, c);
    }
    for (const auto& ping : pings) {
        if (ping.isHub != isHub) continue;
        const float a = std::clamp(ping.lifetime / 6.0f, 0.0f, 1.0f);
        const Color pc{ 95, 235, 255, static_cast<unsigned char>(210.0f * a) };
        renderer.SubmitVfxWireCylinder(engine::VfxWireCylinderCmd{
            ping.position, 0.45f, 0.12f, 5.5f, 12, pc
        });
        renderer.SubmitVfxParticle(Vector3Add(ping.position, Vector3{ 0.0f, 0.35f, 0.0f }), 0.24f, pc);
    }

    // Executa todos os passes 3D ordenados
    renderer.ExecuteScenePasses();
}
