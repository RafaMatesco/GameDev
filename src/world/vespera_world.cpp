#include "vespera_world.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace grimor {

void VesperaWorld::BuildDistrict(engine::Scene &scene,
                                 engine::Entity &outPlayer,
                                 engine::Entity &outVehicle) {
  scene.Clear();
  blocks_.clear();
  lamps_.clear();
  inquisitors_.clear();
  rain_.clear();

  // 1. Chão principal de Vespera (asfalto molhado escuro)
  {
    engine::Entity floor = scene.Create("Vespera_Ground");
    scene.Add<engine::Transform3D>(
        floor, engine::Transform3D{{0.0f, -0.5f, 0.0f}, {}, {1, 1, 1}});
    engine::Collider col;
    col.shape = static_cast<int>(engine::ColliderShape::Box);
    col.size = {140.0f, 1.0f, 140.0f};
    col.layer = 1; // World
    col.mask = -1;
    scene.Add<engine::Collider>(floor, col);
    blocks_.push_back({{0.0f, -0.5f, 0.0f}, {140.0f, 1.0f, 140.0f}, {20, 22, 30, 255}, false, {}});
  }

  auto addBuilding = [&](const char *name, Vector3 center, Vector3 size,
                         Color col, bool neonTrim, Color trimCol) {
    engine::Entity e = scene.Create(name);
    scene.Add<engine::Transform3D>(e, engine::Transform3D{center, {}, {1, 1, 1}});
    engine::Collider c;
    c.shape = static_cast<int>(engine::ColliderShape::Box);
    c.size = size;
    c.layer = 1;
    c.mask = -1;
    scene.Add<engine::Collider>(e, c);
    blocks_.push_back({center, size, col, neonTrim, trimCol});
  };

  // Quarteirões gótico-industriais ao redor da avenida central
  addBuilding("Empório_Selo", {0.0f, 5.0f, -34.0f}, {22.0f, 10.0f, 12.0f},
              {26, 28, 38, 255}, true, {195, 70, 255, 255});
  addBuilding("Torre_Oeste", {-26.0f, 8.0f, -12.0f}, {14.0f, 16.0f, 22.0f},
              {22, 24, 34, 255}, true, {65, 165, 255, 255});
  addBuilding("Torre_Leste", {28.0f, 7.0f, -10.0f}, {14.0f, 14.0f, 20.0f},
              {24, 25, 35, 255}, true, {255, 105, 55, 255});
  addBuilding("Galpão_Receptador", {26.0f, 4.0f, 22.0f}, {14.0f, 8.0f, 12.0f},
              {22, 28, 30, 255}, true, {65, 235, 145, 255});
  addBuilding("Bastilha_Sul", {-24.0f, 6.5f, 24.0f}, {16.0f, 13.0f, 14.0f},
              {28, 24, 34, 255}, true, {235, 55, 75, 255});

  // Rampa urbana de salto para perseguição veicular (referência Img 1!)
  {
    engine::Entity ramp = scene.Create("Rampa_Obra");
    scene.Add<engine::Transform3D>(
        ramp, engine::Transform3D{{-9.5f, 0.65f, -4.0f}, {-14.0f, 0.0f, 0.0f}, {1, 1, 1}});
    engine::Collider rc;
    rc.shape = static_cast<int>(engine::ColliderShape::Box);
    rc.size = {5.5f, 0.4f, 7.5f};
    rc.layer = 1;
    rc.mask = -1;
    scene.Add<engine::Collider>(ramp, rc);
    blocks_.push_back({{-9.5f, 0.45f, -4.0f}, {5.5f, 0.9f, 7.0f}, {42, 46, 58, 255}, true, {255, 175, 45, 255}});
  }

  // Postes rúnicos de Vespera
  lamps_ = {
      {{-12.0f, 5.0f, -18.0f}, {110, 175, 255, 255}},
      {{12.0f, 5.0f, -18.0f}, {110, 175, 255, 255}},
      {{-12.0f, 5.0f, 4.0f}, {165, 120, 255, 255}},
      {{12.0f, 5.0f, 4.0f}, {165, 120, 255, 255}},
      {{24.0f, 4.5f, 16.0f}, {65, 240, 150, 255}},  // Receptador ($)
      {{0.0f, 4.2f, -24.0f}, {225, 85, 255, 255}},  // Cofre do Empório
  };

  // 2. Jogador (CharacterController)
  outPlayer = scene.Create("Jogador");
  scene.Add<engine::Transform3D>(
      outPlayer, engine::Transform3D{{0.0f, 0.5f, 6.0f}, {0, 180.0f, 0}, {1, 1, 1}});
  engine::CharacterController cc;
  cc.radius = 0.38f;
  cc.height = 1.75f;
  cc.stepHeight = 0.4f;
  cc.maxSlopeDeg = 45.0f;
  cc.gravity = -19.62f;
  cc.layer = 2;
  cc.mask = -1;
  scene.Add<engine::CharacterController>(outPlayer, cc);

  // 3. Veículo Rúnico dirigível
  outVehicle = scene.Create("Fukurou_Runic");
  scene.Add<engine::Transform3D>(
      outVehicle, engine::Transform3D{{5.5f, 0.1f, 3.0f}, {0, 180.0f, 0}, {1, 1, 1}});
  engine::VehicleComponent vc;
  vc.maxSpeed = 26.0f;
  vc.acceleration = 20.0f;
  vc.brakeForce = 34.0f;
  vc.turnSpeedDeg = 120.0f;
  scene.Add<engine::VehicleComponent>(outVehicle, vc);

  // 4. Cofre do Empório (Empório do Selo)
  vault_ = VaultState{};
  vault_.position = {0.0f, 0.0f, -24.0f};
  vault_.sealed = true;
  vault_.sealHp = 100.0f;
  vault_.remainingCanisters = 3;
  vault_.timerSec = 166.0f;

  // 5. Esquadrão de Inquisidores patrulhando Vespera
  inquisitors_ = {
      {{-14.0f, 0.0f, -14.0f}, {-14.0f, 0.0f, -14.0f}, 0.0f, 85.0f, 85.0f, 1.0f, false, "Inquisidor Vane"},
      {{16.0f, 0.0f, -16.0f}, {16.0f, 0.0f, -16.0f}, 180.0f, 85.0f, 85.0f, 1.5f, false, "Inquisidora Lyra"},
      {{-16.0f, 0.0f, 14.0f}, {-16.0f, 0.0f, 14.0f}, 90.0f, 85.0f, 85.0f, 2.0f, false, "Sentinela Kael"},
  };

  // 6. Partículas de chuva fina
  rain_.reserve(180);
  for (int i = 0; i < 180; ++i) {
    rain_.push_back(RainDrop{
        {(static_cast<float>(std::rand()) / RAND_MAX - 0.5f) * 55.0f,
         (static_cast<float>(std::rand()) / RAND_MAX) * 20.0f,
         (static_cast<float>(std::rand()) / RAND_MAX - 0.5f) * 55.0f},
        16.0f + (static_cast<float>(std::rand()) / RAND_MAX) * 8.0f});
  }
}

