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
  if (chat_.size() > 10)
    chat_.erase(chat_.begin());
}

void GrimorHeistApp::AddPopup(const std::string &msg, Color col) {
  popups_.push_back({msg, col, 2.8f});
  if (popups_.size() > 5)
    popups_.erase(popups_.begin());
}

void GrimorHeistApp::ApplyZoneAtmosphere() {
  if (!ctx_)
    return;
  const auto &atm = zoneManager_.Atmosphere();
  ctx_->renderer.SetAtmosphere(atm.atmosphere);
  ctx_->renderer.SetDirectionalLight(atm.sun);
  ctx_->renderer.SetBloomEnabled(true, 0.96f, 0.22f);
}

bool GrimorHeistApp::TransitionToZone(ZoneId target, int hexId) {
  if (!ctx_)
    return false;

  const ZoneId prevZone = zoneManager_.ActiveZone();
  PlayerRole tmpRole = roleSys_.Role();
  bool extractedFromCriminal = false;
  const bool ok = zoneManager_.TransitionTo(
      target, hexId, overworldGrid_, scene_, &ctx_->physics, playerEnt_,
      vehicleEnt_, tmpRole, extractedFromCriminal);
  if (!ok) {
    AddPopup("Assentamento trancado! Sem Settlement Title.",
             Color{245, 115, 95, 255});
    return false;
  }

  if (prevZone == ZoneId::LootyBay && target == ZoneId::Overworld) {
    if (roleSys_.CrossLootyBayBorder()) {
      extractedFromCriminal = true;
    }
  }
  if (target == ZoneId::LootyBay) {
    roleSys_.EnterLootyBay();
    lootySim_.Reset();
  } else if (target == ZoneId::DesertSettlement) {
    desertSim_.InitForSettlement(hexId, overworldGrid_, profile_);
  }

  inVehicle_ = false;
  inventoryOpen_ = false;
  bankOpen_ = false;
  tacticalMapOpen_ = false;
  menuScreen_ = MenuScreen::None;
  borderGraceTimer_ = 0.75f;
  channelProgress_ = 0.0f;
  camYawDeg_ = 180.0f;
  camPitchDeg_ = -14.0f;
  playerYawDeg_ = 180.0f;

  profile_.activeZone = zoneManager_.ActiveZone();
  profile_.activeHexId = zoneManager_.ActiveHexId();
  ApplyZoneAtmosphere();
  audioMgr_.SetZoneMusic(target, false);

  if (extractedFromCriminal) {
    audioMgr_.PlaySlot("sfx_extraction_clear");
    AddChat("[EXTRACAO]",
            "Borda cruzada! Status Criminoso limpo -> Civil.",
            Color{95, 240, 145, 255});
    AddPopup("EXTRACAO CONCLUIDA! Status -> CIVIL", Color{95, 240, 145, 255});
  } else {
    AddChat("[ZONA]", std::string("Entrou em: ") + ZoneDisplayName(target),
            Color{135, 205, 255, 255});
  }

  SaveProfile();
  return true;
}

bool GrimorHeistApp::OnInit(engine::EngineContext &ctx) {
  ctx_ = &ctx;

  if (!db_.LoadFromDirectory(gameRoot_ / "assets" / "data")) {
    std::fprintf(stderr, "[RobRun] Falha ao carregar itens base.\n");
    return false;
  }

  audioMgr_.Init(gameRoot_, &ctx.audio);
  robAssets_.Init(gameRoot_ / "assets", ctx.renderer);
  uiFont_.Init(gameRoot_ / "assets");
  tacticalMapUi_.Init(gameRoot_ / "assets");
  hud_.Init(gameRoot_ / "assets");

  const auto savePath = gameRoot_ / "save_v3.json";
  if (profile_.Load(savePath, inv_, db_)) {
    overworldGrid_.ApplyOwnership(profile_.ownedSettlements);
  } else {
    if (const ItemDef *it = db_.FindItem("pistol_9mm"))
      inv_.bag.TryAddItem(*it, 1);
    if (const ItemDef *it = db_.FindItem("lockpick_set"))
      inv_.bag.TryAddItem(*it, 2);
    if (const ItemDef *it = db_.FindItem("signal_jammer"))
      inv_.bag.TryAddItem(*it, 1);
    if (const ItemDef *it = db_.FindItem("medkit_tactical"))
      inv_.bag.TryAddItem(*it, 2);
    if (const ItemDef *it = db_.FindItem("gold_bar"))
      inv_.vehicleTrunk.TryAddItem(*it, 1);
    if (const ItemDef *it = db_.FindItem("cargo_crate"))
      inv_.vehicleCargo.TryAddItem(*it, 1);
    if (const ItemDef *it = db_.FindItem("stolen_watch"))
      inv_.nightstandSafe.TryAddItem(*it, 1);
    SaveProfile();
  }

  camera_.up = {0.0f, 1.0f, 0.0f};
  camera_.fovy = 62.0f;
  camera_.projection = CAMERA_PERSPECTIVE;

  TransitionToZone(ZoneId::Overworld);
  menuScreen_ = MenuScreen::Title;
  audioMgr_.PlaySlot("music_menu");
  ctx.window.SetCursorLocked(false);
  cursorLocked_ = false;

  return true;
}

