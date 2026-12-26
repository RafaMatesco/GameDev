#include "grimor_heist_app.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace grimor {

GrimorHeistApp::GrimorHeistApp(std::filesystem::path gameRoot)
    : gameRoot_(std::move(gameRoot)) {}

void GrimorHeistApp::AddChat(const std::string &tag, const std::string &msg,
                             Color col) {
  chat_.push_back({tag, msg, col});
  if (chat_.size() > 12)
    chat_.erase(chat_.begin());
}

void GrimorHeistApp::AddPopup(const std::string &msg, Color col) {
  popups_.push_back({msg, col, 2.8f});
  if (popups_.size() > 5)
    popups_.erase(popups_.begin());
}

bool GrimorHeistApp::OnInit(engine::EngineContext &ctx) {
  ctx_ = &ctx;

  if (!db_.LoadFromDirectory(gameRoot_ / "assets" / "data")) {
    std::fprintf(stderr,
                 "[GrimorHeist] Aviso: falha ao carregar assets/data em %s\n",
                 gameRoot_.string().c_str());
    return false;
  }

  magic_.Init(db_);
  sfx_.Init(gameRoot_ / "assets", ctx.audio);
  rigs_.Init(gameRoot_ / "assets", ctx.assets, ctx.renderer);
  worldAssets_.Init(gameRoot_ / "assets", ctx.assets, ctx.renderer);
  hud_.Init(gameRoot_ / "assets");
  magic_.EquipGrimoire(magicState_, 0);
  if (const GrimoireDef *g = magic_.ActiveGrimoire(magicState_)) {
    inv_.equipment.boundGrimoireId = g->id;
  }

  // Carrega save.json se existir (Estágios 9->0, Banco, Grimório, Runas, Bolso Selado)
  if (profile_.Load(gameRoot_ / "save.json", inv_, db_)) {
    for (size_t i = 0; i < db_.Grimoires().size(); ++i) {
      if (db_.Grimoires()[i].id == profile_.boundGrimoireId) {
        magic_.EquipGrimoire(magicState_, static_cast<int>(i));
        break;
      }
    }
    magicState_.slotRunes = profile_.slotRunes;
  } else {
    // Itens iniciais de demonstração no primeiro boot
    if (const ItemDef *it = db_.FindItem("runic_ring"))
      inv_.bag.TryAddItem(*it, 2);
    if (const ItemDef *it = db_.FindItem("mana_potion"))
      inv_.bag.TryAddItem(*it, 3);
    if (const ItemDef *it = db_.FindItem("forbidden_page"))
      inv_.bag.TryAddItem(*it, 1);
    if (const ItemDef *it = db_.FindItem("seal_catalyst"))
      inv_.sealedPouch.TryAddItem(*it, 1);
    if (const ItemDef *it = db_.FindItem("ether_vial"))
      inv_.vehicleTrunk.TryAddItem(*it, 2);
  }

  world_.BuildDistrict(scene_, playerEnt_, vehicleEnt_);

  // Atmosfera noturna/chuvosa de Vespera + Bloom emissivo!
  engine::AtmosphereConfig atm;
  atm.fogColor = Color{11, 14, 24, 255};
  atm.fogStart = 28.0f;
  atm.fogEnd = 115.0f;
  atm.fogDensity = 0.82f;
  atm.ambientFloor = 0.14f;
  ctx.renderer.SetAtmosphere(atm);
  ctx.renderer.SetDirectionalLight(engine::DirectionalLightData{
      Vector3Normalize({0.35f, 0.88f, -0.32f}), Color{135, 160, 220, 255},
      0.42f});
  ctx.renderer.SetBloomEnabled(true, 0.68f, 0.72f);

  camera_.up = {0, 1, 0};
  camera_.fovy = 62.0f;
  camera_.projection = CAMERA_PERSPECTIVE;

  ctx.window.SetCursorLocked(true);
  cursorLocked_ = true;

  AddChat("19:50", "Eclipse do Conselho em 3h", Color{235, 65, 85, 255});
  AddChat("[VESPERA]", "Pressione [K] para controles | [J] Véu | [B] Grimórios",
          Color{155, 200, 255, 255});
  return true;
}

