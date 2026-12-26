#include "vespera_world.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace grimor {

void VesperaWorld::BuildDistrict(engine::Scene &scene,
                                 engine::Entity &outPlayer,
                                 engine::Entity &outVehicle) {
  zone_ = WorldZone::Vespera;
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
  abyssalVault_ = AbyssalVaultState{};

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

void VesperaWorld::BuildContainmentCloister(engine::Scene &scene,
                                            engine::Entity &outPlayer,
                                            int sealGrade) {
  zone_ = WorldZone::ContainmentCloister;
  scene.Clear();
  blocks_.clear();
  lamps_.clear();
  inquisitors_.clear();
  rain_.clear();

  // Átrio gótico de 2 andares (fiel à Img 2: salão amplo + passarelas superiores)
  auto addSolid = [&](const char *name, Vector3 center, Vector3 size,
                      Color col, bool trim, Color trimCol) {
    engine::Entity e = scene.Create(name);
    scene.Add<engine::Transform3D>(e, engine::Transform3D{center, {}, {1, 1, 1}});
    engine::Collider c;
    c.shape = static_cast<int>(engine::ColliderShape::Box);
    c.size = size;
    c.layer = 1;
    c.mask = -1;
    scene.Add<engine::Collider>(e, c);
    blocks_.push_back({center, size, col, trim, trimCol});
  };

  addSolid("Cloister_Floor", {0, -0.5f, 0}, {36, 1, 36}, {22, 24, 32, 255}, false, {});
  addSolid("Wall_N", {0, 5, -18}, {36, 10, 1}, {24, 24, 34, 255}, true, {235, 55, 75, 255});
  addSolid("Wall_S", {0, 5, 18}, {36, 10, 1}, {24, 24, 34, 255}, false, {});
  addSolid("Wall_W", {-18, 5, 0}, {1, 10, 36}, {24, 24, 34, 255}, true, {95, 165, 255, 255});
  addSolid("Wall_E", {18, 5, 0}, {1, 10, 36}, {24, 24, 34, 255}, true, {95, 165, 255, 255});

  // Passarelas do 2º andar (anel superior)
  addSolid("Catwalk_W", {-14, 4.5f, 0}, {5, 0.5f, 32}, {32, 34, 46, 255}, true, {210, 60, 80, 255});
  addSolid("Catwalk_E", {14, 4.5f, 0}, {5, 0.5f, 32}, {32, 34, 46, 255}, true, {210, 60, 80, 255});
  addSolid("Catwalk_N", {0, 4.5f, -14}, {32, 0.5f, 5}, {32, 34, 46, 255}, true, {210, 60, 80, 255});

  // Pilares centrais e mesas do átrio
  addSolid("Pillar_Center", {0, 2.5f, -10}, {1.6f, 5.0f, 1.6f}, {36, 28, 46, 255}, true, {235, 65, 95, 255});
  addSolid("Table_1", {5.5f, 0.45f, -2.0f}, {4.5f, 0.9f, 1.6f}, {34, 38, 48, 255}, false, {});
  addSolid("Table_2", {5.5f, 0.45f, 4.0f}, {4.5f, 0.9f, 1.6f}, {34, 38, 48, 255}, false, {});

  lamps_ = {
      {{-9, 4.2f, -4}, {180, 110, 255, 255}},
      {{0, 4.8f, -10}, {245, 55, 85, 255}},
      {{8, 4.8f, 2}, {95, 185, 255, 255}},
      {{-8, 4.8f, 8}, {95, 185, 255, 255}},
  };

  cloister_ = CloisterState{};
  cloister_.sealGrade = std::clamp(sealGrade, 1, 3);
  cloister_.runesRequired = 2 + cloister_.sealGrade; // Grau I=3, II=4, III=5
  cloister_.runesCollected = 0;
  cloister_.bailCostEther = 800 * cloister_.sealGrade;
  cloister_.runographerPos = {-9.0f, 0.0f, -4.0f};
  cloister_.pillarPos = {0.0f, 0.0f, -10.0f};
  cloister_.fragments = {
      {{-11.0f, 0.6f, 7.0f}, false},
      {{10.5f, 0.6f, 8.0f}, false},
      {{11.0f, 0.6f, -9.0f}, false},
      {{-11.5f, 0.6f, -11.0f}, false},
      {{0.0f, 0.6f, 11.0f}, false},
  };

  outPlayer = scene.Create("Jogador");
  scene.Add<engine::Transform3D>(
      outPlayer, engine::Transform3D{{0.0f, 0.5f, 8.0f}, {0, 180.0f, 0}, {1, 1, 1}});
  engine::CharacterController cc;
  cc.radius = 0.38f;
  cc.height = 1.75f;
  cc.layer = 2;
  cc.mask = -1;
  scene.Add<engine::CharacterController>(outPlayer, cc);
}

void VesperaWorld::BuildGrimoireTower(engine::Scene &scene,
                                      engine::Entity &outPlayer) {
  zone_ = WorldZone::GrimoireTower;
  scene.Clear();
  blocks_.clear();
  lamps_.clear();
  inquisitors_.clear();
  rain_.clear();

  auto addSolid = [&](const char *name, Vector3 center, Vector3 size,
                      Color col, bool trim, Color trimCol) {
    engine::Entity e = scene.Create(name);
    scene.Add<engine::Transform3D>(e, engine::Transform3D{center, {}, {1, 1, 1}});
    engine::Collider c;
    c.shape = static_cast<int>(engine::ColliderShape::Box);
    c.size = size;
    c.layer = 1;
    c.mask = -1;
    scene.Add<engine::Collider>(e, c);
    blocks_.push_back({center, size, col, trim, trimCol});
  };

  addSolid("Tower_Floor", {0, -0.5f, 0}, {28, 1, 28}, {20, 22, 34, 255}, false, {});
  addSolid("Wall_N", {0, 5, -14}, {28, 10, 1}, {24, 24, 40, 255}, true, {140, 110, 255, 255});
  addSolid("Wall_S", {0, 5, 14}, {28, 10, 1}, {24, 24, 40, 255}, true, {80, 220, 255, 255});
  addSolid("Wall_W", {-14, 5, 0}, {1, 10, 28}, {24, 24, 40, 255}, false, {});
  addSolid("Wall_E", {14, 5, 0}, {1, 10, 28}, {24, 24, 40, 255}, false, {});

  // Pedestal do Grimório, Cofre do Banco e Estação do Runógrafo
  addSolid("Lectern", {0, 0.6f, -10}, {1.4f, 1.2f, 1.4f}, {36, 30, 56, 255}, true, {195, 95, 255, 255});
  addSolid("Bank_Vault", {-6, 1.0f, -8}, {2.2f, 2.0f, 1.6f}, {28, 38, 42, 255}, true, {75, 240, 165, 255});

  lamps_ = {
      {{0, 4.2f, -10}, {190, 95, 255, 255}},
      {{-6, 4.0f, -8}, {75, 240, 165, 255}},
      {{6, 4.0f, -8}, {80, 195, 255, 255}},
      {{0, 4.0f, 10}, {95, 245, 255, 255}},
  };

  cloister_.runographerPos = {6.0f, 0.0f, -8.0f};
  bankPos_ = {-6.0f, 0.0f, -8.0f};
  lecternPos_ = {0.0f, 0.0f, -10.0f};
  towerPortalPos_ = {0.0f, 0.0f, 10.5f};

  outPlayer = scene.Create("Jogador");
  scene.Add<engine::Transform3D>(
      outPlayer, engine::Transform3D{{0.0f, 0.5f, 6.0f}, {0, 180.0f, 0}, {1, 1, 1}});
  engine::CharacterController cc;
  cc.radius = 0.38f;
  cc.height = 1.75f;
  cc.layer = 2;
  cc.mask = -1;
  scene.Add<engine::CharacterController>(outPlayer, cc);
}

void VesperaWorld::BuildHideout(engine::Scene &scene,
                                engine::Entity &outPlayer, int savedTraps) {
  zone_ = WorldZone::Hideout;
  scene.Clear();
  blocks_.clear();
  lamps_.clear();
  inquisitors_.clear();
  rain_.clear();

  auto addSolid = [&](const char *name, Vector3 center, Vector3 size,
                      Color col, bool trim, Color trimCol) {
    engine::Entity e = scene.Create(name);
    scene.Add<engine::Transform3D>(e, engine::Transform3D{center, {}, {1, 1, 1}});
    engine::Collider c;
    c.shape = static_cast<int>(engine::ColliderShape::Box);
    c.size = size;
    c.layer = 1;
    c.mask = -1;
    scene.Add<engine::Collider>(e, c);
    blocks_.push_back({center, size, col, trim, trimCol});
  };

  addSolid("Hideout_Floor", {0, -0.5f, 0}, {24, 1, 24}, {18, 22, 26, 255}, false, {});
  addSolid("HWall_N", {0, 4.5f, -12}, {24, 9, 1}, {22, 24, 30, 255}, true, {75, 245, 195, 255});
  addSolid("HWall_S", {0, 4.5f, 12}, {24, 9, 1}, {22, 24, 30, 255}, false, {});
  addSolid("HWall_W", {-12, 4.5f, 0}, {1, 9, 24}, {22, 24, 30, 255}, false, {});
  addSolid("HWall_E", {12, 4.5f, 0}, {1, 9, 24}, {22, 24, 30, 255}, false, {});
  addSolid("Altar_Base", {0, 0.65f, -8}, {2.4f, 1.3f, 2.4f}, {32, 36, 48, 255}, true, {75, 245, 195, 255});

  lamps_ = {
      {{0, 4.2f, -8}, {75, 245, 195, 255}},
      {{-6, 3.8f, 2}, {150, 110, 255, 255}},
      {{6, 3.8f, 2}, {150, 110, 255, 255}},
  };

  hideout_.altarPos = {0.0f, 0.0f, -8.0f};
  hideout_.exitPortalPos = {0.0f, 0.0f, 9.5f};
  hideout_.defensiveTraps.clear();
  for (int i = 0; i < std::min(savedTraps, 6); ++i) {
    hideout_.defensiveTraps.push_back(
        {-5.0f + static_cast<float>(i) * 2.0f, 0.1f, 2.5f});
  }

  outPlayer = scene.Create("Jogador");
  scene.Add<engine::Transform3D>(
      outPlayer, engine::Transform3D{{0.0f, 0.5f, 5.5f}, {0, 180.0f, 0}, {1, 1, 1}});
  engine::CharacterController cc;
  cc.radius = 0.38f;
  cc.height = 1.75f;
  cc.layer = 2;
  cc.mask = -1;
  scene.Add<engine::CharacterController>(outPlayer, cc);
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
                                      PlayerRole role, bool surrendered,
                                      int cloakStyleIdx,
                                      bool skipCharacterBlockouts,
                                      bool skipWorldProps) const {
  // Prédios/estruturas + linhas rúnicas neon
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

  // Postes rúnicos + luzes pontuais (quando não substituídos por gothic_lamp.glb)
  if (!skipWorldProps) {
    for (const auto &l : lamps_) {
      renderer.SubmitVfxBeam({{l.pos.x, 0.0f, l.pos.z}, l.pos, 0.10f, {32, 35, 46, 255}});
      renderer.SubmitVfxOrb({l.pos, 0.28f, l.color, WHITE, 0.55f});
      renderer.SubmitPointLight({l.pos, l.color, 18.0f, 1.35f});
    }
  }

  if (zone_ == WorldZone::Vespera) {
    // Cofre do Empório + Cilindros de Mana Bruta
    const Color vaultCol =
        vault_.sealed ? Color{215, 65, 255, 255} : Color{70, 235, 165, 255};
    renderer.SubmitVfxRing(
        {{vault_.position.x, 0.08f, vault_.position.z}, 2.4f, vaultCol, 28});
    if (!skipWorldProps) {
      for (int c = 0; c < vault_.remainingCanisters; ++c) {
        const Vector3 cp{vault_.position.x + (c - 1) * 0.75f, 0.45f,
                         vault_.position.z};
        renderer.SubmitVfxBox({cp, {0.42f, 0.78f, 0.42f}, {75, 210, 255, 255}, false});
      }
    }

    // Cofre Lendário com Selo Abissal (exige Estágio Arcano!)
    const Color abCol = abyssalVault_.sealed ? Color{235, 25, 65, 255}
                                             : Color{190, 95, 255, 255};
    renderer.SubmitVfxRing(
        {{abyssalVault_.position.x, 0.1f, abyssalVault_.position.z},
         2.6f,
         abCol,
         30});
    if (!skipWorldProps && !abyssalVault_.looted) {
      renderer.SubmitVfxOrb(
          {{abyssalVault_.position.x, 1.35f, abyssalVault_.position.z},
           0.42f,
           abCol,
           Color{20, 8, 18, 255},
           0.55f});
      renderer.SubmitPointLight(
          {{abyssalVault_.position.x, 1.6f, abyssalVault_.position.z},
           abCol,
           12.0f,
           1.5f});
    }

    // Receptadores ($) espalhados por Vespera
    for (const auto &fp : fencePositions_) {
      renderer.SubmitVfxRing({{fp.x, 0.08f, fp.z}, 2.0f, {65, 240, 145, 255}, 24});
      renderer.SubmitVfxOrb({{fp.x, 2.85f, fp.z}, 0.26f, {65, 240, 145, 255}, WHITE, 0.5f});
    }

    // Portal para a Torre dos Grimórios (Hub Seguro), Esconderijo e Bastilha
    if (!skipWorldProps) {
      renderer.SubmitVfxRing({{towerPortalPos_.x, 0.1f, towerPortalPos_.z}, 2.2f, {155, 95, 255, 255}, 28});
      renderer.SubmitVfxWireCylinder({{towerPortalPos_.x, 1.8f, towerPortalPos_.z}, 1.3f, 1.3f, 3.4f, 16, {155, 95, 255, 220}});
      renderer.SubmitVfxRing({{hideoutPortalPos_.x, 0.1f, hideoutPortalPos_.z}, 2.0f, {75, 245, 195, 255}, 24});
      renderer.SubmitVfxRing({{bastilleGatePos_.x, 0.1f, bastilleGatePos_.z}, 2.0f, {245, 65, 85, 255}, 24});

      // Veículo Rúnico (fallback blockout)
      if (const auto *vt = scene.Get<engine::Transform3D>(vehicleEnt)) {
        const Vector3 vp = vt->position;
        renderer.SubmitVfxBox({{vp.x, vp.y + 0.65f, vp.z}, {2.1f, 0.95f, 4.2f}, {22, 24, 34, 255}, false});
        renderer.SubmitVfxBox({{vp.x, vp.y + 1.25f, vp.z - 0.15f}, {1.75f, 0.55f, 2.1f}, {30, 35, 50, 255}, false});
        renderer.SubmitVfxBox({{vp.x, vp.y + 0.42f, vp.z}, {2.18f, 0.12f, 4.28f}, {80, 200, 255, 255}, false});
        renderer.SubmitPointLight({{vp.x, vp.y + 1.1f, vp.z}, {80, 195, 255, 255}, 9.0f, 1.0f});
      }
    }
  } else if (zone_ == WorldZone::ContainmentCloister) {
    // Fragmentos de mana brilhantes para Ruptura de Selo ativa
    for (const auto &frag : cloister_.fragments) {
      if (frag.collected)
        continue;
      renderer.SubmitVfxOrb({frag.position, 0.28f, {90, 230, 255, 255}, WHITE, 0.55f});
      renderer.SubmitVfxRing({{frag.position.x, 0.08f, frag.position.z}, 0.85f, {90, 230, 255, 200}, 16});
    }
    // Pilar de Contenção + NPC Runógrafo
    renderer.SubmitVfxRing({{cloister_.pillarPos.x, 0.1f, cloister_.pillarPos.z}, 2.4f, {245, 55, 85, 255}, 24});
    const Vector3 rp = cloister_.runographerPos;
    if (!skipCharacterBlockouts) {
      renderer.SubmitVfxBox({{rp.x, 0.95f, rp.z}, {0.65f, 1.6f, 0.45f}, {55, 32, 78, 255}, false});
    }
    renderer.SubmitVfxOrb({{rp.x, 2.25f, rp.z}, 0.20f, {195, 115, 255, 255}, WHITE, 0.5f});
  } else if (zone_ == WorldZone::GrimoireTower) {
    // Portal de saída de volta para Vespera + Runógrafo + Banco + Pedestal
    renderer.SubmitVfxRing({{towerPortalPos_.x, 0.1f, towerPortalPos_.z}, 2.2f, {80, 235, 255, 255}, 24});
    renderer.SubmitVfxRing({{bankPos_.x, 0.1f, bankPos_.z}, 1.8f, {75, 240, 165, 255}, 20});
    renderer.SubmitVfxRing({{lecternPos_.x, 0.1f, lecternPos_.z}, 1.8f, {195, 95, 255, 255}, 20});
    const Vector3 rp = cloister_.runographerPos;
    if (!skipCharacterBlockouts) {
      renderer.SubmitVfxBox({{rp.x, 0.95f, rp.z}, {0.65f, 1.6f, 0.45f}, {55, 32, 78, 255}, false});
    }
    renderer.SubmitVfxOrb({{rp.x, 2.25f, rp.z}, 0.20f, {195, 115, 255, 255}, WHITE, 0.5f});
  } else if (zone_ == WorldZone::Hideout) {
    renderer.SubmitVfxRing({{hideout_.altarPos.x, 0.12f, hideout_.altarPos.z}, 2.4f, {75, 245, 195, 255}, 28});
    renderer.SubmitVfxOrb({{hideout_.altarPos.x, 1.9f, hideout_.altarPos.z}, 0.36f, {75, 245, 195, 255}, WHITE, 0.55f});
    renderer.SubmitVfxRing({{hideout_.exitPortalPos.x, 0.12f, hideout_.exitPortalPos.z}, 2.0f, {80, 210, 255, 255}, 24});
    for (const auto &tp : hideout_.defensiveTraps) {
      renderer.SubmitVfxRing({tp, 1.25f, {255, 125, 45, 255}, 20});
    }
  }

  // Jogador (em 3ª pessoa e fora do veículo, respeitando cor do Manto!)
  if (!inVehicle && !firstPerson) {
    if (const auto *pt = scene.Get<engine::Transform3D>(playerEnt)) {
      if (!skipCharacterBlockouts) {
        const Color cloakPalette[5] = {
            {34, 38, 52, 255},
            {125, 28, 46, 255},
            {30, 62, 128, 255},
            {28, 95, 72, 255},
            {135, 105, 38, 255},
        };
        const Color cloak =
            (zone_ == WorldZone::ContainmentCloister)
                ? Color{180, 82, 32, 255} // túnica de contenção
                : cloakPalette[std::clamp(cloakStyleIdx, 0, 4)];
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
      }
      if (zone_ == WorldZone::ContainmentCloister) {
        // Bracelete Anti-Magia brilhante no pulso
        renderer.SubmitVfxOrb({{pt->position.x + 0.36f, pt->position.y + 1.05f, pt->position.z}, 0.10f, {245, 50, 75, 255}, WHITE, 0.5f});
      }
      if (surrendered) {
        renderer.SubmitVfxBeam({{pt->position.x - 0.38f, pt->position.y + 1.4f, pt->position.z}, {pt->position.x - 0.45f, pt->position.y + 2.25f, pt->position.z}, 0.07f, {245, 220, 90, 255}});
        renderer.SubmitVfxBeam({{pt->position.x + 0.38f, pt->position.y + 1.4f, pt->position.z}, {pt->position.x + 0.45f, pt->position.y + 2.25f, pt->position.z}, 0.07f, {245, 220, 90, 255}});
      }
    }
  }

  // Inquisidores (armadura escura + cristal de alerta carmesim/azul)
  for (const auto &inq : inquisitors_) {
    if (inq.hp <= 0.0f)
      continue;
    if (!skipCharacterBlockouts) {
      renderer.SubmitVfxBox(
          {{inq.position.x, inq.position.y + 0.92f, inq.position.z},
           {0.68f, 1.55f, 0.46f},
           {34, 30, 44, 255},
           false});
    }
    const Color alertCol =
        inq.alerted ? Color{255, 55, 75, 255} : Color{80, 165, 255, 255};
    renderer.SubmitVfxOrb(
        {{inq.position.x, inq.position.y + 2.15f, inq.position.z},
         0.14f,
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
