#include "renderer.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

static std::string ResolveAssetPath(const char* relPath) {
    if (FileExists(relPath)) return relPath;

    const std::string parent2 = std::string("../../") + relPath;
    if (FileExists(parent2.c_str())) return parent2;

    const char* appDir = GetApplicationDirectory();
    if (appDir && appDir[0] != '\0') {
        const std::string inApp = std::string(appDir) + relPath;
        if (FileExists(inApp.c_str())) return inApp;

        const std::string appParent2 = std::string(appDir) + "../../" + relPath;
        if (FileExists(appParent2.c_str())) return appParent2;
    }
    return {};
}

// GLSL 330 embutido para não depender de caminho externo ao executar o binário.
static constexpr const char* kToonVertexShader = R"(
#version 330

in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;

out vec3 fragPosition;
out vec2 fragTexCoord;
out vec3 fragNormal;
out vec4 fragColor;

void main() {
    vec4 worldPos = matModel * vec4(vertexPosition, 1.0);
    fragPosition = worldPos.xyz;
    fragTexCoord = vertexTexCoord;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

// Cel-shading discreto: 3 faixas com transição suave (smoothstep),
// luz ambiente azulada e rim light bem sutil para leitura espacial.
static constexpr const char* kToonFragmentShader = R"(
#version 330

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 viewPos;
uniform vec3 lightDir;

out vec4 finalColor;

void main() {
    vec3 N = normalize(fragNormal);
    vec3 L = normalize(lightDir);
    vec3 V = normalize(viewPos - fragPosition);

    float ndl = dot(N, L) * 0.5 + 0.5; // Half-Lambert para sombras mais macias

    // Faixas discretas com transição suave (sem corte seco)
    float bandLow  = smoothstep(0.32, 0.44, ndl);
    float bandHigh = smoothstep(0.68, 0.80, ndl);
    float toon = mix(0.62, 0.84, bandLow);
    toon = mix(toon, 1.06, bandHigh);

    // Leve contraste entre sombra fria (céu) e luz quente (sol)
    vec3 coolShadow = vec3(0.88, 0.92, 1.00);
    vec3 warmLight  = vec3(1.03, 1.01, 0.96);
    vec3 lightTint  = mix(coolShadow, warmLight, bandLow);

    // Rim light discreto apenas nas bordas
    float rim = 1.0 - max(dot(N, V), 0.0);
    float rimFactor = smoothstep(0.68, 0.92, rim) * 0.14;

    vec4 texelColor = texture(texture0, fragTexCoord);
    vec3 baseColor = texelColor.rgb * fragColor.rgb * colDiffuse.rgb;
    vec3 color = baseColor * toon * lightTint + vec3(rimFactor);

    // Neblina atmosférica suave de distância para sensação de altura nas ilhas flutuantes
    float dist = length(viewPos - fragPosition);
    float fogFactor = smoothstep(55.0, 145.0, dist) * 0.65;
    vec3 fogColor = vec3(0.62, 0.78, 0.92);
    color = mix(color, fogColor, fogFactor);

    finalColor = vec4(color, texelColor.a * fragColor.a * colDiffuse.a);
}
)";

static const ModelAnimation* FindAnimByName(const ModelAnimation* anims, int count, const char* name) {
    if (!anims || count <= 0 || !name) return nullptr;
    for (int i = 0; i < count; ++i) {
        if (std::strcmp(anims[i].name, name) == 0) {
            return &anims[i];
        }
    }
    return nullptr;
}

bool Renderer::RemapAnimationToModel(const Model& model, const ModelAnimation& src, ModelAnimation& dst) {
    if (model.boneCount <= 0 || src.boneCount <= 0 || src.frameCount <= 0 || !model.bones || !src.bones || !src.framePoses) {
        return false;
    }

    dst = {};
    dst.boneCount = model.boneCount;
    dst.frameCount = src.frameCount;
    std::strncpy(dst.name, src.name, sizeof(dst.name) - 1);
    dst.bones = static_cast<BoneInfo*>(RL_CALLOC(dst.boneCount, sizeof(BoneInfo)));
    dst.framePoses = static_cast<Transform**>(RL_CALLOC(dst.frameCount, sizeof(Transform*)));

    std::vector<int> srcIndexForModelBone(model.boneCount, -1);
    for (int i = 0; i < model.boneCount; ++i) {
        dst.bones[i] = model.bones[i];
        for (int j = 0; j < src.boneCount; ++j) {
            if (std::strcmp(model.bones[i].name, src.bones[j].name) == 0) {
                srcIndexForModelBone[i] = j;
                break;
            }
        }
    }

    for (int f = 0; f < dst.frameCount; ++f) {
        dst.framePoses[f] = static_cast<Transform*>(RL_CALLOC(dst.boneCount, sizeof(Transform)));
        for (int i = 0; i < dst.boneCount; ++i) {
            int j = srcIndexForModelBone[i];
            if (j >= 0) {
                dst.framePoses[f][i] = src.framePoses[f][j];
            } else if (model.bindPose) {
                dst.framePoses[f][i] = model.bindPose[i];
            } else {
                dst.framePoses[f][i] = Transform{ { 0, 0, 0 }, QuaternionIdentity(), { 1, 1, 1 } };
            }
        }
    }

    return true;
}

void Renderer::UnloadRemappedAnimation(ModelAnimation& anim) {
    if (anim.framePoses) {
        for (int f = 0; f < anim.frameCount; ++f) {
            RL_FREE(anim.framePoses[f]);
        }
        RL_FREE(anim.framePoses);
        anim.framePoses = nullptr;
    }
    if (anim.bones) {
        RL_FREE(anim.bones);
        anim.bones = nullptr;
    }
    anim.boneCount = 0;
    anim.frameCount = 0;
}