void GrimorHeistApp::ProcessInput(engine::EngineContext &ctx, float) {
  if (IsKeyPressed(KEY_ESCAPE)) {
    if (IsAnyMenuOpen()) {
      inventoryOpen_ = false;
      grimoireScreenOpen_ = false;
      runographerOpen_ = false;
      bankOpen_ = false;
      netMenuOpen_ = false;
      helpOpen_ = false;
      sfx_.PlayUiClose(ctx.audio);
    } else {
      ctx.RequestQuit();
      return;
    }
  }

  if (IsKeyPressed(KEY_TAB)) {
    inventoryOpen_ = !inventoryOpen_;
    grimoireScreenOpen_ = false;
    runographerOpen_ = false;
    bankOpen_ = false;
    helpOpen_ = false;
    if (inventoryOpen_) sfx_.PlayUiOpen(ctx.audio); else sfx_.PlayUiClose(ctx.audio);
  }
  if (IsKeyPressed(KEY_B)) {
    grimoireScreenOpen_ = !grimoireScreenOpen_;
    inventoryOpen_ = false;
    runographerOpen_ = false;
    bankOpen_ = false;
    helpOpen_ = false;
    if (grimoireScreenOpen_) sfx_.PlayUiOpen(ctx.audio); else sfx_.PlayUiClose(ctx.audio);
  }
  if (IsKeyPressed(KEY_R)) {
    runographerOpen_ = !runographerOpen_;
    inventoryOpen_ = false;
    grimoireScreenOpen_ = false;
    bankOpen_ = false;
    helpOpen_ = false;
    if (runographerOpen_) sfx_.PlayUiOpen(ctx.audio); else sfx_.PlayUiClose(ctx.audio);
  }
  if (IsKeyPressed(KEY_N)) {
    netMenuOpen_ = !netMenuOpen_;
    inventoryOpen_ = false;
    grimoireScreenOpen_ = false;
    runographerOpen_ = false;
    bankOpen_ = false;
    helpOpen_ = false;
    if (netMenuOpen_) sfx_.PlayUiOpen(ctx.audio); else sfx_.PlayUiClose(ctx.audio);
  }
  if (IsKeyPressed(KEY_K)) {
    helpOpen_ = !helpOpen_;
    inventoryOpen_ = false;
    grimoireScreenOpen_ = false;
    runographerOpen_ = false;
    bankOpen_ = false;
    if (helpOpen_) sfx_.PlayUiOpen(ctx.audio); else sfx_.PlayUiClose(ctx.audio);
  }

  const bool wantLock = !IsAnyMenuOpen();
  if (wantLock != cursorLocked_) {
    ctx.window.SetCursorLocked(wantLock);
    cursorLocked_ = wantLock;
  }
  if (IsAnyMenuOpen()) {
    if (inventoryOpen_ && IsKeyPressed(KEY_E)) {
      auto &src = vehicleTabCargo_ ? inv_.vehicleCargo : inv_.vehicleTrunk;
      const int moved = inv_.TakeAll(src, inv_.bag, db_);
      if (moved > 0)
        AddPopup("Pegou itens do veículo", Color{165, 235, 75, 255});
    }
    if (inventoryOpen_ && IsKeyPressed(KEY_H)) {
      vehicleTabCargo_ = !vehicleTabCargo_;
    }
    return;
  }

  // Alternar 1ª Pessoa (V) e Trocar Ombro Esquerdo/Direito em 3ª Pessoa (C)
  if (IsKeyPressed(KEY_V)) {
    firstPerson_ = !firstPerson_;
  }
  if (IsKeyPressed(KEY_C)) {
    rightShoulder_ = !rightShoulder_;
  }

  // Alternar Véu (Cidadão <-> Fora-da-Lei)
  if (IsKeyPressed(KEY_J)) {
    if (role_ == PlayerRole::Citizen) {
      role_ = PlayerRole::Outlaw;
      surrendered_ = false;
      AddChat("[VÉU]", "Véu Rúnico ativado — modo Fora-da-Lei!",
              Color{245, 95, 115, 255});
    } else if (!world_.Vault().alarmActive) {
      role_ = PlayerRole::Citizen;
      surrendered_ = false;
      AddChat("[VÉU]", "Véu desativado — modo Cidadão.",
              Color{165, 210, 240, 255});
    } else {
      AddChat("[VÉU]", "Não é possível remover o Véu durante perseguição!",
              Color{255, 175, 65, 255});
    }
  }

  // Mana Skin (F) e Mana Zone / Pulso Anti-Magia (Z)
  if (IsKeyPressed(KEY_F)) {
    magic_.ToggleManaSkin(magicState_);
    sfx_.PlayManaSkin(ctx.audio);
  }
  if (IsKeyPressed(KEY_Z) && world_.ActiveZone() == WorldZone::Vespera) {
    if (const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_)) {
      MagicStepReport zrep{};
      if (magic_.ActivateManaZone(magicState_, pt->position, zrep)) {
        sfx_.PlayManaZone(ctx.audio);
        if (zrep.nullifiedCount > 0) {
          sfx_.PlayAntiMagicNullify(ctx.audio);
          AddPopup("PULSO ANTI-MAGIA: " + std::to_string(zrep.nullifiedCount) +
                       " anulada(s)!",
                   Color{245, 45, 75, 255});
        } else {
          AddPopup("MANA ZONE ATIVADA! (+35% dano / +30% raio)",
                   Color{95, 225, 255, 255});
        }
      }
    }
  }

  // [F9] Simula a chegada do Eclipse do Conselho (conversão sazonal)
  if (IsKeyPressed(KEY_F9)) {
    const int bonus = profile_.TriggerCouncilEclipse(inv_, db_);
    sfx_.PlayEclipseBell(ctx.audio);
    SaveProfile();
    AddChat("[ECLIPSE]",
            "Eclipse do Conselho #" + std::to_string(profile_.eclipseCount) +
                "! +" + std::to_string(bonus) +
                " Essência bônus. Grimórios e Estágio preservados!",
            Color{235, 65, 95, 255});
    AddPopup("ECLIPSE: +" + std::to_string(bonus) + " Essência!",
             Color{235, 75, 115, 255});
    eclipseCountdownSec_ = 10800.0f;
  }

  // Rendição (Q) -> envia ao Claustro de Contenção com Selo Grau I (ruptura rápida!)
  if (IsKeyPressed(KEY_Q) && role_ == PlayerRole::Outlaw && !inVehicle_ &&
      world_.ActiveZone() == WorldZone::Vespera) {
    const int lost = inv_.LoseBagLootOnSurrender(db_);
    saturationLevel_ = 0;
    bountyCount_ = 0;
    AddChat("[RENDIÇÃO]",
            "Mãos ao alto! Saque confiscado ($" + std::to_string(lost) +
                "). Enviado ao Claustro (Selo Grau I).",
            Color{245, 200, 75, 255});
    EnterCloister(1);
    return;
  }

  // Seleção de slots da hotbar (1-6)
  if (IsKeyPressed(KEY_ONE)) activeHotbarSlot_ = 0;
  if (IsKeyPressed(KEY_TWO)) activeHotbarSlot_ = 1;
  if (IsKeyPressed(KEY_THREE)) activeHotbarSlot_ = 2;
  if (IsKeyPressed(KEY_FOUR)) activeHotbarSlot_ = 3;
  if (IsKeyPressed(KEY_FIVE)) {
    // Poção de Mana rápida
    magicState_.mana = std::min(magicState_.maxMana, magicState_.mana + 45.0f);
    AddPopup("+45 Mana", Color{75, 195, 255, 255});
  }
  if (IsKeyPressed(KEY_SIX)) {
    playerHp_ = std::min(playerMaxHp_, playerHp_ + 35.0f);
    AddPopup("+35 Vida", Color{120, 240, 120, 255});
  }

  // Mouse look
  const Vector2 md = GetMouseDelta();
  camYawDeg_ -= md.x * 0.16f;
  camPitchDeg_ = std::clamp(camPitchDeg_ - md.y * 0.14f, -65.0f, 65.0f);
  aiming_ = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);

  // Conjurar feitiço ativo (LMB)
  const bool castPressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
  if (castPressed && !inVehicle_ && !surrendered_ &&
      world_.ActiveZone() == WorldZone::Vespera) {
    if (role_ == PlayerRole::Citizen) {
      AddChat("[AVISO]", "Ative o Véu ([J]) para conjurar em Vespera!",
              Color{255, 200, 80, 255});
    } else if (auto *pt = scene_.Get<engine::Transform3D>(playerEnt_)) {
      const Vector3 aimDir =
          Vector3Normalize(Vector3Subtract(camera_.target, camera_.position));
      const Vector3 castOrigin =
          firstPerson_ ? Vector3Add(camera_.position, Vector3Scale(aimDir, 0.7f))
                       : magicState_.floatingGrimoirePos;
      MagicStepReport rep{};
      if (magic_.CastPlayerSlot(magicState_, activeHotbarSlot_, castOrigin,
                                aimDir, pt->position, rep)) {
        castAnimTimer_ = 0.45f;
        playerYawDeg_ = camYawDeg_;
        if (const GrimoireDef *ag = magic_.ActiveGrimoire(magicState_)) {
          sfx_.PlayCast(ctx.audio, ag->attribute);
          lastCastWasSword_ = (ag->attribute == MagicAttribute::AntiMagic ||
                               ag->attribute == MagicAttribute::Darkness);
        }
        if (rep.spatialTeleported) {
          pt->position = rep.teleportTarget;
          AddPopup("PORTAL ESPACIAL!", Color{95, 245, 255, 255});
        }
        if (rep.nullifiedCount > 0) {
          sfx_.PlayAntiMagicNullify(ctx.audio);
          AddPopup("ANTI-MAGIA: " + std::to_string(rep.nullifiedCount) +
                       " magia(s) anulada(s)!",
                   Color{245, 45, 75, 255});
        }
      }
    }
  }
}