void GrimorHeistApp::ProcessInput(engine::EngineContext &ctx, float) {
  const bool inOverworld = (zoneManager_.ActiveZone() == ZoneId::Overworld);

  if (IsKeyPressed(KEY_ESCAPE)) {
    if (menuScreen_ == MenuScreen::Settings ||
        menuScreen_ == MenuScreen::Credits) {
      menuScreen_ = settingsReturnScreen_;
      audioMgr_.PlaySlot("ui_close");
    } else if (menuScreen_ == MenuScreen::Pause ||
               menuScreen_ == MenuScreen::BlackMarket) {
      menuScreen_ = MenuScreen::None;
      audioMgr_.PlaySlot("ui_close");
    } else if (inventoryOpen_ || bankOpen_ || tacticalMapOpen_) {
      inventoryOpen_ = false;
      bankOpen_ = false;
      tacticalMapOpen_ = false;
      audioMgr_.PlaySlot("ui_close");
    } else if (menuScreen_ == MenuScreen::Title) {
      ctx.RequestQuit();
      return;
    } else if (!inOverworld) {
      menuScreen_ = MenuScreen::Pause;
      audioMgr_.PlaySlot("ui_open");
    } else {
      menuScreen_ = MenuScreen::Title;
      audioMgr_.PlaySlot("ui_open");
    }
  }

  if (menuScreen_ != MenuScreen::None) {
    if (cursorLocked_) {
      ctx.window.SetCursorLocked(false);
      cursorLocked_ = false;
    }
    return;
  }

  if (inOverworld) {
    if (cursorLocked_) {
      ctx.window.SetCursorLocked(false);
      cursorLocked_ = false;
    }
    return;
  }

  if (IsKeyPressed(KEY_T) && zoneManager_.ActiveZone() == ZoneId::LootyBay &&
      !inventoryOpen_ && !bankOpen_) {
    tacticalMapOpen_ = !tacticalMapOpen_;
    audioMgr_.PlaySlot(tacticalMapOpen_ ? "ui_open" : "ui_close");
  }

  if (IsKeyPressed(KEY_M) && !IsAnyMenuOpen()) {
    TransitionToZone(ZoneId::Overworld);
    return;
  }

  if (IsKeyPressed(KEY_TAB) && !bankOpen_ && !tacticalMapOpen_) {
    inventoryOpen_ = !inventoryOpen_;
    audioMgr_.PlaySlot(inventoryOpen_ ? "ui_open" : "ui_close");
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
        AddPopup("Pegou itens do veiculo", Color{120, 235, 145, 255});
    }
    if (inventoryOpen_ && IsKeyPressed(KEY_H)) {
      vehicleTabCargo_ = !vehicleTabCargo_;
    }
    return;
  }

  if (IsKeyPressed(KEY_V))
    firstPerson_ = !firstPerson_;
  if (IsKeyPressed(KEY_C))
    rightShoulder_ = !rightShoulder_;

  // Hotbar 1-4
  if (IsKeyPressed(KEY_ONE)) activeHotbarSlot_ = 0;
  if (IsKeyPressed(KEY_TWO)) activeHotbarSlot_ = 1;
  if (IsKeyPressed(KEY_THREE)) activeHotbarSlot_ = 2;
  if (IsKeyPressed(KEY_FOUR)) {
    activeHotbarSlot_ = 3;
    if (LootyBaySim::HasItemInBag(inv_, "medkit_tactical") &&
        playerHp_ < playerMaxHp_) {
      playerHp_ = std::min(playerMaxHp_, playerHp_ + 35.0f);
      AddPopup("+35 HP (Kit Medico)", Color{95, 235, 140, 255});
    }
  }

  // Mascara [J] via RoleSystem (tirar mascara NAO limpa Criminal!)
  if (IsKeyPressed(KEY_J) && zoneManager_.ActiveZone() == ZoneId::LootyBay) {
    const auto res = roleSys_.ToggleMask();
    audioMgr_.PlaySlot("sfx_mask_equip");
    AddChat("[PAPEL]", res.message,
            roleSys_.Role() == PlayerRole::Criminal
                ? Color{245, 95, 110, 255}
                : Color{140, 200, 245, 255});
    AddPopup(res.message, Color{250, 205, 85, 255});
  }

  const Vector2 md = GetMouseDelta();
  camYawDeg_ -= md.x * mouseSensitivity_;
  camPitchDeg_ = std::clamp(camPitchDeg_ - md.y * (mouseSensitivity_ * 0.88f),
                            -65.0f, 65.0f);

  // Disparo com arma de fogo (LMB) em Looty Bay
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !inVehicle_ &&
      activeHotbarSlot_ == 0 && fireCooldown_ <= 0.0f &&
      zoneManager_.ActiveZone() == ZoneId::LootyBay) {
    fireCooldown_ = 0.25f;
    audioMgr_.PlaySlot("sfx_gun_pistol");
    const Vector3 aimDir =
        Vector3Normalize(Vector3Subtract(camera_.target, camera_.position));
    const Vector3 origin = Vector3Add(camera_.position, Vector3Scale(aimDir, 0.8f));
    const auto res =
        lootySim_.FirePlayerWeapon(origin, aimDir, roleSys_, profile_);
    if (!res.message.empty()) {
      AddChat("[COMBATE]", res.message, res.color);
      AddPopup(res.message, res.color);
    }
  }
}

