#include "audio.h"

#include <cmath>
#include <cstdlib>
#include <vector>

static Sound MakeToneSound(float startFreq, float endFreq, float durationSec, float volume, float noiseMix = 0.0f) {
    const int sampleRate = 22050;
    const int frameCount = static_cast<int>(sampleRate * durationSec);
    std::vector<short> samples(frameCount);

    float phase = 0.0f;
    for (int i = 0; i < frameCount; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(frameCount);
        float freq = startFreq + (endFreq - startFreq) * t;
        float attack = (t < 0.08f) ? (t / 0.08f) : 1.0f;
        float env = attack * (1.0f - t) * (1.0f - t);
        phase += (2.0f * 3.14159265f * freq) / static_cast<float>(sampleRate);
        float tone = std::sin(phase) + 0.25f * std::sin(phase * 2.0f);
        float noise = ((static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f);
        float s = ((1.0f - noiseMix) * tone + noiseMix * noise) * env * volume;
        if (s > 1.0f) s = 1.0f;
        if (s < -1.0f) s = -1.0f;
        samples[i] = static_cast<short>(s * 32767.0f);
    }

    Wave wave{};
    wave.frameCount = static_cast<unsigned int>(frameCount);
    wave.sampleRate = static_cast<unsigned int>(sampleRate);
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples.data();

    return LoadSoundFromWave(wave);
}

void SoundSystem::Init() {
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        return;
    }

    castFire_    = MakeToneSound(520.0f, 220.0f, 0.14f, 0.22f, 0.12f);
    castGravity_ = MakeToneSound(240.0f, 110.0f, 0.22f, 0.28f, 0.05f);
    pickup_      = MakeToneSound(580.0f, 880.0f, 0.10f, 0.20f);
    vaultOpen_   = MakeToneSound(360.0f, 720.0f, 0.26f, 0.24f);
    extract_     = MakeToneSound(440.0f, 880.0f, 0.45f, 0.26f);

    uiHover_     = MakeToneSound(920.0f, 1080.0f, 0.025f, 0.07f);
    uiClick_     = MakeToneSound(660.0f, 520.0f,  0.045f, 0.16f);
    uiDragStart_ = MakeToneSound(420.0f, 640.0f,  0.065f, 0.18f, 0.06f);
    uiDrop_      = MakeToneSound(540.0f, 340.0f,  0.070f, 0.20f, 0.08f);
    uiEquip_     = MakeToneSound(480.0f, 960.0f,  0.140f, 0.22f);
    uiSell_      = MakeToneSound(740.0f, 1180.0f, 0.130f, 0.21f);
    uiError_     = MakeToneSound(190.0f, 130.0f,  0.150f, 0.22f, 0.10f);
    uiOpen_      = MakeToneSound(340.0f, 580.0f,  0.095f, 0.17f);
    uiClose_     = MakeToneSound(520.0f, 300.0f,  0.085f, 0.16f);
    footstep_    = MakeToneSound(140.0f,  85.0f,  0.055f, 0.09f, 0.45f);
    ambientPad_  = MakeToneSound(174.0f, 174.0f,  2.200f, 0.035f, 0.15f);
    ready_ = true;
}

void SoundSystem::Shutdown() {
    if (!ready_) return;
    UnloadSound(castFire_);
    UnloadSound(castGravity_);
    UnloadSound(pickup_);
    UnloadSound(vaultOpen_);
    UnloadSound(extract_);
    UnloadSound(footstep_);
    UnloadSound(ambientPad_);
    UnloadSound(uiHover_);
    UnloadSound(uiClick_);
    UnloadSound(uiDragStart_);
    UnloadSound(uiDrop_);
    UnloadSound(uiEquip_);
    UnloadSound(uiSell_);
    UnloadSound(uiError_);
    UnloadSound(uiOpen_);
    UnloadSound(uiClose_);
    CloseAudioDevice();
    ready_ = false;
}

void SoundSystem::PlayCast(ClassType type) {
    if (!ready_) return;
    PlaySound(type == ClassType::FireMage ? castFire_ : castGravity_);
}

void SoundSystem::PlayPickup() {
    if (!ready_) return;
    PlaySound(pickup_);
}

void SoundSystem::PlayVaultOpen() {
    if (!ready_) return;
    PlaySound(vaultOpen_);
}

void SoundSystem::PlayExtract() {
    if (!ready_) return;
    PlaySound(extract_);
}

void SoundSystem::PlayUIHover() {
    if (!ready_) return;
    double now = GetTime();
    if (now - lastHoverTime_ >= 0.04) {
        lastHoverTime_ = now;
        PlaySound(uiHover_);
    }
}

void SoundSystem::PlayUIClick() {
    if (!ready_) return;
    PlaySound(uiClick_);
}

void SoundSystem::PlayUIDragStart() {
    if (!ready_) return;
    PlaySound(uiDragStart_);
}

void SoundSystem::PlayUIDrop() {
    if (!ready_) return;
    PlaySound(uiDrop_);
}

void SoundSystem::PlayUIEquip() {
    if (!ready_) return;
    PlaySound(uiEquip_);
}

void SoundSystem::PlayUISell() {
    if (!ready_) return;
    PlaySound(uiSell_);
}

void SoundSystem::PlayUIError() {
    if (!ready_) return;
    PlaySound(uiError_);
}

void SoundSystem::PlayUIOpen() {
    if (!ready_) return;
    PlaySound(uiOpen_);
}

void SoundSystem::PlayUIClose() {
    if (!ready_) return;
    PlaySound(uiClose_);
}

void SoundSystem::PlayFootstep() {
    if (!ready_) return;
    PlaySound(footstep_);
}

void SoundSystem::UpdateAmbient(bool moving, bool grounded, float dt) {
    if (!ready_) return;
    if (!IsSoundPlaying(ambientPad_)) {
        PlaySound(ambientPad_);
    }
    if (moving && grounded) {
        stepTimer_ += dt;
        if (stepTimer_ >= 0.36f) {
            stepTimer_ = 0.0f;
            PlaySound(footstep_);
        }
    } else {
        stepTimer_ = 0.25f;
    }
}