void GrimorHeistApp::FixedUpdate(engine::EngineContext &ctx, float fixedDt) {
  if (IsAnyMenuOpen()) {
    if (auto *cc = scene_.Get<engine::CharacterController>(playerEnt_))
      cc->desiredVelocity = {0, 0, 0};
    if (auto *vc = scene_.Get<engine::VehicleComponent>(vehicleEnt_)) {
      vc->throttleInput = 0.0f;
      vc->steerInput = 0.0f;
    }
    ctx.physics.SyncAndStep(scene_, fixedDt, ctx.events);
    return;
  }

  const float yawRad = camYawDeg_ * DEG2RAD;
  const Vector3 fwd{std::sin(yawRad), 0.0f, std::cos(yawRad)};
  const Vector3 right{-fwd.z, 0.0f, fwd.x};

  if (inVehicle_) {
    if (auto *vc = scene_.Get<engine::VehicleComponent>(vehicleEnt_)) {
      vc->throttleInput =
          (IsKeyDown(KEY_W) ? 1.0f : 0.0f) - (IsKeyDown(KEY_S) ? 1.0f : 0.0f);
      vc->steerInput =
          (IsKeyDown(KEY_A) ? 1.0f : 0.0f) - (IsKeyDown(KEY_D) ? 1.0f : 0.0f);
      vc->handbrake = IsKeyDown(KEY_SPACE);
      vc->maxSpeed = 26.0f * magicState_.speedMultiplier;
    }
  } else {
    if (auto *cc = scene_.Get<engine::CharacterController>(playerEnt_)) {
      Vector3 move{0, 0, 0};
      if (!surrendered_) {
        if (IsKeyDown(KEY_W)) move = Vector3Add(move, fwd);
        if (IsKeyDown(KEY_S)) move = Vector3Subtract(move, fwd);
        if (IsKeyDown(KEY_D)) move = Vector3Add(move, right);
        if (IsKeyDown(KEY_A)) move = Vector3Subtract(move, right);
      }
      if (Vector3LengthSqr(move) > 1e-4f) {
        sprinting_ = IsKeyDown(KEY_LEFT_SHIFT);
        const float baseSpd = (sprinting_ ? 9.5f : 6.0f) *
                              magicState_.speedMultiplier;
        const Vector3 dir = Vector3Normalize(move);
        move = Vector3Scale(dir, baseSpd);
        const float targetYaw = aiming_ ? camYawDeg_
                                        : (std::atan2(dir.x, dir.z) * RAD2DEG);
        float diff = targetYaw - playerYawDeg_;
        while (diff > 180.0f) diff -= 360.0f;
        while (diff < -180.0f) diff += 360.0f;
        playerYawDeg_ += diff * std::clamp(fixedDt * 14.0f, 0.0f, 1.0f);
      } else {
        sprinting_ = false;
        if (aiming_) {
          playerYawDeg_ = camYawDeg_;
        }
      }
      moveSpeedSq_ = move.x * move.x + move.z * move.z;
      playerGrounded_ = cc->grounded;
      cc->desiredVelocity.x = move.x;
      cc->desiredVelocity.z = move.z;
      cc->desiredVelocity.y =
          (!surrendered_ && IsKeyDown(KEY_SPACE) && cc->grounded) ? 7.8f : 0.0f;
    }
  }

  ctx.physics.SyncAndStep(scene_, fixedDt, ctx.events);

  if (inVehicle_) {
    if (const auto *vt = scene_.Get<engine::Transform3D>(vehicleEnt_)) {
      if (auto *pt = scene_.Get<engine::Transform3D>(playerEnt_)) {
        pt->position = vt->position;
      }
    }
  }
}

void GrimorHeistApp::SaveProfile() {
  profile_.magicStage = inv_.magicStage;
  profile_.essenceXp = inv_.essenceXp;
  profile_.purifiedEther = inv_.purifiedEther;
  profile_.boundGrimoireId = inv_.equipment.boundGrimoireId;
  profile_.slotRunes = magicState_.slotRunes;
  profile_.Save(gameRoot_ / "save.json", inv_);
}

void GrimorHeistApp::EnterCloister(int sealGrade) {
  inVehicle_ = false;
  surrendered_ = false;
  role_ = PlayerRole::Citizen;
  magic_.Reset();
  ctx_->physics.ClearWorld();
  world_.BuildContainmentCloister(scene_, playerEnt_, sealGrade);
  vehicleEnt_ = {};
  SaveProfile();
}

void GrimorHeistApp::EnterGrimoireTower() {
  inVehicle_ = false;
  surrendered_ = false;
  role_ = PlayerRole::Citizen;
  magic_.Reset();
  ctx_->physics.ClearWorld();
  world_.BuildGrimoireTower(scene_, playerEnt_);
  vehicleEnt_ = {};
  AddChat("[TORRE]", "Bem-vindo à Torre dos Grimórios (Hub Seguro).",
          Color{195, 145, 255, 255});
}

void GrimorHeistApp::EnterHideout() {
  inVehicle_ = false;
  surrendered_ = false;
  role_ = PlayerRole::Citizen;
  magic_.Reset();
  ctx_->physics.ClearWorld();
  world_.BuildHideout(scene_, playerEnt_, profile_.hideoutTrapsPlaced);
  vehicleEnt_ = {};
  AddChat("[ESCONDERIJO]",
          "Altar de Purificação (100% lucro) e Armadilhas Defensivas.",
          Color{75, 245, 195, 255});
}

void GrimorHeistApp::ReturnToVespera() {
  inVehicle_ = false;
  surrendered_ = false;
  role_ = PlayerRole::Citizen;
  magic_.Reset();
  ctx_->physics.ClearWorld();
  world_.BuildDistrict(scene_, playerEnt_, vehicleEnt_);
  SaveProfile();
  AddChat("[VESPERA]", "Você retornou às ruas sombrias de Vespera.",
          Color{130, 210, 255, 255});
}