void GrimorHeistApp::FixedUpdate(engine::EngineContext &ctx, float fixedDt) {
  if (zoneManager_.ActiveZone() == ZoneId::Overworld)
    return;

  if (IsAnyMenuOpen()) {
    if (auto *cc = scene_.Get<engine::CharacterController>(playerEnt_))
      cc->desiredVelocity = {0, 0, 0};
    if (zoneManager_.HasVehicle()) {
      if (auto *vc = scene_.Get<engine::VehicleComponent>(vehicleEnt_)) {
        vc->throttleInput = 0.0f;
        vc->steerInput = 0.0f;
      }
    }
    ctx.physics.SyncAndStep(scene_, fixedDt, ctx.events);
    return;
  }

  const float yawRad = camYawDeg_ * DEG2RAD;
  const Vector3 fwd{std::sin(yawRad), 0.0f, std::cos(yawRad)};
  const Vector3 right{-fwd.z, 0.0f, fwd.x};

  if (inVehicle_ && zoneManager_.HasVehicle()) {
    if (auto *vc = scene_.Get<engine::VehicleComponent>(vehicleEnt_)) {
      vc->throttleInput =
          (IsKeyDown(KEY_W) ? 1.0f : 0.0f) - (IsKeyDown(KEY_S) ? 1.0f : 0.0f);
      vc->steerInput =
          (IsKeyDown(KEY_A) ? 1.0f : 0.0f) - (IsKeyDown(KEY_D) ? 1.0f : 0.0f);
      vc->handbrake = IsKeyDown(KEY_SPACE);
    }
  } else {
    if (auto *cc = scene_.Get<engine::CharacterController>(playerEnt_)) {
      Vector3 move{0, 0, 0};
      if (IsKeyDown(KEY_W)) move = Vector3Add(move, fwd);
      if (IsKeyDown(KEY_S)) move = Vector3Subtract(move, fwd);
      if (IsKeyDown(KEY_D)) move = Vector3Add(move, right);
      if (IsKeyDown(KEY_A)) move = Vector3Subtract(move, right);

      if (Vector3LengthSqr(move) > 1e-4f) {
        const float spd = IsKeyDown(KEY_LEFT_SHIFT) ? 10.5f : 6.4f;
        const Vector3 dir = Vector3Normalize(move);
        move = Vector3Scale(dir, spd);
        const float targetYaw = std::atan2(dir.x, dir.z) * RAD2DEG;
        float diff = targetYaw - playerYawDeg_;
        while (diff > 180.0f) diff -= 360.0f;
        while (diff < -180.0f) diff += 360.0f;
        playerYawDeg_ += diff * std::clamp(fixedDt * 14.0f, 0.0f, 1.0f);
      }
      cc->desiredVelocity.x = move.x;
      cc->desiredVelocity.z = move.z;
      cc->desiredVelocity.y =
          (IsKeyDown(KEY_SPACE) && cc->grounded) ? 7.8f : 0.0f;
    }
  }

  ctx.physics.SyncAndStep(scene_, fixedDt, ctx.events);

  if (inVehicle_ && zoneManager_.HasVehicle()) {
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
  channelProgress_ = 0.0f;

  if (zoneManager_.ActiveZone() == ZoneId::Overworld)
    return;

  const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_);
  if (!pt)
    return;

  // Trigger de borda de mapa -> abre Overworld automaticamente
  if (borderGraceTimer_ <= 0.0f) {
    std::string triggerLabel;
    if (zoneManager_.CheckBorderExit(pt->position, triggerLabel)) {
      AddChat("[BORDA]", triggerLabel, Color{250, 215, 85, 255});
      TransitionToZone(ZoneId::Overworld);
      return;
    }
  }

  // Veiculo
  if (zoneManager_.HasVehicle()) {
    if (const auto *vt = scene_.Get<engine::Transform3D>(vehicleEnt_)) {
      if (inVehicle_) {
        contextTitle_ = (roleSys_.Role() == PlayerRole::Cop)
                            ? "POLICE INTERCEPTOR"
                            : "VEICULO TATICO";
        contextAction_ = "[E] Sair do Veiculo";
        if (IsKeyPressed(KEY_E)) {
          inVehicle_ = false;
          if (auto *ptMut = scene_.Get<engine::Transform3D>(playerEnt_)) {
            ptMut->position = Vector3Add(vt->position, {2.2f, 0.4f, 0.0f});
          }
        }
        return;
      }
      if (Vector3Distance(pt->position, vt->position) < 3.6f) {
        contextTitle_ = (roleSys_.Role() == PlayerRole::Cop)
                            ? "POLICE INTERCEPTOR"
                            : "VEICULO TATICO";
        contextAction_ = "[E] Dirigir  |  [TAB] Porta-Malas";
        if (IsKeyPressed(KEY_E)) {
          inVehicle_ = true;
          return;
        }
      }
    }
  }

  if (zoneManager_.ActiveZone() == ZoneId::DesertSettlement) {
    const int hexId = zoneManager_.ActiveHexId();
    // 1. Van de Impostos fisica (5%)
    if (Vector3Distance(pt->position, desertSim_.TaxVanPos()) < 4.5f) {
      const auto &van = desertSim_.ActiveTaxVan();
      contextTitle_ = "VAN DE IMPOSTOS (5%) - SALDO: $" +
                      std::to_string(van.accumulatedTax);
      contextAction_ = van.collecting
                           ? "Coletando imposto... Defenda a van!"
                           : "[E] Iniciar Coleta Fisica (Alerta Global 30s)";
      if (IsKeyPressed(KEY_E) && !van.collecting) {
        const auto res =
            desertSim_.StartTaxVanCollection(hexId, overworldGrid_, profile_);
        AddChat("[DESERTO]", res.message, res.color);
        AddPopup(res.message, res.color);
      }
      return;
    }
    // 2. Painel de Raid da Base Rival (Breach Decoders)
    const auto &rb = desertSim_.ActiveRivalBase();
    if (Vector3Distance(pt->position, rb.panelPos) < 4.2f) {
      contextTitle_ = "BASE RIVAL (" + rb.clanName + ") - DEFESA: " +
                      std::to_string(rb.defenseScore);
      contextAction_ = rb.breached
                           ? "[E] Saquear Cofre da Base (BREACHED!)"
                           : "[Segure E] Aplicar Breach Decoder (10s, -5 Def)";
      if (rb.breached && IsKeyPressed(KEY_E)) {
        const auto res = desertSim_.LootBreachedBase(profile_, inv_, db_);
        AddChat("[RAID]", res.message, res.color);
        AddPopup(res.message, res.color);
        if (res.ok)
          SaveProfile();
      } else if (!rb.breached && IsKeyDown(KEY_E)) {
        const auto res = desertSim_.ChannelBreachDecoder(dt, inv_);
        channelProgress_ = rb.decoderChannelSec /
                           RivalBaseState::kDecoderChannelDurationSec;
        if (!res.message.empty()) {
          AddChat("[RAID]", res.message, res.color);
          AddPopup(res.message, res.color);
        }
      }
      return;
    }
    // 3. Plot 1 (Aluguel / Lavagem 5% / Bancada Cargo)
    if (Vector3Distance(pt->position, {-22.0f, 0.0f, -20.0f}) < 6.5f) {
      const bool isMyPlot = (profile_.rentedPlot.hexId == hexId);
      contextTitle_ = isMyPlot ? "SUA BASE (PLOT #1)" : "PLOT #1 DISPONIVEL";
      contextAction_ = isMyPlot
                           ? "[E] Lavar Dinheiro (5% imposto) | [F] Processar Cargo"
                           : "[E] Alugar Lote (Habilita HOME)";
      if (IsKeyPressed(KEY_E)) {
        const auto res =
            isMyPlot
                ? desertSim_.LaunderAtBase(hexId, profile_.dirtyCash,
                                           overworldGrid_, profile_)
                : DesertMacroSim::RentPlot(hexId, 0, overworldGrid_, profile_);
        AddChat("[BASE]", res.message, res.color);
        AddPopup(res.message, res.color);
        if (res.ok)
          SaveProfile();
      } else if (isMyPlot && IsKeyPressed(KEY_F)) {
        const auto res = DesertMacroSim::ProcessCargoAtBench(
            inv_, db_, overworldGrid_, hexId, profile_.dirtyCash);
        AddChat("[BANCADA]", res.message, res.color);
        AddPopup(res.message, res.color);
        if (res.ok)
          SaveProfile();
      }
      return;
    }
    return;
  }

  if (zoneManager_.ActiveZone() == ZoneId::HubMotel) {
    if (Vector3Distance(pt->position, {0.0f, 0.0f, -4.0f}) < 3.4f) {
      contextTitle_ = "LAVAGEM DO HUB (TAXA 15%)";
      contextAction_ = "[E] Lavar Todo Dinheiro Sujo";
      if (IsKeyPressed(KEY_E)) {
        const auto res =
            SupportNodesSim::LaunderAtHub(profile_.dirtyCash, profile_);
        AddChat("[HUB]", res.message, res.color);
        AddPopup(res.message, res.color);
        if (res.ok)
          SaveProfile();
      }
      return;
    }
    if (Vector3Distance(pt->position, {10.0f, 0.0f, -4.0f}) < 3.4f) {
      contextTitle_ = "ROLETA DO LENNY'S MOTEL";
      contextAction_ = "[E] Apostar $1.000 no Vermelho";
      if (IsKeyPressed(KEY_E)) {
        const auto res = SupportNodesSim::PlayRoulette(1000, true, profile_);
        AddChat("[ROLETA]", res.message, res.color);
        AddPopup(res.message, res.color);
        if (res.ok)
          SaveProfile();
      }
      return;
    }
    if (Vector3Distance(pt->position, {-16.0f, 0.0f, -4.0f}) < 3.4f) {
      contextTitle_ =
          "COFRE DO HUB (DINHEIRO VIVO: $" + std::to_string(profile_.hubCashSafe) + ")";
      contextAction_ = "[E] Guardar $5.000 Limpos  |  [F] Sacar Tudo";
      if (IsKeyPressed(KEY_E)) {
        const auto res = SupportNodesSim::DepositHubCashSafe(5000, profile_);
        AddChat("[COFRE]", res.message, res.color);
        if (res.ok)
          SaveProfile();
      } else if (IsKeyPressed(KEY_F)) {
        const auto res =
            SupportNodesSim::WithdrawHubCashSafe(profile_.hubCashSafe, profile_);
        AddChat("[COFRE]", res.message, res.color);
        if (res.ok)
          SaveProfile();
      }
      return;
    }
    if (Vector3Distance(pt->position, {-10.0f, 0.0f, -4.0f}) < 3.4f) {
      contextTitle_ = "BLACK MARKET (GEAR / VEHICLES / CONSTRUCTION)";
      contextAction_ = "[E] Abrir Terminal do Black Market";
      if (IsKeyPressed(KEY_E)) {
        menuScreen_ = MenuScreen::BlackMarket;
        audioMgr_.PlaySlot("ui_open");
      }
      return;
    }
    return;
  }

  if (zoneManager_.ActiveZone() == ZoneId::SalesCenter) {
    if (Vector3Distance(pt->position, {0.0f, 0.0f, 2.0f}) < 3.8f) {
      contextTitle_ = "INFORMANTES DO SALES CENTER";
      contextAction_ = "[E] Consultar Inteligencia | [F] Vender Saque c/ Bonus Territorial";
      if (IsKeyPressed(KEY_E)) {
        for (const auto &line : SupportNodesSim::QueryInformants(overworldGrid_)) {
          AddChat("[INTEL]", line, Color{250, 220, 95, 255});
        }
      } else if (IsKeyPressed(KEY_F)) {
        const auto res = SupportNodesSim::SellLootAtSalesCenter(
            inv_, db_, overworldGrid_, profile_);
        AddChat("[SALES CENTER]", res.message, res.color);
        AddPopup(res.message, res.color);
        if (res.ok)
          SaveProfile();
      }
      return;
    }
    return;
  }

  if (zoneManager_.ActiveZone() == ZoneId::Prison) {
    if (Vector3Distance(pt->position, {-12.0f, 0.0f, -12.0f}) < 4.0f) {
      contextTitle_ = "NPC TATUADOR & FEDERAIS (JAIL TIME: " +
                      std::to_string(profile_.jailYears) + " ANOS)";
      contextAction_ = "[E] Ver Tatuagens Permanentes  |  [F] Render-se aos Federais (Wipe -> Jail Years)";
      if (IsKeyPressed(KEY_E)) {
        SupportNodesSim::SyncPermanentJailUnlocks(profile_);
        AddChat("[PRISAO]",
                "Tatuagens desbloqueadas: " +
                    std::to_string(profile_.unlockedTattoos.size()),
                Color{210, 130, 255, 255});
      } else if (IsKeyPressed(KEY_F)) {
        const auto rep = SupportNodesSim::SurrenderToFederals(
            profile_, inv_, db_, overworldGrid_);
        AddChat("[FEDERAL RAID]",
                "Patrimonio $" + std::to_string(rep.confiscatedWealth) +
                    " convertido em +" + std::to_string(rep.jailYearsAdded) +
                    " anos permanentes!",
                Color{250, 185, 80, 255});
        SaveProfile();
      }
      return;
    }
    return;
  }

  if (zoneManager_.ActiveZone() != ZoneId::LootyBay)
    return;

  // 1. Delegacia de Palmside (alistar / encerrar turno Cop)
  if (Vector3Distance(pt->position, lootySim_.PoliceStationPos()) < 3.4f) {
    contextTitle_ = "DELEGACIA DE PALMSIDE";
    contextAction_ = (roleSys_.Role() == PlayerRole::Cop)
                         ? "[E] Encerrar Turno Policial (Devolver Itens)"
                         : "[E] Alistar como Policial (Guarda Itens no Armario)";
    if (IsKeyPressed(KEY_E)) {
      const auto res = (roleSys_.Role() == PlayerRole::Cop)
                           ? roleSys_.EndCopShift(inv_)
                           : roleSys_.EnlistAsCop(inv_, db_);
      AddChat("[DELEGACIA]", res.message,
              res.ok ? Color{95, 190, 255, 255} : Color{245, 115, 105, 255});
      AddPopup(res.message, Color{110, 200, 255, 255});
    }
    return;
  }

  // 2. Balcao do Looty Bay Bank (Presencial)
  if (Vector3Distance(pt->position, lootySim_.BankCounterPos()) < 3.4f) {
    contextTitle_ = "LOOTY BAY BANK (PRESENCIAL)";
    contextAction_ = profile_.hasBankAccount
                         ? "[E] Depositar Dinheiro Limpo / Sacar"
                         : "[E] Abrir Conta Bancaria (Apenas Civil)";
    if (IsKeyPressed(KEY_E)) {
      bankOpen_ = true;
      atmOnlyMode_ = false;
    }
    return;
  }

  // 3. ATMs
  for (size_t i = 0; i < lootySim_.Atms().size(); ++i) {
    const auto &a = lootySim_.Atms()[i];
    if (Vector3Distance(pt->position, a.position) < 2.8f) {
      contextTitle_ = a.name;
      contextAction_ = a.hacked ? "[E] Sacar do Banco (ATM arrombado)"
                                : "[E] Sacar do Banco  |  [F] Arrombar ATM";
      if (IsKeyPressed(KEY_E)) {
        bankOpen_ = true;
        atmOnlyMode_ = true;
      } else if (IsKeyPressed(KEY_F) && !a.hacked) {
        const auto res = lootySim_.HackAtm(static_cast<int>(i), roleSys_, inv_,
                                           profile_.dirtyCash);
        AddChat("[ATM]", res.message, res.color);
        AddPopup(res.message, res.color);
        if (res.ok)
          SaveProfile();
      }
      return;
    }
  }

  // 4. Vans Fence (dinheiro fisico no balcao!)
  for (size_t i = 0; i < lootySim_.Fences().size(); ++i) {
    const auto &f = lootySim_.Fences()[i];
    if (Vector3Distance(pt->position, f.position) < 3.8f) {
      contextTitle_ = f.name;
      if (f.counterCash > 0) {
        contextAction_ = "[E] Coletar $" + std::to_string(f.counterCash) +
                         " do Balcao (Roubavel!)";
        if (IsKeyPressed(KEY_E)) {
          const auto res = lootySim_.CollectFenceCounterCash(
              static_cast<int>(i), profile_.dirtyCash);
          AddChat("[FENCE]", res.message, res.color);
          AddPopup(res.message, res.color);
          SaveProfile();
        }
      } else {
        contextAction_ = "[E] Vender Itens Roubados (Dinheiro vai p/ Balcao)";
        if (IsKeyPressed(KEY_E)) {
          const auto res =
              lootySim_.SellBagToFence(static_cast<int>(i), inv_, db_);
          AddChat("[FENCE]", res.message, res.color);
          AddPopup(res.message, res.color);
        }
      }
      return;
    }
  }

  // 5. Smuggler Dock (Cargo)
  if (Vector3Distance(pt->position, lootySim_.SmugglerPos()) < 3.6f) {
    contextTitle_ = "SMUGGLER (CONTRABANDO)";
    contextAction_ = "[E] Vender Caixas de Cargo (Valor Base)";
    if (IsKeyPressed(KEY_E)) {
      const auto res =
          lootySim_.SellCargoToSmuggler(inv_, db_, profile_.dirtyCash);
      AddChat("[SMUGGLER]", res.message, res.color);
      AddPopup(res.message, res.color);
      if (res.ok)
        SaveProfile();
    }
    return;
  }

  // 6. Alvos de Assalto escalonados
  for (size_t i = 0; i < lootySim_.Targets().size(); ++i) {
    const auto &t = lootySim_.Targets()[i];
    if (t.looted)
      continue;
    if (Vector3Distance(pt->position, t.position) < 3.8f) {
      contextTitle_ = t.name;
      contextAction_ = t.requiresJammer
                           ? "[Segure E] Usar Signal Jammer e Assaltar"
                           : "[Segure E] Assaltar Alvo";
      if (IsKeyDown(KEY_E)) {
        const auto res = lootySim_.ChannelHeistTarget(
            static_cast<int>(i), dt, roleSys_, inv_, db_, profile_.dirtyCash);
        channelProgress_ = lootySim_.Targets()[i].progress;
        if (!res.message.empty()) {
          AddChat("[ASSALTO]", res.message, res.color);
          AddPopup(res.message, res.color);
          if (res.ok)
            SaveProfile();
        }
      }
      return;
    }
  }
}