void Renderer::LoadRigModel(RigKind kind, const char* modelPath,
                            const ModelAnimation* generalAnims, int generalCount,
                            const ModelAnimation* moveAnims, int moveCount,
                            const ModelAnimation* rangedAnims, int rangedCount) {
    const std::string resolved = ResolveAssetPath(modelPath);
    if (resolved.empty()) return;

    AnimatedRigModel& rig = playerRigs_[static_cast<size_t>(kind)];
    rig.model = LoadModel(resolved.c_str());
    rig.loaded = (rig.model.meshCount > 0);
    if (!rig.loaded) return;

    if (shaderReady_) {
        for (int i = 0; i < rig.model.materialCount; ++i) {
            rig.model.materials[i].shader = toonShader_;
        }
    }

    auto bindAnim = [&](AnimState state, const ModelAnimation* src) {
        if (!src) return;
        size_t idx = static_cast<size_t>(state);
        if (RemapAnimationToModel(rig.model, *src, rig.anims[idx])) {
            rig.hasAnim[idx] = true;
        }
    };

    const ModelAnimation* castAnim = FindAnimByName(rangedAnims, rangedCount, "Ranged_Magic_Shoot");
    if (!castAnim) castAnim = FindAnimByName(generalAnims, generalCount, "Throw");

    bindAnim(AnimState::Idle, FindAnimByName(generalAnims, generalCount, "Idle_A"));
    bindAnim(AnimState::Run,  FindAnimByName(moveAnims, moveCount, "Running_A"));
    bindAnim(AnimState::Jump, FindAnimByName(moveAnims, moveCount, "Jump_Idle"));
    bindAnim(AnimState::Cast, castAnim);
    bindAnim(AnimState::Walk, FindAnimByName(moveAnims, moveCount, "Walking_A"));
    bindAnim(AnimState::Hit,  FindAnimByName(generalAnims, generalCount, "Hit_A"));

    // Marca meshes ligados ao osso "head" (cabeça, chapéu, elmo, máscara) para ocultar em 1P local
    // e corrige meshes sem skinning (ex.: capacete/capuz/chapéu de esqueletos) para evitar crash no UpdateModelAnimation.
    rig.hideIn1P.assign(rig.model.meshCount, false);
    int headBoneIdx = -1;
    int chestBoneIdx = -1;
    rig.handSlotBoneIdx = -1;
    for (int b = 0; b < rig.model.boneCount; ++b) {
        if (std::strcmp(rig.model.bones[b].name, "head") == 0) {
            headBoneIdx = b;
        } else if (std::strcmp(rig.model.bones[b].name, "chest") == 0) {
            chestBoneIdx = b;
        } else if (std::strcmp(rig.model.bones[b].name, "handslot.r") == 0) {
            rig.handSlotBoneIdx = b;
        }
    }

    for (int m = 0; m < rig.model.meshCount; ++m) {
        Mesh& mesh = rig.model.meshes[m];
        if (mesh.vertexCount <= 0) continue;

        if (!mesh.boneIds || !mesh.boneWeights) {
            BoundingBox bb = GetMeshBoundingBox(mesh);
            unsigned char attachBone = 0;
            if (bb.min.y > 1.25f && headBoneIdx >= 0) {
                attachBone = static_cast<unsigned char>(headBoneIdx);
            } else if (chestBoneIdx >= 0) {
                attachBone = static_cast<unsigned char>(chestBoneIdx);
            }

            if (!mesh.boneIds) {
                mesh.boneIds = static_cast<unsigned char*>(RL_CALLOC(mesh.vertexCount * 4, sizeof(unsigned char)));
                for (int v = 0; v < mesh.vertexCount; ++v) {
                    mesh.boneIds[v * 4] = attachBone;
                }
            }
            if (!mesh.boneWeights) {
                mesh.boneWeights = static_cast<float*>(RL_CALLOC(mesh.vertexCount * 4, sizeof(float)));
                for (int v = 0; v < mesh.vertexCount; ++v) {
                    mesh.boneWeights[v * 4] = 1.0f;
                }
            }
            if (!mesh.animVertices && mesh.vertices) {
                mesh.animVertices = static_cast<float*>(RL_CALLOC(mesh.vertexCount * 3, sizeof(float)));
                std::memcpy(mesh.animVertices, mesh.vertices, mesh.vertexCount * 3 * sizeof(float));
            }
            if (!mesh.animNormals && mesh.normals) {
                mesh.animNormals = static_cast<float*>(RL_CALLOC(mesh.vertexCount * 3, sizeof(float)));
                std::memcpy(mesh.animNormals, mesh.normals, mesh.vertexCount * 3 * sizeof(float));
            }
            if (!mesh.boneMatrices && rig.model.boneCount > 0) {
                mesh.boneMatrices = static_cast<Matrix*>(RL_CALLOC(rig.model.boneCount, sizeof(Matrix)));
                for (int b = 0; b < rig.model.boneCount; ++b) {
                    mesh.boneMatrices[b] = MatrixIdentity();
                }
            }
        }
    }
    if (headBoneIdx >= 0) {
        for (int m = 0; m < rig.model.meshCount; ++m) {
            const Mesh& mesh = rig.model.meshes[m];
            if (!mesh.boneIds || mesh.vertexCount <= 0) continue;
            int headVerts = 0;
            for (int v = 0; v < mesh.vertexCount; ++v) {
                if (mesh.boneIds[v * 4] == headBoneIdx) {
                    ++headVerts;
                }
            }
            if (headVerts * 2 >= mesh.vertexCount) {
                rig.hideIn1P[m] = true;
            }
        }
    }
}

void Renderer::Init() {
    toonShader_ = LoadShaderFromMemory(kToonVertexShader, kToonFragmentShader);
    if (toonShader_.id > 0) {
        viewPosLoc_ = GetShaderLocation(toonShader_, "viewPos");
        lightDirLoc_ = GetShaderLocation(toonShader_, "lightDir");

        Vector3 lightDir = Vector3Normalize(Vector3{ 0.55f, 0.85f, 0.45f });
        float lightValues[3] = { lightDir.x, lightDir.y, lightDir.z };
        SetShaderValue(toonShader_, lightDirLoc_, lightValues, SHADER_UNIFORM_VEC3);
        shaderReady_ = true;
    }

    // Paleta Atlas procedural 128x128 (4x4 blocos de cor/textura estilizada, ultra leve)
    Image img = GenImageColor(128, 128, Color{ 216, 224, 232, 255 });
    const Color swatches[4][4] = {
        { { 216, 224, 232, 255 }, { 196, 206, 218, 255 }, { 148, 166, 188, 255 }, { 118, 134, 156, 255 } },
        { { 132, 178, 152, 255 }, { 110, 158, 130, 255 }, { 204, 222, 212, 255 }, { 226, 216, 206, 255 } },
        { { 232, 178,  72, 255 }, { 252, 200,  58, 255 }, { 188, 124,  48, 255 }, {  82, 200, 230, 255 } },
        { { 218,  92,  54, 255 }, { 122,  74, 206, 255 }, { 182,  62,  74, 255 }, { 235, 148,  48, 255 } },
    };
    for (int ry = 0; ry < 4; ++ry) {
        for (int rx = 0; rx < 4; ++rx) {
            Color c = swatches[ry][rx];
            ImageDrawRectangle(&img, rx * 32, ry * 32, 32, 32, c);
            // Leve borda interna para dar sensação de bloco pintado à mão
            Color edge{ static_cast<unsigned char>(c.r * 0.92f), static_cast<unsigned char>(c.g * 0.92f), static_cast<unsigned char>(c.b * 0.92f), 255 };
            ImageDrawRectangleLines(&img, Rectangle{ static_cast<float>(rx * 32), static_cast<float>(ry * 32), 32.0f, 32.0f }, 1, edge);
        }
    }
    atlasTexture_ = LoadTextureFromImage(img);
    UnloadImage(img);
    atlasReady_ = (atlasTexture_.id > 0);

    // Carrega animações compartilhadas do Rig_Medium (KayKit Adventurers)
    int generalAnimCount = 0;
    const std::string generalPath = ResolveAssetPath("assets/animations/Rig_Medium_General.glb");
    ModelAnimation* generalAnims = !generalPath.empty()
        ? LoadModelAnimations(generalPath.c_str(), &generalAnimCount)
        : nullptr;
    int moveAnimCount = 0;
    const std::string movePath = ResolveAssetPath("assets/animations/Rig_Medium_MovementBasic.glb");
    ModelAnimation* moveAnims = !movePath.empty()
        ? LoadModelAnimations(movePath.c_str(), &moveAnimCount)
        : nullptr;
    int rangedAnimCount = 0;
    const std::string rangedPath = ResolveAssetPath("assets/animations/Rig_Medium_CombatRanged.glb");
    ModelAnimation* rangedAnims = !rangedPath.empty()
        ? LoadModelAnimations(rangedPath.c_str(), &rangedAnimCount)
        : nullptr;

    LoadRigModel(RigKind::Mage,            "assets/models/mage.glb",             generalAnims, generalAnimCount, moveAnims, moveAnimCount, rangedAnims, rangedAnimCount);
    LoadRigModel(RigKind::Knight,          "assets/models/knight.glb",           generalAnims, generalAnimCount, moveAnims, moveAnimCount, rangedAnims, rangedAnimCount);
    LoadRigModel(RigKind::Rogue,           "assets/models/rogue.glb",            generalAnims, generalAnimCount, moveAnims, moveAnimCount, rangedAnims, rangedAnimCount);
    LoadRigModel(RigKind::Ranger,          "assets/models/ranger.glb",           generalAnims, generalAnimCount, moveAnims, moveAnimCount, rangedAnims, rangedAnimCount);
    LoadRigModel(RigKind::SkeletonWarrior, "assets/models/skeleton_warrior.glb", generalAnims, generalAnimCount, moveAnims, moveAnimCount, rangedAnims, rangedAnimCount);
    LoadRigModel(RigKind::SkeletonRogue,   "assets/models/skeleton_rogue.glb",   generalAnims, generalAnimCount, moveAnims, moveAnimCount, rangedAnims, rangedAnimCount);
    LoadRigModel(RigKind::SkeletonMage,    "assets/models/skeleton_mage.glb",    generalAnims, generalAnimCount, moveAnims, moveAnimCount, rangedAnims, rangedAnimCount);

    // Armas / focos mágicos das classes
    LoadWeaponModel(WeaponKind::Staff,  "assets/weapons/staff.gltf");
    LoadWeaponModel(WeaponKind::Sword,  "assets/weapons/sword_1handed.gltf");
    LoadWeaponModel(WeaponKind::Dagger, "assets/weapons/dagger.gltf");
    LoadWeaponModel(WeaponKind::Wand,   "assets/weapons/wand.gltf");

    // Props 3D de Dungeon e Natureza (cofres, pilares, colunas, mesas, árvores, pedras, arbustos)
    LoadPropModel(PropKind::Chest,        "assets/props/chest.gltf");
    LoadPropModel(PropKind::ChestGold,    "assets/props/chest_gold.gltf");
    LoadPropModel(PropKind::Pillar,       "assets/props/pillar_decorated.gltf");
    LoadPropModel(PropKind::Column,       "assets/props/column.gltf");
    LoadPropModel(PropKind::TableForge,   "assets/props/table_medium_decorated_A.gltf");
    LoadPropModel(PropKind::TableAlchemy, "assets/props/table_small_decorated_A.gltf");
    LoadPropModel(PropKind::Barrel,       "assets/props/barrel_large_decorated.gltf");
    LoadPropModel(PropKind::Crates,       "assets/props/crates_stacked.gltf");
    LoadPropModel(PropKind::Banner,       "assets/props/banner_blue.gltf");
    LoadPropModel(PropKind::Torch,        "assets/props/torch_lit.gltf");
    LoadPropModel(PropKind::Tree1,        "assets/props/Tree_1_A_Color1.gltf");
    LoadPropModel(PropKind::Tree2,        "assets/props/Tree_2_A_Color1.gltf");
    LoadPropModel(PropKind::Rock1,        "assets/props/Rock_1_A_Color1.gltf");
    LoadPropModel(PropKind::Rock2,        "assets/props/Rock_2_A_Color1.gltf");
    LoadPropModel(PropKind::Bush,         "assets/props/Bush_1_A_Color1.gltf");

    // Fallback: se o usuário colocar um assets/player.glb avulso
    if (!playerRigs_[static_cast<size_t>(RigKind::Mage)].loaded) {
        LoadRigModel(RigKind::Mage, "assets/player.glb", generalAnims, generalAnimCount, moveAnims, moveAnimCount, rangedAnims, rangedAnimCount);
    }

    if (generalAnims) UnloadModelAnimations(generalAnims, generalAnimCount);
    if (moveAnims) UnloadModelAnimations(moveAnims, moveAnimCount);
    if (rangedAnims) UnloadModelAnimations(rangedAnims, rangedAnimCount);
}