void GrimorHeistApp::HandleInteractions(float dt) {
  contextTitle_.clear();
  contextAction_.clear();
  world_.Vault().channeling = false;

  const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_);
  if (!pt)
    return;

  // --- ZONA: CLAUSTRO DE CONTENÇÃO (Ruptura de Selo ativa + Runógrafo)
  if (world_.ActiveZone() == WorldZone::ContainmentCloister) {
    auto &cl = world_.Cloister();
    for (auto &frag : cl.fragments) {
      if (frag.collected)
        continue;
      if (Vector3Distance(pt->position, frag.position) < 2.6f) {
        contextTitle_ = "FRAGMENTO DE MANA";
        contextAction_ = "[E] Drenar Runa de Ruptura";
        if (IsKeyPressed(KEY_E)) {
          frag.collected = true;
          ++cl.runesCollected;
          AddPopup("Runa drenada (" + std::to_string(cl.runesCollected) + "/" +
                       std::to_string(cl.runesRequired) + ")",
                   Color{90, 230, 255, 255});
        }
        return;
      }
    }
    if (Vector3Distance(pt->position, cl.pillarPos) < 3.4f) {
      contextTitle_ = "PILAR DE CONTENÇÃO";
      contextAction_ = (cl.runesCollected >= cl.runesRequired)
                           ? "[E] Romper Selo e Sair!"
                           : "Colete mais runas no salão";
      if (IsKeyPressed(KEY_E) && cl.runesCollected >= cl.runesRequired) {
        ++profile_.sealedBreaksCompleted;
        const int lv = profile_.AddEssence(180);
        inv_.magicStage = profile_.magicStage;
        inv_.essenceXp = profile_.essenceXp;
        if (lv > 0)
          AddPopup("ESTÁGIO DE MAGIA -> Estágio " + std::to_string(inv_.magicStage),
                   Color{210, 120, 255, 255});
        AddPopup("SELO ROMPIDO! Liberdade restaurada!", Color{165, 235, 75, 255});
        ReturnToVespera();
      }
      return;
    }
    if (Vector3Distance(pt->position, cl.runographerPos) < 3.2f) {
      contextTitle_ = "NPC RUNÓGRAFO";
      contextAction_ = "[E] Mana Method / Fiança";
      if (IsKeyPressed(KEY_E))
        runographerOpen_ = true;
      return;
    }
    return;
  }

  // --- ZONA: TORRE DOS GRIMÓRIOS (Hub Seguro)
  if (world_.ActiveZone() == WorldZone::GrimoireTower) {
    if (Vector3Distance(pt->position, world_.BankPos()) < 3.2f) {
      contextTitle_ = "BANCO DA TORRE";
      contextAction_ = "[E] Depositar / Sacar Éter";
      if (IsKeyPressed(KEY_E))
        bankOpen_ = true;
      return;
    }
    if (Vector3Distance(pt->position, world_.LecternPos()) < 3.2f) {
      contextTitle_ = "PEDESTAL DOS GRIMÓRIOS";
      contextAction_ = "[E] Trocar Grimório (8 Atributos)";
      if (IsKeyPressed(KEY_E))
        grimoireScreenOpen_ = true;
      return;
    }
    if (Vector3Distance(pt->position, world_.Cloister().runographerPos) < 3.2f) {
      contextTitle_ = "RUNÓGRAFO";
      contextAction_ = "[E] Mana Method / Cosméticos";
      if (IsKeyPressed(KEY_E))
        runographerOpen_ = true;
      return;
    }
    if (Vector3Distance(pt->position, world_.TowerPortalPos()) < 3.2f) {
      contextTitle_ = "PORTAL DE VESPERA";
      contextAction_ = "[E] Sair para a Cidade";
      if (IsKeyPressed(KEY_E))
        ReturnToVespera();
      return;
    }
    return;
  }

  // --- ZONA: ESCONDERIJO (Altar de Purificação 100% + Armadilhas Defensivas)
  if (world_.ActiveZone() == WorldZone::Hideout) {
    auto &hd = world_.Hideout();
    if (Vector3Distance(pt->position, hd.altarPos) < 3.4f) {
      contextTitle_ = "ALTAR DE PURIFICAÇÃO (100%)";
      contextAction_ =
          (inv_.markedEther > 0) ? "[E] Purificar Éter Marcado"
                                 : "[E] Posicionar Armadilha Defensiva";
      if (IsKeyPressed(KEY_E)) {
        if (inv_.markedEther > 0) {
          const int gained = inv_.markedEther;
          inv_.purifiedEther += gained;
          const int lv = profile_.AddEssence(gained / 6);
          inv_.magicStage = profile_.magicStage;
          inv_.essenceXp = profile_.essenceXp;
          inv_.markedEther = 0;
          saturationLevel_ = 0;
          if (lv > 0)
            AddPopup("ESTÁGIO -> " + std::to_string(inv_.magicStage) + "!",
                     Color{210, 120, 255, 255});
          AddPopup("PURIFICADO 100%: +$" + std::to_string(gained) + " Éter",
                   Color{75, 245, 195, 255});
          SaveProfile();
        } else if (profile_.hideoutTrapsPlaced < 6) {
          ++profile_.hideoutTrapsPlaced;
          hd.defensiveTraps.push_back(
              {-5.0f + static_cast<float>(profile_.hideoutTrapsPlaced - 1) * 2.0f,
               0.1f, 2.5f});
          AddPopup("Armadilha Defensiva ativada!", Color{255, 145, 55, 255});
          SaveProfile();
        }
      }
      return;
    }
    if (Vector3Distance(pt->position, hd.exitPortalPos) < 3.2f) {
      contextTitle_ = "SAÍDA DO ESCONDERIJO";
      contextAction_ = "[E] Retornar a Vespera";
      if (IsKeyPressed(KEY_E))
        ReturnToVespera();
      return;
    }
    return;
  }

  // --- ZONA: VESPERA
  const auto *vt = scene_.Get<engine::Transform3D>(vehicleEnt_);
  if (!vt)
    return;

  // 1. Sair do veículo
  if (inVehicle_) {
    contextTitle_ = "FUKUROU RUNIC";
    contextAction_ = "[E] Sair do Veículo";
    if (IsKeyPressed(KEY_E)) {
      inVehicle_ = false;
      if (auto *ptMut = scene_.Get<engine::Transform3D>(playerEnt_)) {
        ptMut->position = Vector3Add(vt->position, {2.2f, 0.4f, 0.0f});
      }
    }
    return;
  }

  // Portal da Torre dos Grimórios, Esconderijo e Bastilha (Turno Inquisidor)
  if (Vector3Distance(pt->position, world_.TowerPortalPos()) < 3.2f) {
    contextTitle_ = "TORRE DOS GRIMÓRIOS";
    contextAction_ = "[E] Entrar no Hub Seguro";
    if (IsKeyPressed(KEY_E)) {
      EnterGrimoireTower();
      return;
    }
  }
  if (Vector3Distance(pt->position, world_.HideoutPortalPos()) < 3.2f) {
    contextTitle_ = "ESCONDERIJO";
    contextAction_ = "[E] Entrar (Altar 100% Purificação)";
    if (IsKeyPressed(KEY_E)) {
      EnterHideout();
      return;
    }
  }
  if (Vector3Distance(pt->position, world_.BastilleGatePos()) < 3.2f) {
    contextTitle_ = "BASTILHA DA ORDEM";
    contextAction_ = (role_ == PlayerRole::Inquisitor)
                         ? "[E] Encerrar Turno de Inquisidor"
                         : "[E] Assumir Turno de Inquisidor";
    if (IsKeyPressed(KEY_E)) {
      if (role_ == PlayerRole::Inquisitor) {
        role_ = PlayerRole::Citizen;
        AddChat("[ORDEM]", "Turno de Inquisidor encerrado.",
                Color{150, 195, 255, 255});
      } else {
        role_ = PlayerRole::Inquisitor;
        const int promo = profile_.AddInquisitorXp(120);
        if (promo > 0) {
          AddPopup("PATENTE DA ORDEM: " +
                       std::string(profile_.InquisitorRankName()),
                   Color{110, 185, 255, 255});
        }
        AddChat("[ORDEM]",
                "Turno de Inquisidor ativo (" +
                    std::string(profile_.InquisitorRankName()) + ")!",
                Color{110, 185, 255, 255});
        SaveProfile();
      }
      return;
    }
  }

  // 2. Entrar no veículo
  if (Vector3Distance(pt->position, vt->position) < 3.5f) {
    contextTitle_ = "FUKUROU RUNIC";
    contextAction_ = "[E] Dirigir  |  [TAB] Baú";
    if (IsKeyPressed(KEY_E)) {
      inVehicle_ = true;
      surrendered_ = false;
      return;
    }
  }

  // 3. Cofre do Empório
  if (Vector3Distance(pt->position, world_.Vault().position) < 4.2f) {
    auto &v = world_.Vault();
    if (v.sealed) {
      contextTitle_ = "SELO DO EMPÓRIO";
      contextAction_ = "[Segure E] Canalizar Ruptura";
      if (IsKeyDown(KEY_E) && role_ == PlayerRole::Outlaw) {
        v.channeling = true;
        v.alarmActive = true;
        v.channelProgress += dt * 0.45f;
        if (v.channelProgress >= 1.0f) {
          v.sealed = false;
          v.channelProgress = 0.0f;
          sfx_.PlayVaultBreak(ctx_->audio);
          AddChat("[ASSALTO]", "Selo do Empório rompido! Pegue os Cilindros!",
                  Color{165, 235, 75, 255});
        }
      } else {
        v.channelProgress = std::max(0.0f, v.channelProgress - dt * 0.6f);
      }
    } else if (v.remainingCanisters > 0) {
      contextTitle_ = "CILINDROS DE MANA BRUTA";
      contextAction_ = "[Segure E] Pegar Carga";
      if (IsKeyDown(KEY_E)) {
        v.channeling = true;
        v.channelProgress += dt * 0.65f;
        if (v.channelProgress >= 1.0f) {
          v.channelProgress = 0.0f;
          --v.remainingCanisters;
          sfx_.PlayExtract(ctx_->audio);
          saturationLevel_ = std::min(5, saturationLevel_ + 1);
          const int mult = 100 + saturationLevel_ * 50;
          const int gain = (1800 * mult) / 100;
          inv_.markedEther += gain;
          if (const ItemDef *can = db_.FindItem("mana_canister")) {
            if (!inv_.vehicleCargo.TryAddItem(*can, 1))
              inv_.bag.TryAddItem(*can, 1);
          }
          AddPopup("+" + std::to_string(gain) + " Éter Marcado (lvl." +
                       std::to_string(saturationLevel_) + ")",
                   Color{165, 235, 75, 255});
        }
      } else {
        v.channelProgress = std::max(0.0f, v.channelProgress - dt * 0.8f);
      }
    }
  }

  // 3b. Cofre Lendário com Selo Abissal (exige Grimório de Estágio Arcano!)
  if (Vector3Distance(pt->position, world_.AbyssalVault().position) < 4.2f &&
      !world_.AbyssalVault().looted) {
    auto &av = world_.AbyssalVault();
    const GrimoireDef *ag = magic_.ActiveGrimoire(magicState_);
    const bool isArcane = (ag && ag->isArcaneStage);
    contextTitle_ = "COFRE LENDÁRIO — SELO ABISSAL";
    contextAction_ =
        isArcane ? "[E] Romper Selo Abissal (Arcano!)"
                 : "Requer Estágio Arcano (Anti-Magia/Espacial/Escuridão)";
    if (IsKeyPressed(KEY_E) && isArcane && role_ == PlayerRole::Outlaw) {
      av.sealed = false;
      av.looted = true;
      world_.Vault().alarmActive = true;
      saturationLevel_ = std::min(5, saturationLevel_ + 2);
      inv_.markedEther += 4500;
      if (const ItemDef *pg = db_.FindItem("forbidden_page"))
        inv_.bag.TryAddItem(*pg, 1);
      sfx_.PlayVaultBreak(ctx_->audio);
      AddChat("[ARCANO]",
              "Selo Abissal rompido com " + ag->displayName + "! +$4.500 Éter!",
              Color{235, 55, 95, 255});
      AddPopup("SELO ABISSAL ROMPIDO! +$4.500 Éter", Color{235, 65, 105, 255});
    }
  }

  // 4. Receptadores ($) espalhados por Vespera
  for (const auto &fp : world_.FencePositions()) {
    if (Vector3Distance(pt->position, fp) < 3.6f) {
      contextTitle_ = "RECEPTADOR ($)";
      contextAction_ = "[E] Vender Saque & Éter Marcado";
      if (IsKeyPressed(KEY_E)) {
        const int bagVal = inv_.bag.TotalValue(db_);
        const int cargoVal = inv_.vehicleCargo.TotalValue(db_);
        const int total = inv_.markedEther + bagVal + cargoVal;
        if (total > 0) {
          const int payout = static_cast<int>(total * 0.85f);
          inv_.purifiedEther += payout;
          const int lv = profile_.AddEssence(payout / 8);
          inv_.magicStage = profile_.magicStage;
          inv_.essenceXp = profile_.essenceXp;
          inv_.markedEther = 0;
          inv_.bag.Clear();
          inv_.vehicleCargo.Clear();
          saturationLevel_ = 0;
          if (lv > 0) {
            AddPopup("ESTÁGIO DE MAGIA -> Estágio " +
                         std::to_string(inv_.magicStage) + "!",
                     Color{210, 120, 255, 255});
          }
          AddPopup("+" + std::to_string(payout) + " Éter Purificado",
                   Color{75, 245, 145, 255});
          sfx_.PlaySell(ctx_->audio);
          SaveProfile();
        }
      }
      break;
    }
  }
}