void GrimorHeistApp::Update(engine::EngineContext &, float dt) {
  borderGraceTimer_ = std::max(0.0f, borderGraceTimer_ - dt);
  fireCooldown_ = std::max(0.0f, fireCooldown_ - dt);

  for (size_t i = popups_.size(); i > 0; --i) {
    popups_[i - 1].life -= dt;
    if (popups_[i - 1].life <= 0.0f)
      popups_.erase(popups_.begin() + static_cast<ptrdiff_t>(i - 1));
  }

  if (IsAnyMenuOpen())
    return;

  HandleInteractions(dt);

  if (zoneManager_.ActiveZone() == ZoneId::DesertSettlement) {
    const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_);
    const Vector3 pPos = pt ? pt->position : Vector3{0, 0, 0};
    std::vector<std::string> ev;
    desertSim_.Step(dt, pPos, overworldGrid_, profile_, ev);
    for (const auto &e : ev) {
      AddChat("[DESERTO]", e, Color{250, 200, 75, 255});
      AddPopup(e, Color{120, 245, 155, 255});
      SaveProfile();
    }
  }

  if (zoneManager_.ActiveZone() == ZoneId::LootyBay) {
    const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_);
    const Vector3 pPos = pt ? pt->position : Vector3{0, 0, 0};
    float dmg = 0.0f;
    std::vector<std::string> events;
    lootySim_.Step(dt, pPos, roleSys_, dmg, events);
    for (const auto &ev : events) {
      AddChat("[LOOTY BAY]", ev, Color{250, 175, 85, 255});
    }
    if (dmg > 0.0f) {
      playerHp_ -= dmg;
      if (playerHp_ <= 0.0f) {
        playerHp_ = playerMaxHp_;
        const bool lostLoot =
            roleSys_.OnDeathInLootyBay(inv_, profile_.dirtyCash);
        if (lostLoot) {
          AddChat("[MORTE]",
                  "Abatido como Criminoso! Mochila e dinheiro sujo perdidos -> "
                  "Respawn no HUB.",
                  Color{245, 85, 95, 255});
          TransitionToZone(ZoneId::HubMotel);
        } else {
          AddChat("[HOSPITAL]",
                  "Civil/Policial reanimado em Palmside sem perda de itens.",
                  Color{120, 210, 255, 255});
          if (auto *ptMut = scene_.Get<engine::Transform3D>(playerEnt_)) {
            ptMut->position = {10.0f, 0.6f, -6.0f};
          }
        }
      }
    }
  }
}