void VesperaWorld::SyncInquisitorBuffers(std::vector<Vector3> &positions,
                                         std::vector<float> &hps) const {
  positions.resize(inquisitors_.size());
  hps.resize(inquisitors_.size());
  for (size_t i = 0; i < inquisitors_.size(); ++i) {
    positions[i] = inquisitors_[i].position;
    hps[i] = inquisitors_[i].hp;
  }
}

void VesperaWorld::ApplyInquisitorHps(
    const std::vector<float> &hps, std::vector<FloatingRewardPopup> &popups) {
  for (size_t i = 0; i < inquisitors_.size() && i < hps.size(); ++i) {
    const bool wasAlive = inquisitors_[i].hp > 0.0f;
    inquisitors_[i].hp = hps[i];
    if (wasAlive && inquisitors_[i].hp <= 0.0f) {
      popups.push_back(
          {"+350 Essência (Inquisidor neutralizado)", {190, 120, 255, 255}, 3.0f});
    }
  }
}

bool VesperaWorld::IsAnyInquisitorDemandingSurrender(Vector3 playerPos,
                                                     PlayerRole role) const {
  if (role != PlayerRole::Outlaw)
    return false;
  for (const auto &inq : inquisitors_) {
    if (inq.hp <= 0.0f)
      continue;
    if (Vector3Distance(inq.position, playerPos) < 11.0f)
      return true;
  }
  return false;
}