void GrimorHeistApp::Update(engine::EngineContext &ctx, float dt) {
  elapsedSec_ += dt;
  castAnimTimer_ = std::max(0.0f, castAnimTimer_ - dt);
  eclipseCountdownSec_ = std::max(0.0f, eclipseCountdownSec_ - dt);
  if (eclipseCountdownSec_ <= 0.0f) {
    const int bonus = profile_.TriggerCouncilEclipse(inv_, db_);
    sfx_.PlayEclipseBell(ctx.audio);
    SaveProfile();
    AddChat("[ECLIPSE]",
            "Eclipse do Conselho! +" + std::to_string(bonus) + " Essência!",
            Color{235, 65, 95, 255});
    eclipseCountdownSec_ = 10800.0f;
  }

  // Atualiza popups
  for (size_t i = popups_.size(); i > 0; --i) {
    popups_[i - 1].life -= dt;
    if (popups_[i - 1].life <= 0.0f)
      popups_.erase(popups_.begin() + static_cast<ptrdiff_t>(i - 1));
  }

  if (IsAnyMenuOpen())
    return;

  HandleInteractions(dt);

  const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_);
  const Vector3 playerPos = pt ? pt->position : Vector3{0, 0, 0};

  const float yawRad = camYawDeg_ * DEG2RAD;
  const Vector3 fwd{std::sin(yawRad), 0.0f, std::cos(yawRad)};
  const Vector3 right{-fwd.z, 0.0f, fwd.x};

  world_.SyncInquisitorBuffers(inqPosBuf_, inqHpBuf_);
  MagicStepReport rep{};
  magic_.Step(dt, magicState_, playerPos, right, fwd, ctx.physics, inqPosBuf_,
              inqHpBuf_, world_.Vault().position, world_.Vault().sealed, rep);
  world_.ApplyInquisitorHps(inqHpBuf_, popups_);

  if (rep.vaultSealDamage > 0.0f && world_.Vault().sealed) {
    world_.Vault().alarmActive = true;
    world_.Vault().sealHp -= rep.vaultSealDamage;
    sfx_.PlayHit(ctx.audio);
    if (world_.Vault().sealHp <= 0.0f) {
      world_.Vault().sealed = false;
      sfx_.PlayVaultBreak(ctx.audio);
      AddChat("[ASSALTO]", "Selo do Empório destruído por magia!",
              Color{165, 235, 75, 255});
    }
  }

  if (rep.inquisitorsHit > 0) {
    sfx_.PlayHit(ctx.audio);
  }

  if (rep.playerDamageTaken > 0.0f) {
    sfx_.PlayHit(ctx.audio);
    playerHp_ -= rep.playerDamageTaken;
    if (playerHp_ <= 0.0f) {
      playerHp_ = playerMaxHp_;
      inv_.OnDeathClearVulnerable();
      const int grade = (bountyCount_ >= 3) ? 3 : 2;
      saturationLevel_ = 0;
      bountyCount_ = 0;
      AddChat("[CAPTURA]",
              "Você caiu! Enviado ao Claustro (Selo Grau " +
                  std::to_string(grade) + "). Grimório e Bolso Selado intactos.",
              Color{245, 85, 95, 255});
      EnterCloister(grade);
      return;
    }
  }

  world_.StepWorld(dt, playerPos, inVehicle_, role_, saturationLevel_,
                   bountyCount_, surrendered_, magic_, popups_, chat_);

  const GrimoireDef *ag = magic_.ActiveGrimoire(magicState_);
  net_.Tick(dt, "Vespera_Mage", playerPos, camYawDeg_, playerHp_, playerMaxHp_,
            role_, ag ? ag->attribute : MagicAttribute::Fire,
            magicState_.manaZoneActive, chat_);
}