void Renderer::LoadWeaponModel(WeaponKind kind, const char* modelPath) {
    const std::string resolved = ResolveAssetPath(modelPath);
    if (resolved.empty()) return;
    size_t idx = static_cast<size_t>(kind);
    weaponModels_[idx] = LoadModel(resolved.c_str());
    weaponLoaded_[idx] = (weaponModels_[idx].meshCount > 0);
    if (weaponLoaded_[idx] && shaderReady_) {
        for (int i = 0; i < weaponModels_[idx].materialCount; ++i) {
            weaponModels_[idx].materials[i].shader = toonShader_;
        }
    }
}

void Renderer::LoadPropModel(PropKind kind, const char* modelPath) {
    const std::string resolved = ResolveAssetPath(modelPath);
    if (resolved.empty()) return;
    size_t idx = static_cast<size_t>(kind);
    propModels_[idx] = LoadModel(resolved.c_str());
    propLoaded_[idx] = (propModels_[idx].meshCount > 0);
    if (propLoaded_[idx] && shaderReady_) {
        for (int i = 0; i < propModels_[idx].materialCount; ++i) {
            propModels_[idx].materials[i].shader = toonShader_;
        }
    }
}

void Renderer::Shutdown() {
    for (size_t i = 0; i < static_cast<size_t>(PropKind::Count); ++i) {
        if (propLoaded_[i]) {
            UnloadModel(propModels_[i]);
            propLoaded_[i] = false;
        }
    }
    for (size_t i = 0; i < static_cast<size_t>(WeaponKind::Count); ++i) {
        if (weaponLoaded_[i]) {
            UnloadModel(weaponModels_[i]);
            weaponLoaded_[i] = false;
        }
    }
    for (auto& rig : playerRigs_) {
        for (size_t i = 0; i < static_cast<size_t>(AnimState::Count); ++i) {
            if (rig.hasAnim[i]) {
                UnloadRemappedAnimation(rig.anims[i]);
                rig.hasAnim[i] = false;
            }
        }
        if (rig.loaded) {
            UnloadModel(rig.model);
            rig.loaded = false;
        }
    }
    if (atlasReady_) {
        UnloadTexture(atlasTexture_);
        atlasReady_ = false;
    }
    if (shaderReady_) {
        UnloadShader(toonShader_);
        shaderReady_ = false;
    }
}