void VesperaWorld::StepWorld(float dt, Vector3 playerPos, bool,
                             PlayerRole role, int &saturationLevel,
                             int &bountyCount, bool playerSurrendered,
                             MagicSystem &magic,
                             std::vector<FloatingRewardPopup> &,
                             std::vector<ChatMessage> &chat) {
  animClock_ += dt;

  // Chuva acompanha a área ao redor do jogador
  for (auto &r : rain_) {
    r.pos.y -= r.speed * dt;
    if (r.pos.y < 0.0f) {
      r.pos.y = 18.0f + (static_cast<float>(std::rand()) / RAND_MAX) * 5.0f;
      r.pos.x = playerPos.x +
                (static_cast<float>(std::rand()) / RAND_MAX - 0.5f) * 44.0f;
      r.pos.z = playerPos.z +
                (static_cast<float>(std::rand()) / RAND_MAX - 0.5f) * 44.0f;
    }
  }

  // Timer do assalto quando alarme disparou
  if (vault_.alarmActive && vault_.timerSec > 0.0f) {
    vault_.timerSec = std::max(0.0f, vault_.timerSec - dt);
  }

  // IA dos Inquisidores: patrulha -> alerta se Fora-da-Lei / alarme -> persegue e conjura
  for (size_t i = 0; i < inquisitors_.size(); ++i) {
    auto &inq = inquisitors_[i];
    if (inq.hp <= 0.0f)
      continue;
    inq.castCooldown = std::max(0.0f, inq.castCooldown - dt);

    const float dist = Vector3Distance(inq.position, playerPos);
    const bool hostile =
        (role == PlayerRole::Outlaw && !playerSurrendered) &&
        (dist < 22.0f || vault_.alarmActive || saturationLevel >= 3);

    if (hostile) {
      if (!inq.alerted) {
        inq.alerted = true;
        chat.push_back(
            {"[ORDEM]", inq.name + " detectou sua assinatura de mana!",
             {255, 165, 70, 255}});
        if (bountyCount < 5)
          ++bountyCount;
      }
      Vector3 toP = Vector3Subtract(playerPos, inq.position);
      toP.y = 0.0f;
      if (Vector3LengthSqr(toP) > 1e-4f) {
        const Vector3 dir = Vector3Normalize(toP);
        inq.yawDeg = std::atan2(dir.x, dir.z) * RAD2DEG;
        if (dist > 7.5f) {
          inq.position = Vector3Add(inq.position, Vector3Scale(dir, 5.2f * dt));
        }
        if (dist < 18.0f && inq.castCooldown <= 0.0f) {
          const Vector3 aim = Vector3Normalize(
              Vector3Subtract(Vector3Add(playerPos, {0, 1.0f, 0}),
                              Vector3Add(inq.position, {0, 1.3f, 0})));
          magic.SpawnEnemySpell(Vector3Add(inq.position, {0, 1.3f, 0}), aim,
                                Color{255, 75, 115, 255}, 12.0f);
          inq.castCooldown = 1.65f;
        }
      }
    } else {
      inq.alerted = false;
      const float angle = animClock_ * 0.45f + static_cast<float>(i) * 2.1f;
      const Vector3 patrolTarget{inq.patrolHome.x + std::cos(angle) * 5.0f, 0.0f,
                                 inq.patrolHome.z + std::sin(angle) * 5.0f};
      Vector3 toT = Vector3Subtract(patrolTarget, inq.position);
      toT.y = 0.0f;
      if (Vector3LengthSqr(toT) > 0.05f) {
        const Vector3 dir = Vector3Normalize(toT);
        inq.yawDeg = std::atan2(dir.x, dir.z) * RAD2DEG;
        inq.position = Vector3Add(inq.position, Vector3Scale(dir, 2.2f * dt));
      }
    }
  }
}