void GrimorHeistApp::UpdateCamera(float dt) {
  const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_);
  const auto *vt = scene_.Get<engine::Transform3D>(vehicleEnt_);
  const Vector3 basePos =
      (inVehicle_ && vt) ? vt->position : (pt ? pt->position : Vector3{0, 0, 0});

  const float targetShoulder = rightShoulder_ ? 1.0f : -1.0f;
  shoulderBlend_ +=
      (targetShoulder - shoulderBlend_) * std::clamp(dt * 12.0f, 0.0f, 1.0f);

  const float yawRad = camYawDeg_ * DEG2RAD;
  const float pitchRad = camPitchDeg_ * DEG2RAD;
  const Vector3 lookDir{std::cos(pitchRad) * std::sin(yawRad),
                        std::sin(pitchRad),
                        std::cos(pitchRad) * std::cos(yawRad)};
  const Vector3 right{std::cos(yawRad), 0.0f, -std::sin(yawRad)};

  if (inVehicle_) {
    camera_.fovy = 68.0f;
    const Vector3 focus = Vector3Add(basePos, {0.0f, 1.7f, 0.0f});
    camera_.position =
        Vector3Add(focus, Vector3Add(Vector3Scale(lookDir, -7.2f), {0, 1.2f, 0}));
    camera_.target = Vector3Add(focus, Vector3Scale(lookDir, 6.0f));
  } else if (firstPerson_) {
    // Primeira Pessoa (1P)
    camera_.fovy = aiming_ ? 50.0f : 72.0f;
    camera_.position = Vector3Add(basePos, {0.0f, 1.62f, 0.0f});
    camera_.target = Vector3Add(camera_.position, lookDir);
  } else {
    // Terceira Pessoa (3P) com troca suave de ombro Direito / Esquerdo!
    camera_.fovy = aiming_ ? 48.0f : 62.0f;
    const float backDist = aiming_ ? 2.4f : 4.2f;
    const float sideOffset = (aiming_ ? 0.82f : 0.65f) * shoulderBlend_;
    const Vector3 shoulderAnchor = Vector3Add(
        basePos, Vector3Add({0.0f, 1.62f, 0.0f}, Vector3Scale(right, sideOffset)));
    camera_.position =
        Vector3Subtract(shoulderAnchor, Vector3Scale(lookDir, backDist));
    if (camera_.position.y < 0.35f)
      camera_.position.y = 0.35f;
    camera_.target = Vector3Add(shoulderAnchor, Vector3Scale(lookDir, 18.0f));
  }
}

void GrimorHeistApp::LateUpdate(engine::EngineContext &, float dt, float) {
  UpdateCamera(dt);
}

