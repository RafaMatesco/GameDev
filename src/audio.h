#pragma once

#include "raylib.h"
#include "magic.h"

class SoundSystem {
public:
    void Init();
    void Shutdown();

    void PlayCast(ClassType type);
    void PlayPickup();
    void PlayVaultOpen();
    void PlayExtract();

    // Efeitos sonoros dedicados de Interface (UI)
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
    bool ready_ = false;
    Sound castFire_{};
    Sound castGravity_{};
    Sound pickup_{};
    Sound vaultOpen_{};
    Sound extract_{};

    Sound uiHover_{};
    Sound uiClick_{};
    Sound uiDragStart_{};
    Sound uiDrop_{};
    Sound uiEquip_{};
    Sound uiSell_{};
    Sound uiError_{};
    Sound uiOpen_{};
    Sound uiClose_{};
    double lastHoverTime_ = 0.0;
};