void GrimorHeistApp::UpdateCamera(float dt) {
  if (zoneManager_.ActiveZone() == ZoneId::Overworld)
    return;

  const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_);
  const auto *vt =
      zoneManager_.HasVehicle() ? scene_.Get<engine::Transform3D>(vehicleEnt_)
                                : nullptr;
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
    const Vector3 focus = Vector3Add(basePos, {0.0f, 1.8f, 0.0f});
    camera_.position =
        Vector3Add(focus, Vector3Add(Vector3Scale(lookDir, -8.0f), {0, 1.6f, 0}));
    camera_.target = Vector3Add(focus, Vector3Scale(lookDir, 6.0f));
  } else if (firstPerson_) {
    camera_.fovy = 72.0f;
    camera_.position = Vector3Add(basePos, {0.0f, 1.62f, 0.0f});
    camera_.target = Vector3Add(camera_.position, lookDir);
  } else {
    camera_.fovy = 62.0f;
    const float backDist = 5.2f;
    const float sideOffset = 0.65f * shoulderBlend_;
    const Vector3 shoulderAnchor = Vector3Add(
        basePos, Vector3Add({0.0f, 1.75f, 0.0f}, Vector3Scale(right, sideOffset)));
    camera_.position =
        Vector3Subtract(shoulderAnchor, Vector3Scale(lookDir, backDist));
    if (camera_.position.y < 0.45f)
      camera_.position.y = 0.45f;
    camera_.target = Vector3Add(shoulderAnchor, Vector3Scale(lookDir, 18.0f));
  }
}