void Renderer::DrawScene(const World& world, const Player& player, const MagicSystem& magic, const ExtractionState& game,
                         const Camera3D& camera, bool drawPlayerModel,
                         const std::unordered_map<uint32_t, RemotePlayer>* remotePlayers, bool isHub,
                         bool isFirstPerson) {
    if (shaderReady_) {
        float viewValues[3] = { camera.position.x, camera.position.y, camera.position.z };
        SetShaderValue(toonShader_, viewPosLoc_, viewValues, SHADER_UNIFORM_VEC3);
        BeginShaderMode(toonShader_);
    }

    const float time = static_cast<float>(GetTime());
    constexpr float kBlockCullDist = 135.0f;
    constexpr float kEntityCullDist = 95.0f;

    for (const auto& block : world.blocks) {
        float maxExtent = std::max(block.size.x, block.size.z) * 0.5f;
        if (Vector3Distance(block.center, camera.position) > kBlockCullDist + maxExtent) continue;
        if (block.kind == BlockKind::Portal) {
            DrawCylinder(block.center, block.size.x * 0.5f, block.size.x * 0.5f, block.size.y, 24, block.color);
            // Arco de pedra do portal (colunas 3D KayKit com fallback procedural)
            float archX = block.size.x * 0.54f;
            if (propLoaded_[static_cast<size_t>(PropKind::Column)]) {
                const Model& col = propModels_[static_cast<size_t>(PropKind::Column)];
                DrawModelEx(col, Vector3{ block.center.x - archX, block.center.y, block.center.z },
                            Vector3{ 0.0f, 1.0f, 0.0f }, 0.0f, Vector3{ 0.85f, 0.95f, 0.85f }, WHITE);
                DrawModelEx(col, Vector3{ block.center.x + archX, block.center.y, block.center.z },
                            Vector3{ 0.0f, 1.0f, 0.0f }, 0.0f, Vector3{ 0.85f, 0.95f, 0.85f }, WHITE);
            } else {
                DrawCube(Vector3{ block.center.x - archX, block.center.y + 1.8f, block.center.z }, 0.55f, 3.6f, 0.55f, Color{ 125, 140, 162, 255 });
                DrawCube(Vector3{ block.center.x + archX, block.center.y + 1.8f, block.center.z }, 0.55f, 3.6f, 0.55f, Color{ 125, 140, 162, 255 });
            }
            DrawCube(Vector3{ block.center.x, block.center.y + 3.65f, block.center.z }, block.size.x + 1.2f, 0.50f, 0.65f, Color{ 148, 164, 186, 255 });
            if (propLoaded_[static_cast<size_t>(PropKind::Torch)]) {
                const Model& torch = propModels_[static_cast<size_t>(PropKind::Torch)];
                DrawModelEx(torch, Vector3{ block.center.x - archX, block.center.y + 2.35f, block.center.z + 0.55f },
                            Vector3{ 0, 1, 0 }, 0.0f, Vector3{ 0.9f, 0.9f, 0.9f }, WHITE);
                DrawModelEx(torch, Vector3{ block.center.x + archX, block.center.y + 2.35f, block.center.z + 0.55f },
                            Vector3{ 0, 1, 0 }, 0.0f, Vector3{ 0.9f, 0.9f, 0.9f }, WHITE);
            }
        } else if (block.kind == BlockKind::Solid && block.size.y >= 3.0f &&
                   block.size.x <= 2.8f && block.size.z <= 2.8f &&
                   propLoaded_[static_cast<size_t>(PropKind::Pillar)]) {
            // Pilares 3D KayKit escalados para o tamanho do colisor
            const Model& pil = propModels_[static_cast<size_t>(PropKind::Pillar)];
            float baseY = block.center.y - block.size.y * 0.5f;
            Vector3 sc{ block.size.x * 0.55f, block.size.y * 0.25f, block.size.z * 0.55f };
            DrawModelEx(pil, Vector3{ block.center.x, baseY, block.center.z },
                        Vector3{ 0.0f, 1.0f, 0.0f }, 0.0f, sc, WHITE);
        } else if (block.kind == BlockKind::Vault) {
            // Não desenha cubo amarelo placeholder (já renderizamos o baú 3D KayKit no local)
            continue;
        } else if (isHub && block.kind == BlockKind::Solid && block.size.y < 2.2f &&
                   (std::fabs(block.center.x) > 4.5f && std::fabs(block.center.x) < 7.5f)) {
            // Estações do Hub (Forja, Alquimia, Boneco) usam modelos 3D em vez de cubos coloridos
            continue;
        } else {
            DrawCubeV(block.center, block.size, block.color);
            // Base rochosa cônica embaixo de cada ilha principal (elimina visual de placa flutuante lisa!)
            if (block.kind == BlockKind::Floor && block.size.x >= 18.0f && block.size.y >= 0.8f) {
                float rad = std::min(block.size.x, block.size.z) * 0.54f;
                float coneH = rad * 0.65f;
                DrawCylinder(Vector3{ block.center.x, block.center.y - block.size.y * 0.5f - coneH, block.center.z },
                             rad, rad * 0.16f, coneH, 8, Color{ 102, 94, 86, 255 });
            }
            if (block.kind == BlockKind::Solid && block.size.y >= 3.0f) {
                // Capitel no topo de paredes/pilares largos
                DrawCube(Vector3{ block.center.x, block.center.y + block.size.y * 0.5f + 0.18f, block.center.z },
                         block.size.x + 0.35f, 0.35f, block.size.z + 0.35f, Color{ 178, 192, 210, 255 });
            }
        }
    }

    // Decoração 3D do Esconderijo (Hub) baseada na arte conceitual oficial
    if (isHub) {
        // Base rochosa cônica embaixo da ilha flutuante (dá silhueta orgânica de ilha no céu!)
        DrawCylinder(Vector3{ 0.0f, -6.5f, 0.0f }, 12.8f, 2.4f, 6.0f, 9, Color{ 102, 92, 84, 255 });
        DrawCylinder(Vector3{ -16.2f, -3.6f, 10.2f }, 2.7f, 0.6f, 3.0f, 7, Color{ 98, 88, 80, 255 });
        DrawCylinder(Vector3{  16.2f, -3.6f, 10.2f }, 2.7f, 0.6f, 3.0f, 7, Color{ 98, 88, 80, 255 });

        // Estação Oeste: Cofre Permanente + baú secundário + caixas + barris
        if (propLoaded_[static_cast<size_t>(PropKind::ChestGold)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::ChestGold)],
                        Vector3{ -6.0f, 0.12f, -3.0f }, Vector3{ 0, 1, 0 }, 35.0f, Vector3{ 1.18f, 1.18f, 1.18f }, WHITE);
        }
        if (propLoaded_[static_cast<size_t>(PropKind::Chest)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Chest)],
                        Vector3{ -8.2f, 0.12f, -1.4f }, Vector3{ 0, 1, 0 }, 70.0f, Vector3{ 0.85f, 0.85f, 0.85f }, WHITE);
        }
        if (propLoaded_[static_cast<size_t>(PropKind::Crates)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Crates)],
                        Vector3{ -8.6f, 0.12f, -4.5f }, Vector3{ 0, 1, 0 }, 15.0f, Vector3{ 0.90f, 0.90f, 0.90f }, WHITE);
        }
        if (propLoaded_[static_cast<size_t>(PropKind::Barrel)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Barrel)],
                        Vector3{ -7.8f, 0.12f, -5.2f }, Vector3{ 0, 1, 0 }, 20.0f, Vector3{ 0.90f, 0.90f, 0.90f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Barrel)],
                        Vector3{  8.6f, 0.15f, -4.6f }, Vector3{ 0, 1, 0 }, -15.0f, Vector3{ 0.90f, 0.90f, 0.90f }, WHITE);
        }

        // Estação Leste: Forja Arcana + Cristais roxos brilhantes
        if (propLoaded_[static_cast<size_t>(PropKind::TableForge)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::TableForge)],
                        Vector3{ 6.0f, 0.16f, -3.0f }, Vector3{ 0, 1, 0 }, 180.0f, Vector3{ 1.0f, 1.0f, 1.0f }, WHITE);
        }
        DrawCylinder(Vector3{ 9.2f, 0.2f, -1.6f }, 0.42f, 0.05f, 1.65f, 6, Color{ 195, 95, 255, 255 });
        DrawCylinder(Vector3{ 8.7f, 0.2f, -1.1f }, 0.28f, 0.04f, 1.15f, 6, Color{ 215, 130, 255, 255 });
        DrawCylinder(Vector3{ 4.9f, 0.2f, -4.8f }, 0.34f, 0.04f, 1.35f, 6, Color{ 185, 85, 245, 255 });

        // Estação Sul-Oeste: Alquimia + frascos verdes
        if (propLoaded_[static_cast<size_t>(PropKind::TableAlchemy)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::TableAlchemy)],
                        Vector3{ -6.0f, 0.0f, 4.5f }, Vector3{ 0, 1, 0 }, 90.0f, Vector3{ 1.08f, 1.08f, 1.08f }, WHITE);
        }
        DrawSphere(Vector3{ -5.8f, 1.12f, 4.3f }, 0.14f, Color{ 90, 245, 130, 255 });
        DrawSphere(Vector3{ -6.2f, 1.10f, 4.7f }, 0.11f, Color{ 110, 225, 255, 255 });

        // Estação Sul-Leste: Boneco de Treino 3D
        if (playerRigs_[static_cast<size_t>(RigKind::SkeletonWarrior)].loaded) {
            DrawModelEx(playerRigs_[static_cast<size_t>(RigKind::SkeletonWarrior)].model,
                        Vector3{ 6.0f, 0.0f, 4.5f }, Vector3{ 0, 1, 0 }, -135.0f, Vector3{ 0.90f, 0.90f, 0.90f }, Color{ 235, 190, 145, 255 });
        }

        // Estandartes azuis ladeando o Terraço Norte do Portal
        if (propLoaded_[static_cast<size_t>(PropKind::Banner)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Banner)],
                        Vector3{ -4.2f, 1.2f, -10.2f }, Vector3{ 0, 1, 0 }, 0.0f, Vector3{ 0.95f, 0.95f, 0.95f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Banner)],
                        Vector3{  4.2f, 1.2f, -10.2f }, Vector3{ 0, 1, 0 }, 0.0f, Vector3{ 0.95f, 0.95f, 0.95f }, WHITE);
        }

        // Pinheiros e rochas na borda da ilha + nas 2 ilhotas satélites SW/SE
        if (propLoaded_[static_cast<size_t>(PropKind::Tree1)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Tree1)], Vector3{ -9.8f, 0.0f, -8.5f }, Vector3{ 0, 1, 0 }, 25.0f, Vector3{ 1.15f, 1.15f, 1.15f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Tree1)], Vector3{  9.8f, 0.0f, -8.2f }, Vector3{ 0, 1, 0 }, 110.0f, Vector3{ 1.10f, 1.10f, 1.10f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Tree1)], Vector3{ -16.8f, 0.0f, 10.6f }, Vector3{ 0, 1, 0 }, 40.0f, Vector3{ 0.95f, 0.95f, 0.95f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Tree1)], Vector3{  16.8f, 0.0f, 10.6f }, Vector3{ 0, 1, 0 }, -35.0f, Vector3{ 0.95f, 0.95f, 0.95f }, WHITE);
        }
        if (propLoaded_[static_cast<size_t>(PropKind::Tree2)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Tree2)], Vector3{ -10.6f, 0.0f, -6.2f }, Vector3{ 0, 1, 0 }, 60.0f, Vector3{ 1.0f, 1.0f, 1.0f }, WHITE);
        }
        if (propLoaded_[static_cast<size_t>(PropKind::Rock1)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Rock1)], Vector3{ -5.6f, 1.2f, -11.2f }, Vector3{ 0, 1, 0 }, 15.0f, Vector3{ 1.15f, 1.15f, 1.15f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Rock1)], Vector3{  5.6f, 1.2f, -11.2f }, Vector3{ 0, 1, 0 }, 85.0f, Vector3{ 1.10f, 1.10f, 1.10f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Rock1)], Vector3{ -9.5f, 0.0f,   8.8f }, Vector3{ 0, 1, 0 }, 45.0f, Vector3{ 1.10f, 1.10f, 1.10f }, WHITE);
        }
        if (propLoaded_[static_cast<size_t>(PropKind::Bush)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Bush)], Vector3{ -3.4f, 0.0f, -6.4f }, Vector3{ 0, 1, 0 }, 0.0f, Vector3{ 1.0f, 1.0f, 1.0f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Bush)], Vector3{  3.4f, 0.0f, -6.4f }, Vector3{ 0, 1, 0 }, 45.0f, Vector3{ 1.0f, 1.0f, 1.0f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Bush)], Vector3{  8.6f, 0.0f,  7.6f }, Vector3{ 0, 1, 0 }, 20.0f, Vector3{ 1.1f, 1.1f, 1.1f }, WHITE);
        }
    } else {
        // Natureza nas bordas da ilha principal durante contratos
        if (propLoaded_[static_cast<size_t>(PropKind::Tree1)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Tree1)], Vector3{ -15.5f, 0.0f, -14.0f }, Vector3{ 0, 1, 0 }, 20.0f, Vector3{ 1.15f, 1.15f, 1.15f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Tree1)], Vector3{  15.5f, 0.0f, -13.5f }, Vector3{ 0, 1, 0 }, 140.0f, Vector3{ 1.05f, 1.05f, 1.05f }, WHITE);
        }
        if (propLoaded_[static_cast<size_t>(PropKind::Tree2)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Tree2)], Vector3{ -14.8f, 0.0f,  13.2f }, Vector3{ 0, 1, 0 }, 75.0f, Vector3{ 1.05f, 1.05f, 1.05f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Tree2)], Vector3{  14.8f, 0.0f,  12.8f }, Vector3{ 0, 1, 0 }, -55.0f, Vector3{ 1.1f, 1.1f, 1.1f }, WHITE);
        }
        if (propLoaded_[static_cast<size_t>(PropKind::Rock2)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Rock2)], Vector3{ -13.5f, 0.0f, -12.0f }, Vector3{ 0, 1, 0 }, 30.0f, Vector3{ 1.1f, 1.1f, 1.1f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Rock2)], Vector3{  13.8f, 0.0f,  10.5f }, Vector3{ 0, 1, 0 }, 110.0f, Vector3{ 1.0f, 1.0f, 1.0f }, WHITE);
        }
        if (propLoaded_[static_cast<size_t>(PropKind::Bush)]) {
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Bush)], Vector3{ -13.2f, 0.0f,  11.8f }, Vector3{ 0, 1, 0 }, 15.0f, Vector3{ 1.15f, 1.15f, 1.15f }, WHITE);
            DrawModelEx(propModels_[static_cast<size_t>(PropKind::Bush)], Vector3{  13.5f, 0.0f, -11.5f }, Vector3{ 0, 1, 0 }, 95.0f, Vector3{ 1.1f, 1.1f, 1.1f }, WHITE);
        }
    }

    // Cofres 3D KayKit com animação de abertura (bounce + brilho) e Distance Culling
    for (const auto& v : game.vaults) {
        if (Vector3Distance(v.position, camera.position) > kEntityCullDist) continue;
        PropKind ck = v.isMain ? PropKind::ChestGold : PropKind::Chest;
        if (propLoaded_[static_cast<size_t>(ck)]) {
            float baseSc = v.isMain ? 1.15f : 0.82f;
            float scX = baseSc, scY = baseSc, scZ = baseSc;
            if (!v.opened && v.openProgress > 0.0f) {
                float pulse = std::sin(time * 28.0f) * 0.06f * v.openProgress;
                scX += pulse;
                scY += 0.14f * v.openProgress - pulse;
                scZ += pulse;
            } else if (v.opened) {
                scY *= 0.92f;
            }
            Color tint = v.opened ? Color{ 145, 150, 162, 255 } : WHITE;
            Vector3 cPos{ v.position.x, v.position.y - 0.35f, v.position.z };
            DrawModelEx(propModels_[static_cast<size_t>(ck)], cPos,
                        Vector3{ 0.0f, 1.0f, 0.0f }, 0.0f, Vector3{ scX, scY, scZ }, tint);
            if (!v.opened) {
                float glowH = 0.25f + std::sin(time * 3.0f) * 0.08f;
                DrawCylinderWires(Vector3{ cPos.x, cPos.y + 0.05f, cPos.z },
                                  baseSc * 0.95f, baseSc * 0.95f, glowH, 16,
                                  v.isMain ? Color{ 255, 215, 75, 180 } : Color{ 165, 225, 255, 130 });
            }
            continue;
        }
        float s = v.isMain ? 1.45f : 0.95f;
        Color bodyC = v.opened ? Color{ 92, 95, 102, 255 } : Color{ 138, 86, 42, 255 };
        Color trimC = v.opened ? Color{ 125, 128, 134, 255 } : (v.isMain ? Color{ 252, 200, 58, 255 } : Color{ 238, 178, 72, 255 });
        DrawCube(v.position, s, s * 0.58f, s * 0.78f, bodyC);
        float lidOffset = v.opened ? (s * 0.46f) : (s * 0.34f);
        DrawCube(Vector3Add(v.position, Vector3{ 0.0f, lidOffset, 0.0f }), s * 1.04f, s * 0.28f, s * 0.82f, trimC);
        DrawCube(Vector3Add(v.position, Vector3{ 0.0f, 0.05f, s * 0.41f }), s * 0.22f, s * 0.24f, 0.12f, GOLD);
    }

    // Guardas / Esqueletos 3D animados (Sentry, Scout, Brute) com fallback procedural e Distance Culling
    for (size_t ei = 0; ei < game.enemies.size(); ++ei) {
        const auto& e = game.enemies[ei];
        if (!e.alive) continue;
        if (Vector3Distance(e.position, camera.position) > kEntityCullDist) continue;

        RigKind eRigKind = RigKind::SkeletonWarrior;
        float eScale = 0.85f;
        Color eTint = WHITE;
        if (e.kind == EnemyKind::Scout) {
            eRigKind = RigKind::SkeletonRogue;
            eScale = 0.72f;
        } else if (e.kind == EnemyKind::Brute) {
            eRigKind = RigKind::SkeletonMage;
            eScale = 1.22f;
            eTint = Color{ 215, 170, 255, 255 };
        } else if (e.kind == EnemyKind::Boss) {
            eRigKind = RigKind::SkeletonMage;
            eScale = 1.65f;
            eTint = Color{ 255, 215, 115, 255 };
        }
        if (e.hitFlashTimer > 0.0f) {
            eTint = Color{ 255, 130, 130, 255 };
        }

        AnimatedRigModel& eRig = playerRigs_[static_cast<size_t>(eRigKind)];
        if (eRig.loaded) {
            AnimState eAnim = (e.hitFlashTimer > 0.0f) ? AnimState::Hit
                            : (e.kind == EnemyKind::Scout) ? AnimState::Run
                            : AnimState::Walk;
            size_t aIdx = static_cast<size_t>(eAnim);
            if (!eRig.hasAnim[aIdx]) aIdx = static_cast<size_t>(AnimState::Idle);
            if (eRig.hasAnim[aIdx]) {
                const ModelAnimation& anim = eRig.anims[aIdx];
                float phase = time * (e.kind == EnemyKind::Brute ? 20.0f : 28.0f) + static_cast<float>(ei) * 7.0f;
                int frame = static_cast<int>(phase) % anim.frameCount;
                UpdateModelAnimation(eRig.model, anim, frame);
            }

            Vector3 lookTarget = (Vector3Distance(e.position, player.position) < 22.0f)
                ? player.position
                : (e.goingToB ? e.patrolB : e.patrolA);
            float dx = lookTarget.x - e.position.x;
            float dz = lookTarget.z - e.position.z;
            float rotDeg = std::atan2(dx, dz) * RAD2DEG;
            DrawModelEx(eRig.model, e.position, Vector3{ 0.0f, 1.0f, 0.0f }, rotDeg,
                        Vector3{ eScale, eScale, eScale }, eTint);
            continue;
        }

        Color baseBody = { 182, 62, 74, 255 };
        Color baseHead = { 95, 38, 48, 255 };
        float bodyW = 0.9f, bodyH = 1.35f, bodyD = 0.7f;
        float headR = 0.34f;
        if (e.kind == EnemyKind::Scout) {
            baseBody = { 235, 148, 48, 255 };
            baseHead = { 125, 70, 22, 255 };
            bodyW = 0.62f; bodyH = 0.98f; bodyD = 0.52f;
            headR = 0.24f;
        } else if (e.kind == EnemyKind::Brute) {
            baseBody = { 118, 42, 108, 255 };
            baseHead = { 62, 24, 58, 255 };
            bodyW = 1.48f; bodyH = 1.98f; bodyD = 1.18f;
            headR = 0.48f;
        }

        Color bodyColor = (e.hitFlashTimer > 0.0f) ? WHITE : baseBody;
        Color headColor = (e.hitFlashTimer > 0.0f) ? WHITE : baseHead;
        Vector3 bodyCenter = Vector3Add(e.position, Vector3{ 0.0f, bodyH * 0.5f + 0.1f, 0.0f });
        DrawCube(bodyCenter, bodyW, bodyH, bodyD, bodyColor);
        Vector3 headPos = Vector3Add(e.position, Vector3{ 0.0f, bodyH + headR * 0.95f + 0.1f, 0.0f });
        DrawSphere(headPos, headR, headColor);

        // Detalhes por arquétipo
        if (e.kind == EnemyKind::Sentry) {
            // Escudo lateral e visor brilhante
            DrawCube(Vector3Add(bodyCenter, Vector3{ bodyW * 0.62f, 0.05f, 0.18f }), 0.18f, 0.95f, 0.68f, Color{ 152, 165, 182, 255 });
            DrawCube(Vector3Add(headPos, Vector3{ 0.0f, 0.0f, headR * 0.85f }), 0.36f, 0.12f, 0.10f, Color{ 255, 110, 110, 255 });
        } else if (e.kind == EnemyKind::Scout) {
            // Aletas/asas laterais ágeis
            DrawCube(Vector3Add(bodyCenter, Vector3{ -bodyW * 0.72f, 0.18f, -0.15f }), 0.38f, 0.18f, 0.52f, Color{ 255, 198, 95, 255 });
            DrawCube(Vector3Add(bodyCenter, Vector3{  bodyW * 0.72f, 0.18f, -0.15f }), 0.38f, 0.18f, 0.52f, Color{ 255, 198, 95, 255 });
        } else if (e.kind == EnemyKind::Brute) {
            // Ombreiras largas e núcleo brilhante no peito
            DrawCube(Vector3Add(bodyCenter, Vector3{ -bodyW * 0.62f, bodyH * 0.32f, 0.0f }), 0.55f, 0.55f, 0.95f, Color{ 82, 32, 78, 255 });
            DrawCube(Vector3Add(bodyCenter, Vector3{  bodyW * 0.62f, bodyH * 0.32f, 0.0f }), 0.55f, 0.55f, 0.95f, Color{ 82, 32, 78, 255 });
            DrawSphere(Vector3Add(bodyCenter, Vector3{ 0.0f, 0.18f, bodyD * 0.52f }), 0.28f, Color{ 245, 95, 255, 255 });
        }
    }

    // Atualiza estado de animação do jogador local
    const float dt = GetFrameTime();
    const bool primaryTriggered = (magic.primaryCooldown > prevPrimaryCd_ + 0.05f);
    const bool utilityTriggered = (magic.utility1Cooldown > prevUtility1Cd_ + 0.05f) ||
                                  (magic.utility2Cooldown > prevUtility2Cd_ + 0.05f);
    if (primaryTriggered || utilityTriggered) {
        float targetDur = primaryTriggered
            ? std::clamp(magic.primaryMaxCooldown, 0.22f, 0.55f)
            : 0.42f;
        castAnimDuration_ = targetDur;
        castAnimTimer_ = targetDur;
        localAnimState_ = AnimState::Cast;
        localAnimTime_ = 0.0f;
    }
    prevPrimaryCd_ = magic.primaryCooldown;
    prevUtility1Cd_ = magic.utility1Cooldown;
    prevUtility2Cd_ = magic.utility2Cooldown;
    if (castAnimTimer_ > 0.0f) {
        castAnimTimer_ = std::max(0.0f, castAnimTimer_ - dt);
    }

    float horizSpeed = std::sqrt(player.velocity.x * player.velocity.x + player.velocity.z * player.velocity.z);
    AnimState desiredAnim = AnimState::Idle;
    if (castAnimTimer_ > 0.0f) {
        desiredAnim = AnimState::Cast;
    } else if (!player.grounded) {
        desiredAnim = AnimState::Jump;
    } else if (horizSpeed > 5.4f) {
        desiredAnim = AnimState::Run;
    } else if (horizSpeed > 0.35f) {
        desiredAnim = AnimState::Walk;
    }

    if (desiredAnim != localAnimState_) {
        localAnimState_ = desiredAnim;
        localAnimTime_ = 0.0f;
    } else if (localAnimState_ != AnimState::Cast) {
        float speedMult = (localAnimState_ == AnimState::Run) ? (0.85f + horizSpeed * 0.06f) : 1.0f;
        localAnimTime_ += dt * speedMult;
    }

    auto drawStylizedCharacter = [&](const Vector3& pos, float yaw, ClassType cls, bool isRemote, AnimState animState, float animTime) {
        Color robeColor{ 218, 92, 54, 255 };
        Color accentColor{ 255, 165, 65, 255 };
        Color modelTint = WHITE;
        RigKind rigKind = RigKind::Mage;
        WeaponKind weaponKind = WeaponKind::Staff;
        switch (cls) {
            case ClassType::FireMage:
                robeColor = { 218, 92, 54, 255 }; accentColor = { 255, 165, 65, 255 };
                rigKind = RigKind::Mage; weaponKind = WeaponKind::Staff; modelTint = WHITE; break;
            case ClassType::GravityWarrior:
                robeColor = { 122, 74, 206, 255 }; accentColor = { 195, 115, 255, 255 };
                rigKind = RigKind::Knight; weaponKind = WeaponKind::Sword; modelTint = WHITE; break;
            case ClassType::ShadowWarlock:
                robeColor = { 54, 42, 82, 255 }; accentColor = { 155, 90, 225, 255 };
                rigKind = RigKind::Rogue; weaponKind = WeaponKind::Dagger; modelTint = WHITE; break;
            case ClassType::WindDruid:
                robeColor = { 58, 158, 108, 255 }; accentColor = { 125, 240, 175, 255 };
                rigKind = RigKind::Ranger; weaponKind = WeaponKind::Staff; modelTint = WHITE; break;
            case ClassType::SpaceSorcerer:
                robeColor = { 48, 128, 212, 255 }; accentColor = { 110, 232, 255, 255 };
                rigKind = RigKind::Mage; weaponKind = WeaponKind::Wand; modelTint = Color{ 200, 225, 255, 255 }; break;
        }

        Vector3 right{ std::cos(yaw), 0.0f, std::sin(yaw) };
        Vector3 bodyCenter = Vector3Add(pos, Vector3{ 0.0f, 0.85f, 0.0f });

        AnimatedRigModel& rig = playerRigs_[static_cast<size_t>(rigKind)];
        if (rig.loaded) {
            size_t aIdx = static_cast<size_t>(animState);
            if (!rig.hasAnim[aIdx]) aIdx = static_cast<size_t>(AnimState::Idle);
            int animFrame = 0;
            if (rig.hasAnim[aIdx]) {
                const ModelAnimation& anim = rig.anims[aIdx];
                if (!isRemote && animState == AnimState::Cast && castAnimDuration_ > 0.0f && anim.frameCount > 1) {
                    float progress = std::clamp(1.0f - (castAnimTimer_ / castAnimDuration_), 0.0f, 1.0f);
                    animFrame = static_cast<int>(progress * static_cast<float>(anim.frameCount - 1));
                } else {
                    animFrame = static_cast<int>(animTime * 30.0f) % anim.frameCount;
                }
                UpdateModelAnimation(rig.model, anim, animFrame);
            }
            constexpr float kModelScale = 0.82f;
            float rotDeg = 180.0f - yaw * RAD2DEG;
            Matrix matScale = MatrixScale(kModelScale, kModelScale, kModelScale);
            Matrix matRot = MatrixRotateY(rotDeg * DEG2RAD);
            Matrix matTrans = MatrixTranslate(pos.x, pos.y, pos.z);
            Matrix charWorld = MatrixMultiply(MatrixMultiply(matScale, matRot), matTrans);

            if (!isRemote && isFirstPerson) {
                // Em 1P local, desenha corpo/braços/pernas omitindo cabeça/chapéu/elmo para zero clipping
                Matrix matTransform = MatrixMultiply(rig.model.transform, charWorld);
                for (int m = 0; m < rig.model.meshCount; ++m) {
                    if (m < static_cast<int>(rig.hideIn1P.size()) && rig.hideIn1P[m]) continue;
                    Material mat = rig.model.materials[rig.model.meshMaterial[m]];
                    mat.maps[MATERIAL_MAP_DIFFUSE].color = modelTint;
                    DrawMesh(rig.model.meshes[m], mat, matTransform);
                }
            } else {
                DrawModelEx(rig.model, pos, Vector3{ 0.0f, 1.0f, 0.0f }, rotDeg,
                            Vector3{ kModelScale, kModelScale, kModelScale }, modelTint);
            }

            // Anexa arma/foco mágico da classe ao osso handslot.r
            size_t wIdx = static_cast<size_t>(weaponKind);
            if (weaponLoaded_[wIdx] && rig.handSlotBoneIdx >= 0 && rig.hasAnim[aIdx]) {
                const Transform& bt = rig.anims[aIdx].framePoses[animFrame][rig.handSlotBoneIdx];
                Matrix boneMat = MatrixMultiply(
                    MatrixMultiply(MatrixScale(bt.scale.x, bt.scale.y, bt.scale.z), QuaternionToMatrix(bt.rotation)),
                    MatrixTranslate(bt.translation.x, bt.translation.y, bt.translation.z)
                );
                Matrix weaponWorld = MatrixMultiply(boneMat, charWorld);
                const Model& wm = weaponModels_[wIdx];
                for (int m = 0; m < wm.meshCount; ++m) {
                    DrawMesh(wm.meshes[m], wm.materials[wm.meshMaterial[m]], weaponWorld);
                }
            }
        } else {
            DrawCapsule(
                Vector3Add(pos, Vector3{ 0.0f, 0.35f, 0.0f }),
                Vector3Add(pos, Vector3{ 0.0f, 1.32f, 0.0f }),
                Player::kRadius * 0.95f,
                10, 6, robeColor
            );
            // Ombreiras
            DrawSphere(Vector3Add(bodyCenter, Vector3Add(Vector3Scale(right, -0.42f), Vector3{ 0.0f, 0.36f, 0.0f })), 0.22f, accentColor);
            DrawSphere(Vector3Add(bodyCenter, Vector3Add(Vector3Scale(right,  0.42f), Vector3{ 0.0f, 0.36f, 0.0f })), 0.22f, accentColor);
            // Cabeça + capuz/chapéu estilizado
            Vector3 headPos = Vector3Add(bodyCenter, Vector3{ 0.0f, 0.72f, 0.0f });
            DrawSphere(headPos, 0.27f, Color{ 245, 220, 195, 255 });
            DrawCylinder(Vector3Add(headPos, Vector3{ 0.0f, 0.22f, 0.0f }), 0.34f, 0.06f, 0.42f, 10, robeColor);
        }

        // Grimório / Orbe mágico flutuante girando ao lado
        float bob = std::sin(time * 3.5f + (isRemote ? 1.5f : 0.0f)) * 0.12f;
        Vector3 orbPos = Vector3Add(bodyCenter, Vector3Add(Vector3Scale(right, 0.82f), Vector3{ 0.0f, 0.32f + bob, 0.0f }));
        DrawCube(orbPos, 0.22f, 0.28f, 0.08f, accentColor);
    };

    if (drawPlayerModel) {
        drawStylizedCharacter(player.position, player.yaw, player.activeClass, false, localAnimState_, localAnimTime_);
    }

    // Jogadores remotos (ENet multiplayer) com animação sincronizada
    if (remotePlayers) {
        for (const auto& [id, rp] : *remotePlayers) {
            if (rp.isHub != isHub) continue;
            AnimState rAnim = (rp.animState < static_cast<uint8_t>(AnimState::Count))
                ? static_cast<AnimState>(rp.animState)
                : AnimState::Idle;
            drawStylizedCharacter(rp.position, rp.yaw, rp.activeClass, true, rAnim, time);
        }
    }

    if (shaderReady_) {
        EndShaderMode();
    }

    if (remotePlayers) {
        for (const auto& [id, rp] : *remotePlayers) {
            if (rp.isHub != isHub) continue;
            DrawSphere(Vector3Add(rp.position, Vector3{ 0.0f, 2.2f, 0.0f }), 0.14f, Color{ 95, 240, 190, 255 });
        }
    }

    // Anel luminoso + Farol vertical do portal de extração (visível de todo o mapa ao canalizar)
    if (game.playerInPortal || game.extractProgress > 0.0f) {
        float h = 0.25f + game.extractProgress * 2.2f;
        DrawCylinderWires(game.portalCenter, game.portalRadius, game.portalRadius, h, 24, Color{ 120, 245, 255, 255 });
        if (game.extractProgress > 0.0f) {
            float beamH = 12.0f + game.extractProgress * 26.0f;
            float beamR = 0.55f + std::sin(time * 8.0f) * 0.10f;
            DrawCylinder(game.portalCenter, beamR, beamR * 0.65f, beamH, 16, Color{ 95, 235, 255, 95 });
            DrawCylinderWires(game.portalCenter, beamR * 1.25f, beamR * 0.9f, beamH, 12, Color{ 165, 250, 255, 190 });
        }
    }

    // Barra de vida simples sobre inimigos feridos
    for (const auto& e : game.enemies) {
        if (!e.alive || e.hp >= e.maxHp) continue;
        float ratio = e.hp / e.maxHp;
        Vector3 barPos = Vector3Add(e.position, Vector3{ 0.0f, e.height + 0.45f, 0.0f });
        DrawCube(barPos, 1.1f, 0.12f, 0.12f, Color{ 30, 30, 35, 255 });
        DrawCube(Vector3Add(barPos, Vector3{ -0.55f * (1.0f - ratio), 0.0f, 0.0f }), 1.1f * ratio, 0.10f, 0.14f, Color{ 240, 75, 75, 255 });
    }

    // Projéteis inimigos
    for (const auto& ep : game.enemyProjectiles) {
        DrawSphere(ep.position, ep.radius, ep.color);
        DrawSphere(ep.position, ep.radius * 0.45f, Color{ 255, 235, 235, 220 });
    }

    // Pontes de luz temporárias (translúcidas)
    for (const auto& plat : magic.tempPlatforms) {
        float alpha = (plat.lifetime < 1.5f) ? (plat.lifetime / 1.5f) : 1.0f;
        Color c = plat.color;
        c.a = static_cast<unsigned char>(210.0f * alpha);
        DrawCubeV(plat.center, plat.size, c);
        DrawCubeWiresV(plat.center, plat.size, Color{ 255, 248, 200, static_cast<unsigned char>(240.0f * alpha) });
    }

    // Projéteis mágicos
    for (const auto& proj : magic.projectiles) {
        DrawSphere(proj.position, proj.radius, proj.color);
        Color core{ 255, 255, 255, 200 };
        DrawSphere(proj.position, proj.radius * 0.5f, core);
    }

    // Ondas de choque gravitacionais
    for (const auto& wave : magic.shockwaves) {
        float alpha = wave.lifetime / wave.maxLifetime;
        Color c = wave.color;
        c.a = static_cast<unsigned char>(220.0f * alpha);
        DrawCylinderWires(wave.center, wave.radius, wave.radius, 0.12f, 28, c);
    }

    // Partículas leves
    for (const auto& pt : magic.particles) {
        float t = pt.lifetime / pt.maxLifetime;
        Color c = pt.color;
        c.a = static_cast<unsigned char>(240.0f * t);
        DrawSphere(pt.position, pt.radius * t, c);
    }

    // Orbe Solar Dourado no cume da Torre Solar (conforme arte conceitual!)
    if (!isHub && game.activeContract == ContractId::SolarTower) {
        float bob = std::sin(time * 2.2f) * 0.25f;
        Vector3 sunPos{ 0.0f, 10.6f + bob, 0.0f };
        DrawSphere(sunPos, 1.35f, Color{ 255, 222, 95, 255 });
        DrawSphereWires(sunPos, 1.85f, 8, 8, Color{ 255, 185, 55, 190 });
    }

    // Cristais bioluminescentes gigantes e círculos de runas no Abismo Arcano (conforme arte conceitual!)
    if (!isHub && game.activeContract == ContractId::ArcaneAbyss) {
        float pulse = 0.20f * std::sin(time * 2.5f);
        // Círculo rúnico brilhante no Santuário Norte e na Ilha Central
        DrawCylinderWires(Vector3{ 0.0f, 1.55f, -108.0f }, 8.5f, 8.5f, 0.12f, 28, Color{ 95, 235, 255, 210 });
        DrawCylinderWires(Vector3{ 0.0f, 1.55f, -108.0f }, 5.2f, 5.2f, 0.12f, 20, Color{ 195, 95, 255, 210 });
        DrawCylinderWires(Vector3{ 0.0f, 0.55f,   -6.0f }, 4.6f, 4.6f, 0.10f, 24, Color{ 95, 235, 255, 185 });
        // Cristais gigantes ciano & roxo no Santuário Norte
        DrawCylinder(Vector3{ -10.5f, 2.2f + pulse, -112.0f }, 1.1f, 0.08f, 4.8f, 6, Color{ 85, 235, 255, 235 });
        DrawCylinder(Vector3{  10.5f, 2.2f - pulse, -112.0f }, 1.1f, 0.08f, 4.8f, 6, Color{ 205, 95, 255, 235 });
        // Cristais nas Ilhas do Tesouro NW / NE
        DrawCylinder(Vector3{ -108.0f, 3.0f, -110.0f }, 1.2f, 0.08f, 4.6f, 6, Color{ 85, 235, 255, 235 });
        DrawCylinder(Vector3{  108.0f, 3.0f, -110.0f }, 1.2f, 0.08f, 4.6f, 6, Color{ 205, 95, 255, 235 });
    }

    // Nuvens low-poly flutuantes ao redor e abaixo das ilhas (ultra leves)
    for (int ci = 0; ci < 12; ++ci) {
        float angle = static_cast<float>(ci) * 0.5236f + time * 0.015f;
        float radius = 48.0f + static_cast<float>((ci * 17) % 34);
        float cy = (ci % 3 == 0) ? -9.5f : (14.0f + static_cast<float>((ci * 5) % 12));
        float cx = std::cos(angle) * radius;
        float cz = std::sin(angle) * radius;
        Color cloudC{ 242, 248, 255, 200 };
        DrawCube(Vector3{ cx, cy, cz }, 11.0f, 2.4f, 6.5f, cloudC);
        DrawCube(Vector3{ cx + 3.8f, cy + 0.9f, cz - 1.2f }, 6.5f, 2.0f, 4.8f, cloudC);
        DrawCube(Vector3{ cx - 4.0f, cy + 0.6f, cz + 1.0f }, 5.8f, 1.8f, 4.2f, cloudC);
    }
}