void GrimorHeistApp::Render(engine::EngineContext &ctx, float) {
  const int sw = GetScreenWidth();
  const int sh = GetScreenHeight();
  const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_);
  const Vector3 playerPos = pt ? pt->position : Vector3{0, 0, 0};

  ctx.renderer.BeginPostProcess(sw, sh);
  ctx.renderer.BeginScene(camera_, Color{10, 12, 20, 255}, sw, sh);

  const bool useRealRigs = rigs_.IsReady();
  const bool useRealWorld = worldAssets_.IsReady();
  world_.SubmitSceneVisuals(ctx.renderer, scene_, playerEnt_, vehicleEnt_,
                            inVehicle_, firstPerson_, role_, surrendered_,
                            profile_.cloakStyleIdx, useRealRigs, useRealWorld);
  if (useRealWorld) {
    worldAssets_.SubmitZoneScenery(ctx.renderer, ctx.assets,
                                   world_.ActiveZone());
    for (const auto &l : world_.Lamps()) {
      worldAssets_.SubmitLamp(ctx.renderer, ctx.assets, l.pos, l.color);
    }
    if (world_.ActiveZone() == WorldZone::Vespera) {
      // Veículo Fukurou Runic 3D
      if (const auto *vt = scene_.Get<engine::Transform3D>(vehicleEnt_)) {
        worldAssets_.SubmitVehicle(ctx.renderer, ctx.assets, vt->position,
                                   vt->rotationDeg.y);
      }
      // Cilindros de Mana Bruta 3D no Cofre do Empório
      for (int c = 0; c < world_.Vault().remainingCanisters; ++c) {
        const Vector3 cp{world_.Vault().position.x + (c - 1) * 0.75f, 0.0f,
                         world_.Vault().position.z};
        worldAssets_.SubmitManaCanister(ctx.renderer, ctx.assets, cp);
      }
      // Obelisco do Cofre Lendário Abissal
      worldAssets_.SubmitAbyssalVault(ctx.renderer, ctx.assets,
                                      world_.AbyssalVault().position,
                                      world_.AbyssalVault().sealed,
                                      world_.AbyssalVault().looted);
      // Portais Rúnicos 3D (Torre dos Grimórios, Esconderijo, Bastilha)
      worldAssets_.SubmitPortal(ctx.renderer, ctx.assets,
                                world_.TowerPortalPos(), 0.0f,
                                {155, 95, 255, 255});
      worldAssets_.SubmitPortal(ctx.renderer, ctx.assets,
                                world_.HideoutPortalPos(), 0.0f,
                                {75, 245, 195, 255});
      worldAssets_.SubmitPortal(ctx.renderer, ctx.assets,
                                world_.BastilleGatePos(), 0.0f,
                                {245, 65, 85, 255});
    } else if (world_.ActiveZone() == WorldZone::GrimoireTower) {
      worldAssets_.SubmitPortal(ctx.renderer, ctx.assets,
                                world_.TowerPortalPos(), 0.0f,
                                {80, 235, 255, 255});
      // Grimório flutuante sobre o pedestal da Torre
      worldAssets_.SubmitFloatingGrimoire(
          ctx.renderer, ctx.assets,
          Vector3Add(world_.LecternPos(), {0.0f, 1.95f, 0.0f}),
          elapsedSec_ * 35.0f, elapsedSec_, {195, 95, 255, 255});
    } else if (world_.ActiveZone() == WorldZone::Hideout) {
      worldAssets_.SubmitPortal(ctx.renderer, ctx.assets,
                                world_.Hideout().exitPortalPos, 0.0f,
                                {80, 210, 255, 255});
    }
  }
  if (useRealRigs) {
    // 1. Jogador 3D animado com roupa modular (Ranger ou Peasant no Claustro) + arma em hand_r
    if (!inVehicle_ && !firstPerson_) {
      const Color cloakPalette[5] = {
          {235, 238, 250, 255}, // Tonalidade neutra (preserva textura original)
          {240, 125, 140, 255}, // Carmesim
          {130, 175, 255, 255}, // Safira
          {125, 235, 185, 255}, // Esmeralda
          {250, 215, 130, 255}, // Dourado
      };
      const bool inCloister =
          (world_.ActiveZone() == WorldZone::ContainmentCloister);
      const Color outfitTint =
          inCloister ? Color{255, 165, 110, 255}
                     : cloakPalette[std::clamp(profile_.cloakStyleIdx, 0, 4)];
      CharAnimClip pClip = CharAnimClip::Idle;
      if (castAnimTimer_ > 0.0f) {
        pClip = lastCastWasSword_ ? CharAnimClip::SwordSlash : CharAnimClip::Cast;
      } else if (world_.Vault().channeling) {
        pClip = CharAnimClip::Interact;
      } else if (!playerGrounded_) {
        pClip = CharAnimClip::Jump;
      } else if (moveSpeedSq_ > 0.25f) {
        pClip = sprinting_ ? CharAnimClip::Sprint : CharAnimClip::Jog;
      }
      const GrimoireDef *ag = magic_.ActiveGrimoire(magicState_);
      const bool useSword =
          (ag && (ag->attribute == MagicAttribute::AntiMagic ||
                  ag->attribute == MagicAttribute::Darkness));
      const Color wepTint = ag ? ag->emissiveColor : WHITE;
      rigs_.SubmitPlayer(ctx.renderer, ctx.assets, playerPos, playerYawDeg_,
                         pClip, elapsedSec_, inCloister, outfitTint, useSword,
                         wepTint);
    }

    // 2. Inquisidores 3D animados (com Cajado rúnico em hand_r)
    for (size_t i = 0; i < world_.Inquisitors().size(); ++i) {
      const auto &inq = world_.Inquisitors()[i];
      if (inq.hp <= 0.0f)
        continue;
      CharAnimClip iClip = CharAnimClip::Walk;
      if (inq.alerted) {
        iClip = (inq.castCooldown > 1.25f) ? CharAnimClip::Cast
                                           : CharAnimClip::Jog;
      }
      rigs_.SubmitMaleNpc(ctx.renderer, ctx.assets, inq.position, inq.yawDeg,
                          iClip, elapsedSec_ + static_cast<float>(i) * 0.37f,
                          false, Color{165, 155, 200, 255}, true);
    }

    // 3. NPC Runógrafo 3D animado (no Claustro e na Torre dos Grimórios)
    if (world_.ActiveZone() == WorldZone::ContainmentCloister ||
        world_.ActiveZone() == WorldZone::GrimoireTower) {
      rigs_.SubmitMaleNpc(ctx.renderer, ctx.assets,
                          world_.Cloister().runographerPos, 35.0f,
                          CharAnimClip::Talk, elapsedSec_, true,
                          Color{205, 170, 245, 255}, false);
    }

    // 4. Peers Remotos (Multiplayer) com rig 3D animado
    for (size_t i = 0; i < net_.RemotePlayers().size(); ++i) {
      const auto &rp = net_.RemotePlayers()[i];
      const Color tint = (rp.role == PlayerRole::Inquisitor)
                             ? Color{160, 150, 225, 255}
                             : Color{145, 215, 245, 255};
      rigs_.SubmitMaleNpc(ctx.renderer, ctx.assets, rp.position, rp.yawDeg,
                          CharAnimClip::Idle,
                          elapsedSec_ + static_cast<float>(i) * 0.5f, false,
                          tint, true);
    }
  }
  if (world_.ActiveZone() != WorldZone::ContainmentCloister) {
    magic_.SubmitVisuals(ctx.renderer, magicState_, playerPos, firstPerson_,
                         useRealWorld);
    if (useRealWorld && !firstPerson_) {
      if (const GrimoireDef *ag = magic_.ActiveGrimoire(magicState_)) {
        worldAssets_.SubmitFloatingGrimoire(
            ctx.renderer, ctx.assets, magicState_.floatingGrimoirePos,
            playerYawDeg_, elapsedSec_, ag->emissiveColor);
      }
    }
  }
  net_.SubmitRemoteVisuals(ctx.renderer, useRealRigs);

  ctx.renderer.ExecuteScenePasses();
  ctx.renderer.EndPostProcess();
}