void GrimorHeistApp::LateUpdate(engine::EngineContext &, float dt, float) {
  UpdateCamera(dt);
}

void GrimorHeistApp::Render(engine::EngineContext &ctx, float) {
  const int sw = GetScreenWidth();
  const int sh = GetScreenHeight();

  if (zoneManager_.ActiveZone() == ZoneId::Overworld) {
    ClearBackground(Color{15, 20, 30, 255});
    return;
  }

  ctx.renderer.BeginPostProcess(sw, sh);
  ctx.renderer.BeginScene(camera_, zoneManager_.Atmosphere().clearColor, sw, sh);

  zoneManager_.SubmitVisuals(ctx.renderer, scene_, playerEnt_, vehicleEnt_,
                             inVehicle_, firstPerson_, roleSys_.Role(),
                             &robAssets_);
  if (zoneManager_.ActiveZone() == ZoneId::LootyBay) {
    zoneManager_.SubmitLootyBayEntities(ctx.renderer, lootySim_, &robAssets_);
  } else if (zoneManager_.ActiveZone() == ZoneId::DesertSettlement) {
    zoneManager_.SubmitDesertEntities(ctx.renderer, desertSim_, &robAssets_);
  }

  ctx.renderer.ExecuteScenePasses();
  ctx.renderer.EndPostProcess();
}

