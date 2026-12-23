#pragma once

#include "../data/game_types.h"
#include "engine/core/event_bus.h"
#include "engine/servers/audio_server.h"

// Diretor de Áudio da Camada de Jogo (GameAudioDirector):
// Assina os eventos de gameplay no EventBus (disparos, impactos/abates, abertura de cofres, extração e poções)
// e expõe feedback sonoro semântico para a camada de UI, delegando toda operação de hardware ao engine::AudioServer.
class GameAudioDirector {
public:
    void Init(engine::AudioServer& audioServer, engine::EventBus& events);

    void PlayCast(ClassType type);
    void PlayHit(bool isKill = false);
    void PlayPickup();
    void PlayVaultOpen();
    void PlayExtract();

    // Feedbacks dedicados de Interface (UI)
    void PlayUIHover();
    void PlayUIClick();
    void PlayUIDragStart();
    void PlayUIDrop();
    void PlayUIEquip();
    void PlayUISell();
    void PlayUIError();
    void PlayUIOpen();
    void PlayUIClose();

private:
    engine::AudioServer* server_ = nullptr;

    engine::SfxClip castFire_{};
    engine::SfxClip castGravity_{};
    engine::SfxClip hit_{};
    engine::SfxClip pickup_{};
    engine::SfxClip vaultOpen_{};
    engine::SfxClip extract_{};

    engine::SfxClip uiHover_{};
    engine::SfxClip uiClick_{};
    engine::SfxClip uiDragStart_{};
    engine::SfxClip uiDrop_{};
    engine::SfxClip uiEquip_{};
    engine::SfxClip uiSell_{};
    engine::SfxClip uiError_{};
    engine::SfxClip uiOpen_{};
    engine::SfxClip uiClose_{};

    double lastHoverTime_ = 0.0;
};