void VesperaWorld::SubmitSceneVisuals(engine::RenderingServer &renderer,
                                      const engine::Scene &scene,
                                      engine::Entity playerEnt,
                                      engine::Entity vehicleEnt,
                                      bool inVehicle, bool firstPerson,
                                      PlayerRole role,
                                      bool surrendered) const {
  // Prédios góticos escuros + linhas rúnicas neon
  for (const auto &b : blocks_) {
    renderer.SubmitVfxBox({b.center, b.size, b.color, false});
    if (b.emissiveTrim) {
      renderer.SubmitVfxBox(
          {{b.center.x, b.center.y + b.size.y * 0.42f, b.center.z},
           {b.size.x + 0.15f, 0.22f, b.size.z + 0.15f},
           b.trimColor,
           false});
    }
  }

  // Postes rúnicos + luzes pontuais (culling automático para as 8 mais próximas)
  for (const auto &l : lamps_) {
    renderer.SubmitVfxBeam({{l.pos.x, 0.0f, l.pos.z}, l.pos, 0.10f, {32, 35, 46, 255}});
    renderer.SubmitVfxOrb({l.pos, 0.28f, l.color, WHITE, 0.55f});
    renderer.SubmitPointLight({l.pos, l.color, 18.0f, 1.35f});
  }

  // Cofre do Empório + Cilindros de Mana Bruta brilhantes
  const Color vaultCol =
      vault_.sealed ? Color{215, 65, 255, 255} : Color{70, 235, 165, 255};
  renderer.SubmitVfxRing(
      {{vault_.position.x, 0.08f, vault_.position.z}, 2.4f, vaultCol, 28});
  for (int c = 0; c < vault_.remainingCanisters; ++c) {
    const Vector3 cp{vault_.position.x + (c - 1) * 0.75f, 0.45f,
                     vault_.position.z};
    renderer.SubmitVfxBox({cp, {0.42f, 0.78f, 0.42f}, {75, 210, 255, 255}, false});
  }

  // Marcador do Receptador ($)
  renderer.SubmitVfxRing(
      {{fencePos_.x, 0.08f, fencePos_.z}, 2.0f, {65, 240, 145, 255}, 24});
  renderer.SubmitVfxOrb(
      {{fencePos_.x, 1.6f, fencePos_.z}, 0.32f, {65, 240, 145, 255}, WHITE, 0.5f});

  // Veículo Rúnico (chassis escuro + trilhos neon)
  if (const auto *vt = scene.Get<engine::Transform3D>(vehicleEnt)) {
    const Vector3 vp = vt->position;
    renderer.SubmitVfxBox(
        {{vp.x, vp.y + 0.65f, vp.z}, {2.1f, 0.95f, 4.2f}, {22, 24, 34, 255}, false});
    renderer.SubmitVfxBox(
        {{vp.x, vp.y + 1.25f, vp.z - 0.15f}, {1.75f, 0.55f, 2.1f}, {30, 35, 50, 255}, false});
    // Trilho rúnico neon
    renderer.SubmitVfxBox(
        {{vp.x, vp.y + 0.42f, vp.z}, {2.18f, 0.12f, 4.28f}, {80, 200, 255, 255}, false});
    renderer.SubmitPointLight({{vp.x, vp.y + 1.1f, vp.z}, {80, 195, 255, 255}, 9.0f, 1.0f});
  }

  // Jogador (em 3ª pessoa e fora do veículo)
  if (!inVehicle && !firstPerson) {
    if (const auto *pt = scene.Get<engine::Transform3D>(playerEnt)) {
      const Color cloak = (role == PlayerRole::Outlaw)
                              ? Color{38, 22, 52, 255}
                              : Color{32, 38, 52, 255};
      renderer.SubmitVfxBox(
          {{pt->position.x, pt->position.y + 0.9f, pt->position.z},
           {0.62f, 1.45f, 0.42f},
           cloak,
           false});
      renderer.SubmitVfxOrb(
          {{pt->position.x, pt->position.y + 1.78f, pt->position.z},
           0.24f,
           {210, 185, 165, 255},
           {210, 185, 165, 255},
           0.0f});
      if (surrendered) {
        // Mãos ao alto (visível como na Imagem 3!)
        renderer.SubmitVfxBeam(
            {{pt->position.x - 0.38f, pt->position.y + 1.4f, pt->position.z},
             {pt->position.x - 0.45f, pt->position.y + 2.25f, pt->position.z},
             0.07f,
             {245, 220, 90, 255}});
        renderer.SubmitVfxBeam(
            {{pt->position.x + 0.38f, pt->position.y + 1.4f, pt->position.z},
             {pt->position.x + 0.45f, pt->position.y + 2.25f, pt->position.z},
             0.07f,
             {245, 220, 90, 255}});
      }
    }
  }

  // Inquisidores (armadura escura + cristal de alerta carmesim/azul)
  for (const auto &inq : inquisitors_) {
    if (inq.hp <= 0.0f)
      continue;
    renderer.SubmitVfxBox(
        {{inq.position.x, inq.position.y + 0.92f, inq.position.z},
         {0.68f, 1.55f, 0.46f},
         {34, 30, 44, 255},
         false});
    const Color alertCol =
        inq.alerted ? Color{255, 55, 75, 255} : Color{80, 165, 255, 255};
    renderer.SubmitVfxOrb(
        {{inq.position.x, inq.position.y + 2.05f, inq.position.z},
         0.16f,
         alertCol,
         WHITE,
         0.5f});
    if (inq.alerted) {
      renderer.SubmitPointLight(
          {{inq.position.x, inq.position.y + 1.8f, inq.position.z},
           alertCol,
           7.0f,
           1.1f});
    }
  }

  // Chuva fina noturna
  for (const auto &r : rain_) {
    renderer.SubmitVfxBeam(
        {r.pos, {r.pos.x, r.pos.y - 0.48f, r.pos.z}, 0.012f, {130, 165, 215, 110}});
  }
}

} // namespace grimor
