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

private:
    bool ready_ = false;
    Sound castFire_{};
    Sound castGravity_{};
    Sound pickup_{};
    Sound vaultOpen_{};
    Sound extract_{};
};
