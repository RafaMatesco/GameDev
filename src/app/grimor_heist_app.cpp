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
  magic_.EquipGrimoire(magicState_, 0);
  if (const GrimoireDef *g = magic_.ActiveGrimoire(magicState_)) {
    inv_.equipment.boundGrimoireId = g->id;
  }

  // Itens iniciais de demonstração na Bolsa, Bolso Selado e Baú do Veículo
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
      helpOpen_ = false;
    } else {
      ctx.RequestQuit();
      return;
    }
  }

  if (IsKeyPressed(KEY_TAB)) {
    inventoryOpen_ = !inventoryOpen_;
    grimoireScreenOpen_ = false;
    helpOpen_ = false;
  }
  if (IsKeyPressed(KEY_B)) {
    grimoireScreenOpen_ = !grimoireScreenOpen_;
    inventoryOpen_ = false;
    helpOpen_ = false;
  }
  if (IsKeyPressed(KEY_K)) {
    helpOpen_ = !helpOpen_;
    inventoryOpen_ = false;
    grimoireScreenOpen_ = false;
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

  // Mana Skin (F)
  if (IsKeyPressed(KEY_F)) {
    magic_.ToggleManaSkin(magicState_);
  }

  // Rendição (Q)
  if (IsKeyPressed(KEY_Q) && role_ == PlayerRole::Outlaw && !inVehicle_) {
    surrendered_ = !surrendered_;
    if (surrendered_) {
      const int lost = inv_.LoseBagLootOnSurrender(db_);
      saturationLevel_ = 0;
      bountyCount_ = 0;
      world_.Vault().alarmActive = false;
      AddChat("[RENDIÇÃO]",
              "Mãos ao alto! Saque da bolsa confiscado ($" +
                  std::to_string(lost) + "). Grimório e Bolso Selado intactos.",
              Color{245, 200, 75, 255});
    }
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

  // Conjurar feitiço ativo (LMB ou teclas 1-4 se Fora-da-Lei)
  const bool castPressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
  if (castPressed && !inVehicle_ && !surrendered_) {
    if (role_ == PlayerRole::Citizen) {
      AddChat("[AVISO]", "Ative o Véu ([J]) para conjurar em Vespera!",
              Color{255, 200, 80, 255});
    } else if (const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_)) {
      const Vector3 aimDir =
          Vector3Normalize(Vector3Subtract(camera_.target, camera_.position));
      const Vector3 castOrigin =
          firstPerson_ ? Vector3Add(camera_.position, Vector3Scale(aimDir, 0.7f))
                       : magicState_.floatingGrimoirePos;
      MagicStepReport rep{};
      if (magic_.CastPlayerSlot(magicState_, activeHotbarSlot_, castOrigin,
                                aimDir, pt->position, rep)) {
        if (rep.nullifiedCount > 0) {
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
        if (IsKeyDown(KEY_D)) move = Vector3Subtract(move, right);
        if (IsKeyDown(KEY_A)) move = Vector3Add(move, right);
      }
      if (Vector3LengthSqr(move) > 1e-4f) {
        const float baseSpd = (IsKeyDown(KEY_LEFT_SHIFT) ? 9.5f : 6.0f) *
                              magicState_.speedMultiplier;
        move = Vector3Scale(Vector3Normalize(move), baseSpd);
      }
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

void GrimorHeistApp::HandleInteractions(float dt) {
  contextTitle_.clear();
  contextAction_.clear();
  world_.Vault().channeling = false;

  const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_);
  const auto *vt = scene_.Get<engine::Transform3D>(vehicleEnt_);
  if (!pt || !vt)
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

  // 3. Cofre do Empório (canalizar para quebrar selo ou pegar Cilindro de Mana Bruta)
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

  // 4. Receptador ($): vender Éter Marcado e itens de saque
  if (Vector3Distance(pt->position, world_.FencePosition()) < 3.6f) {
    contextTitle_ = "RECEPTADOR ($)";
    contextAction_ = "[E] Vender Saque & Éter Marcado";
    if (IsKeyPressed(KEY_E)) {
      const int bagVal = inv_.bag.TotalValue(db_);
      const int cargoVal = inv_.vehicleCargo.TotalValue(db_);
      const int total = inv_.markedEther + bagVal + cargoVal;
      if (total > 0) {
        const int payout = static_cast<int>(total * 0.85f);
        inv_.purifiedEther += payout;
        inv_.essenceXp += payout / 10;
        inv_.markedEther = 0;
        inv_.bag.Clear();
        inv_.vehicleCargo.Clear();
        saturationLevel_ = 0;
        if (inv_.essenceXp >= 400 && inv_.magicStage > 0) {
          inv_.essenceXp -= 400;
          --inv_.magicStage;
          AddPopup("ESTÁGIO DE MAGIA -> Estágio " +
                       std::to_string(inv_.magicStage) + "!",
                   Color{210, 120, 255, 255});
        }
        AddPopup("+" + std::to_string(payout) + " Éter Purificado",
                 Color{75, 245, 145, 255});
      }
    }
  }
}

void GrimorHeistApp::Update(engine::EngineContext &ctx, float dt) {
  elapsedSec_ += dt;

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
    if (world_.Vault().sealHp <= 0.0f) {
      world_.Vault().sealed = false;
      AddChat("[ASSALTO]", "Selo do Empório destruído por magia!",
              Color{165, 235, 75, 255});
    }
  }

  if (rep.playerDamageTaken > 0.0f) {
    playerHp_ -= rep.playerDamageTaken;
    if (playerHp_ <= 0.0f) {
      playerHp_ = playerMaxHp_;
      inv_.OnDeathClearVulnerable();
      saturationLevel_ = 0;
      bountyCount_ = 0;
      role_ = PlayerRole::Citizen;
      if (auto *ptMut = scene_.Get<engine::Transform3D>(playerEnt_))
        ptMut->position = {0.0f, 0.5f, 10.0f};
      AddChat("[CAPTURA]",
              "Você caiu! Grimório vinculado e Bolso Selado preservados.",
              Color{245, 85, 95, 255});
    }
  }

  world_.StepWorld(dt, playerPos, inVehicle_, role_, saturationLevel_,
                   bountyCount_, surrendered_, magic_, popups_, chat_);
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

  world_.SubmitSceneVisuals(ctx.renderer, scene_, playerEnt_, vehicleEnt_,
                            inVehicle_, firstPerson_, role_, surrendered_);
  magic_.SubmitVisuals(ctx.renderer, magicState_, playerPos, firstPerson_);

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
  hctx.helpOpen = helpOpen_;
  hctx.vehicleTabCargo = vehicleTabCargo_;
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
      AddChat("[GRIMÓRIO]", "Equipado: " + g->displayName, g->emissiveColor);
    }
    grimoireScreenOpen_ = false;
  }
}

void GrimorHeistApp::OnShutdown(engine::EngineContext &ctx) {
  ctx.window.SetCursorLocked(false);
  magic_.Reset();
}

} // namespace grimor