void GrimorHeistApp::RenderOverlay(engine::EngineContext &) {
  const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_);
  const auto *vt = scene_.Get<engine::Transform3D>(vehicleEnt_);
  const auto *vc = scene_.Get<engine::VehicleComponent>(vehicleEnt_);

  HudContext hctx;
  hctx.screenW = GetScreenWidth();
  hctx.screenH = GetScreenHeight();
  hctx.fps = GetFPS();
  hctx.camera = camera_;
  hctx.playerPos = pt ? pt->position : Vector3{0, 0, 0};
  hctx.cameraYawDeg = camYawDeg_;
  hctx.playerHp = playerHp_;
  hctx.playerMaxHp = playerMaxHp_;
  hctx.inVehicle = inVehicle_;
  hctx.vehicleSpeedKmh = vc ? vc->currentSpeed * 3.6f : 0.0f;
  hctx.firstPerson = firstPerson_;
  hctx.rightShoulder = rightShoulder_;
  hctx.role = role_;
  hctx.surrendered = surrendered_;
  hctx.saturationLevel = saturationLevel_;
  hctx.bountyCount = bountyCount_;
  hctx.activeHotbarSlot = activeHotbarSlot_;
  hctx.inventoryOpen = inventoryOpen_;
  hctx.grimoireScreenOpen = grimoireScreenOpen_;
  hctx.runographerOpen = runographerOpen_;
  hctx.bankOpen = bankOpen_;
  hctx.netMenuOpen = netMenuOpen_;
  hctx.helpOpen = helpOpen_;
  hctx.vehicleTabCargo = vehicleTabCargo_;
  hctx.netConnected = net_.IsConnected();
  hctx.netIsHost = net_.IsHost();
  hctx.netPort = net_.LocalPort();
  hctx.inquisitorRankName = profile_.InquisitorRankName();
  hctx.squad = net_.BuildSquadList("Vespera_Mage", playerHp_, playerMaxHp_);
  hctx.bankEther = profile_.bankEther;
  hctx.essenceXp = profile_.essenceXp;
  hctx.nextStageEssence = profile_.EssenceForNextStage();
  hctx.cloakStyleIdx = profile_.cloakStyleIdx;
  hctx.contextTitle = contextTitle_;
  hctx.contextAction = contextAction_;
  hctx.showSurrenderPrompt =
      world_.IsAnyInquisitorDemandingSurrender(hctx.playerPos, role_) &&
      !inVehicle_ && !surrendered_;
  hctx.timeSec = elapsedSec_;

  const HudActions act =
      hud_.Render(hctx, db_, magicState_, inv_, world_, popups_, chat_,
                  vt ? vt->position : Vector3{0, 0, 0});
  if (act.closeInventory)
    inventoryOpen_ = false;
  if (act.takeAllFromVehicle) {
    auto &src = vehicleTabCargo_ ? inv_.vehicleCargo : inv_.vehicleTrunk;
    inv_.TakeAll(src, inv_.bag, db_);
  }
  if (act.selectGrimoireIdx >= 0) {
    magic_.EquipGrimoire(magicState_, act.selectGrimoireIdx);
    if (const GrimoireDef *g = magic_.ActiveGrimoire(magicState_)) {
      inv_.equipment.boundGrimoireId = g->id;
      sfx_.PlayUiEquip(ctx_->audio);
      AddChat("[GRIMÓRIO]", "Equipado: " + g->displayName, g->emissiveColor);
      SaveProfile();
    }
    grimoireScreenOpen_ = false;
  }
  if (act.assignRuneSlot >= 0 && act.assignRuneSlot < 4) {
    magicState_.slotRunes[static_cast<size_t>(act.assignRuneSlot)] =
        act.assignRuneId;
    sfx_.PlayUiEquip(ctx_->audio);
    SaveProfile();
  }
  if (act.setCloakStyleIdx >= 0) {
    profile_.cloakStyleIdx = act.setCloakStyleIdx;
    sfx_.PlayUiClick(ctx_->audio);
    SaveProfile();
  }
  if (act.payCloisterBail &&
      world_.ActiveZone() == WorldZone::ContainmentCloister) {
    const int cost = world_.Cloister().bailCostEther;
    if (inv_.purifiedEther >= cost) {
      inv_.purifiedEther -= cost;
      runographerOpen_ = false;
      sfx_.PlaySell(ctx_->audio);
      AddPopup("Fiança paga ($" + std::to_string(cost) + ")!",
               Color{165, 235, 75, 255});
      ReturnToVespera();
    } else {
      sfx_.PlayUiError(ctx_->audio);
      AddPopup("Éter insuficiente para fiança!", Color{245, 75, 85, 255});
    }
  }
  if (act.bankDelta > 0) {
    const int amt = std::min(act.bankDelta, inv_.purifiedEther);
    inv_.purifiedEther -= amt;
    profile_.bankEther += amt;
    SaveProfile();
  } else if (act.bankDelta < 0) {
    const int amt = std::min(-act.bankDelta, profile_.bankEther);
    profile_.bankEther -= amt;
    inv_.purifiedEther += amt;
    SaveProfile();
  }
  if (act.startHost) {
    if (net_.StartHost(7777)) {
      AddChat("[REDE]", "Host UDP iniciado na porta 7777!",
              Color{75, 245, 165, 255});
    }
  } else if (act.joinLocalhost) {
    if (net_.JoinHost("127.0.0.1", 7777)) {
      AddChat("[REDE]", "Conectado ao host 127.0.0.1:7777!",
              Color{95, 215, 255, 255});
      net_.SendChat("Vespera_Mage", "Entrou no esquadrão!");
    }
  } else if (act.disconnectNet) {
    net_.Stop();
    AddChat("[REDE]", "Desconectado da sessão.", Color{245, 165, 80, 255});
  }
}

void GrimorHeistApp::OnShutdown(engine::EngineContext &ctx) {
  net_.Stop();
  SaveProfile();
  ctx.window.SetCursorLocked(false);
  hud_.Shutdown();
  worldAssets_.Shutdown(ctx.assets);
  rigs_.Shutdown(ctx.assets);
  magic_.Reset();
}

} // namespace grimor
