#include "game_audio.h"
#include "../data/game_catalog.h"
#include "../events/game_events.h"

void GameAudioDirector::Init(engine::AudioServer& audioServer, engine::EventBus& events) {
    server_ = &audioServer;

    castFire_    = audioServer.LoadSfxOrProcedural("assets/sfx/cast_fire.ogg",  0.32f, { "cast_fire",  520.0f,  220.0f, 0.140f, 0.22f, 0.12f });
    castGravity_ = audioServer.LoadSfxOrProcedural("assets/sfx/cast_grav.ogg",  0.36f, { "cast_grav",  240.0f,  110.0f, 0.220f, 0.28f, 0.05f });
    hit_         = audioServer.LoadSfxOrProcedural("assets/sfx/hit.ogg",        0.45f, { "hit",        680.0f,  420.0f, 0.055f, 0.20f, 0.20f });
    pickup_      = audioServer.LoadSfxOrProcedural("assets/sfx/ui_equip.ogg",   0.38f, { "pickup",     580.0f,  880.0f, 0.100f, 0.20f, 0.00f });
    vaultOpen_   = audioServer.LoadSfxOrProcedural("assets/sfx/vault_open.wav", 0.55f, { "vault_open", 360.0f,  720.0f, 0.260f, 0.24f, 0.00f });
    extract_     = audioServer.LoadSfxOrProcedural("assets/sfx/extract.ogg",    0.45f, { "extract",    440.0f,  880.0f, 0.450f, 0.26f, 0.00f });

    uiHover_     = audioServer.LoadSfxOrProcedural("assets/sfx/ui_hover.ogg",   0.22f, { "ui_hover",   920.0f, 1080.0f, 0.025f, 0.07f, 0.00f });
    uiClick_     = audioServer.LoadSfxOrProcedural("assets/sfx/ui_click.ogg",   0.38f, { "ui_click",   660.0f,  520.0f, 0.045f, 0.16f, 0.00f });
    uiDragStart_ = audioServer.LoadSfxOrProcedural("assets/sfx/ui_drag.ogg",    0.35f, { "ui_drag",    420.0f,  640.0f, 0.065f, 0.18f, 0.06f });
    uiDrop_      = audioServer.LoadSfxOrProcedural("assets/sfx/ui_drop.ogg",    0.38f, { "ui_drop",    540.0f,  340.0f, 0.070f, 0.20f, 0.08f });
    uiEquip_     = audioServer.LoadSfxOrProcedural("assets/sfx/ui_equip.ogg",   0.42f, { "ui_equip",   480.0f,  960.0f, 0.140f, 0.22f, 0.00f });
    uiSell_      = audioServer.LoadSfxOrProcedural("assets/sfx/ui_sell.ogg",    0.50f, { "ui_sell",    740.0f, 1180.0f, 0.130f, 0.21f, 0.00f });
    uiError_     = audioServer.LoadSfxOrProcedural("assets/sfx/ui_error.ogg",   0.40f, { "ui_error",   190.0f,  130.0f, 0.150f, 0.22f, 0.10f });
    uiOpen_      = audioServer.LoadSfxOrProcedural("assets/sfx/ui_open.ogg",    0.45f, { "ui_open",    340.0f,  580.0f, 0.095f, 0.17f, 0.00f });
    uiClose_     = audioServer.LoadSfxOrProcedural("assets/sfx/ui_close.ogg",   0.42f, { "ui_close",   520.0f,  300.0f, 0.085f, 0.16f, 0.00f });

    audioServer.StartMusic("assets/music/explore.ogg", 0.25f);

    // Assinatura desacoplada de eventos de gameplay (substitui polling manual e ativa sons antes órfãos!)
    events.Subscribe<EvSpellCast>([this](const EvSpellCast& ev) {
        if (ev.slot == 0) {
            PlayCast(ev.casterClass);
        }
    });
    events.Subscribe<EvDamageDealt>([this](const EvDamageDealt& ev) {
        PlayHit(ev.killed);
    });
    events.Subscribe<EvVaultOpened>([this](const EvVaultOpened&) {
        PlayVaultOpen();
    });
    events.Subscribe<EvRunEnded>([this](const EvRunEnded& ev) {
        if (ev.extracted) {
            PlayExtract();
        } else {
            PlayUIError();
        }
    });
    events.Subscribe<EvConsumableUsed>([this](const EvConsumableUsed&) {
        PlayPickup();
    });
}

void GameAudioDirector::PlayCast(ClassType type) {
    if (!server_) return;
    const ClassGrimoireDef& def = GetClassDef(type);
    server_->Play(def.usesGravityCastSfx ? castGravity_ : castFire_, def.castSfxPitch);
}

void GameAudioDirector::PlayHit(bool isKill)   { if (server_) server_->Play(hit_, isKill ? 1.25f : 1.0f); }
void GameAudioDirector::PlayPickup()           { if (server_) server_->Play(pickup_); }
void GameAudioDirector::PlayVaultOpen()        { if (server_) server_->Play(vaultOpen_); }
void GameAudioDirector::PlayExtract()          { if (server_) server_->Play(extract_); }
void GameAudioDirector::PlayUIHover()          { if (server_) server_->PlayThrottled(uiHover_, 0.04, lastHoverTime_); }
void GameAudioDirector::PlayUIClick()          { if (server_) server_->Play(uiClick_); }
void GameAudioDirector::PlayUIDragStart()      { if (server_) server_->Play(uiDragStart_); }
void GameAudioDirector::PlayUIDrop()           { if (server_) server_->Play(uiDrop_); }
void GameAudioDirector::PlayUIEquip()          { if (server_) server_->Play(uiEquip_); }
void GameAudioDirector::PlayUISell()           { if (server_) server_->Play(uiSell_); }
void GameAudioDirector::PlayUIError()          { if (server_) server_->Play(uiError_); }
void GameAudioDirector::PlayUIOpen()           { if (server_) server_->Play(uiOpen_); }
void GameAudioDirector::PlayUIClose()          { if (server_) server_->Play(uiClose_); }