void GrimorHeistApp::RenderOverlay(engine::EngineContext &ctx) {
  const int sw = GetScreenWidth();
  const int sh = GetScreenHeight();

  if (menuScreen_ == MenuScreen::Title) {
    const auto act = productMenus_.RenderTitle(sw, sh, uiFont_, profile_);
    if (act.playOrContinue) {
      audioMgr_.PlaySlot("ui_click");
      menuScreen_ = MenuScreen::None;
      TransitionToZone(ZoneId::Overworld);
    } else if (act.startPrisonTutorial) {
      audioMgr_.PlaySlot("ui_click");
      menuScreen_ = MenuScreen::None;
      TransitionToZone(ZoneId::Prison);
    } else if (act.openSettings) {
      audioMgr_.PlaySlot("ui_open");
      settingsReturnScreen_ = MenuScreen::Title;
      menuScreen_ = MenuScreen::Settings;
    } else if (act.openCredits) {
      audioMgr_.PlaySlot("ui_open");
      settingsReturnScreen_ = MenuScreen::Title;
      menuScreen_ = MenuScreen::Credits;
    } else if (act.quitGame) {
      ctx.RequestQuit();
    }
    return;
  }

  if (menuScreen_ == MenuScreen::Settings) {
    const auto act = productMenus_.RenderSettings(sw, sh, uiFont_, audioMgr_,
                                                  mouseSensitivity_);
    if (act.closeMenu) {
      audioMgr_.PlaySlot("ui_close");
      menuScreen_ = settingsReturnScreen_;
    }
    return;
  }

  if (menuScreen_ == MenuScreen::Credits) {
    const auto act = productMenus_.RenderCredits(sw, sh, uiFont_);
    if (act.closeMenu) {
      audioMgr_.PlaySlot("ui_close");
      menuScreen_ = settingsReturnScreen_;
    }
    return;
  }

  if (zoneManager_.ActiveZone() == ZoneId::Overworld) {
    const OverworldAction act =
        overworldUi_.Render(sw, sh, overworldGrid_, profile_, -1);
    if (act.purchaseHexId >= 0) {
      const auto res = DesertMacroSim::PurchaseSettlementTitle(
          act.purchaseHexId, overworldGrid_, profile_);
      audioMgr_.PlaySlot(res.ok ? "ui_purchase" : "ui_error");
      AddChat("[OVERWORLD]", res.message, res.color);
      if (res.ok)
        SaveProfile();
    }
    if (act.travelRequested) {
      audioMgr_.PlaySlot("ui_click");
      TransitionToZone(act.targetZone, act.targetHexId);
    }
    return;
  }

  const auto *pt = scene_.Get<engine::Transform3D>(playerEnt_);
  const auto *vc =
      zoneManager_.HasVehicle() ? scene_.Get<engine::VehicleComponent>(vehicleEnt_)
                                : nullptr;

  HudContext hctx;
  hctx.screenW = sw;
  hctx.screenH = sh;
  hctx.fps = GetFPS();
  hctx.camera = camera_;
  hctx.playerPos = pt ? pt->position : Vector3{0, 0, 0};
  hctx.playerHp = playerHp_;
  hctx.playerMaxHp = playerMaxHp_;
  hctx.inVehicle = inVehicle_;
  hctx.vehicleSpeedKmh = vc ? vc->currentSpeed * 3.6f : 0.0f;
  hctx.firstPerson = firstPerson_;
  hctx.rightShoulder = rightShoulder_;
  hctx.role = roleSys_.Role();
  hctx.maskVisible = roleSys_.IsMaskVisible();
  hctx.bounty = roleSys_.Bounty();
  hctx.revealedOnMap = roleSys_.IsRevealedOnMap();
  hctx.globalAlarmActive =
      (zoneManager_.ActiveZone() == ZoneId::LootyBay &&
       lootySim_.IsGlobalAlarmActive()) ||
      (zoneManager_.ActiveZone() == ZoneId::DesertSettlement &&
       desertSim_.ActiveTaxVan().globalAlertActive);
  hctx.activeHotbarSlot = activeHotbarSlot_;
  hctx.channelProgress = channelProgress_;
  hctx.inventoryOpen = inventoryOpen_;
  hctx.bankOpen = bankOpen_;
  hctx.atmOnlyMode = atmOnlyMode_;
  hctx.vehicleTabCargo = vehicleTabCargo_;
  hctx.contextTitle = contextTitle_;
  hctx.contextAction = contextAction_;

  const LootyBaySim *simPtr =
      (zoneManager_.ActiveZone() == ZoneId::LootyBay) ? &lootySim_ : nullptr;
  const HudActions act =
      hud_.Render(hctx, db_, profile_, inv_, zoneManager_, simPtr, popups_, chat_);

  if (tacticalMapOpen_ && zoneManager_.ActiveZone() == ZoneId::LootyBay) {
    if (tacticalMapUi_.Render(sw, sh, uiFont_, lootySim_, hctx.playerPos,
                              roleSys_.IsRevealedOnMap())) {
      tacticalMapOpen_ = false;
      audioMgr_.PlaySlot("ui_close");
    }
  } else if (menuScreen_ == MenuScreen::BlackMarket) {
    const auto bmAct = productMenus_.RenderBlackMarket(sw, sh, uiFont_,
                                                       overworldGrid_, profile_);
    if (bmAct.closeMenu) {
      menuScreen_ = MenuScreen::None;
      audioMgr_.PlaySlot("ui_close");
    } else if (bmAct.buyBlackMarketIdx >= 0) {
      const auto cat = SupportNodesSim::BlackMarketCatalog();
      if (static_cast<size_t>(bmAct.buyBlackMarketIdx) < cat.size()) {
        const auto res = SupportNodesSim::BuyBlackMarketItem(
            cat[static_cast<size_t>(bmAct.buyBlackMarketIdx)], overworldGrid_,
            profile_, inv_, db_);
        audioMgr_.PlaySlot(res.ok ? "ui_purchase" : "ui_error");
        AddChat("[BLACK MARKET]", res.message, res.color);
        AddPopup(res.message, res.color);
        if (res.ok)
          SaveProfile();
      }
    }
  } else if (menuScreen_ == MenuScreen::Pause) {
    const auto pAct = productMenus_.RenderPause(
        sw, sh, uiFont_, zoneManager_.ActiveZone() == ZoneId::LootyBay);
    if (pAct.closeMenu) {
      menuScreen_ = MenuScreen::None;
      audioMgr_.PlaySlot("ui_close");
    } else if (pAct.openTacticalMap) {
      menuScreen_ = MenuScreen::None;
      tacticalMapOpen_ = true;
      audioMgr_.PlaySlot("ui_open");
    } else if (pAct.openOverworld) {
      menuScreen_ = MenuScreen::None;
      TransitionToZone(ZoneId::Overworld);
    } else if (pAct.openSettings) {
      settingsReturnScreen_ = MenuScreen::Pause;
      menuScreen_ = MenuScreen::Settings;
      audioMgr_.PlaySlot("ui_open");
    } else if (pAct.returnToTitle) {
      TransitionToZone(ZoneId::Overworld);
      menuScreen_ = MenuScreen::Title;
    }
  }

  if (act.closeInventory)
    inventoryOpen_ = false;
  if (act.closeBank)
    bankOpen_ = false;
  if (act.takeAllFromVehicle) {
    auto &src = vehicleTabCargo_ ? inv_.vehicleCargo : inv_.vehicleTrunk;
    inv_.TakeAll(src, inv_.bag, db_);
  }
  if (act.openOverworld) {
    TransitionToZone(ZoneId::Overworld);
  }
  if (act.openBankAccount) {
    const auto res = lootySim_.OpenBankAccount(roleSys_, profile_);
    AddChat("[BANCO]", res.message, res.color);
    AddPopup(res.message, res.color);
    if (res.ok)
      SaveProfile();
  }
  if (act.bankDepositAmount > 0) {
    const auto res =
        lootySim_.DepositCleanCash(profile_, act.bankDepositAmount);
    AddChat("[BANCO]", res.message, res.color);
    if (res.ok)
      SaveProfile();
  }
  if (act.bankWithdrawAmount > 0) {
    const auto res =
        lootySim_.WithdrawBankCash(profile_, act.bankWithdrawAmount);
    AddChat("[BANCO]", res.message, res.color);
    if (res.ok)
      SaveProfile();
  }
}

void GrimorHeistApp::SaveProfile() {
  profile_.Save(gameRoot_ / "save_v3.json", inv_);
}

void GrimorHeistApp::OnShutdown(engine::EngineContext &ctx) {
  SaveProfile();
  ctx.window.SetCursorLocked(false);
  hud_.Shutdown();
  tacticalMapUi_.Shutdown();
  uiFont_.Shutdown();
  robAssets_.Shutdown(ctx.assets);
  audioMgr_.Shutdown();
}

} // namespace grimor
