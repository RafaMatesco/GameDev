#include "audio.h"

#include <cmath>
#include <cstdlib>
#include <vector>

static Sound MakeToneSound(float startFreq, float endFreq, float durationSec, float volume) {
    const int sampleRate = 22050;
    const int frameCount = static_cast<int>(sampleRate * durationSec);
    std::vector<short> samples(frameCount);

    float phase = 0.0f;
    for (int i = 0; i < frameCount; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(frameCount);
        float freq = startFreq + (endFreq - startFreq) * t;
        float env = (1.0f - t) * (1.0f - t); // decay suave
        phase += (2.0f * 3.14159265f * freq) / static_cast<float>(sampleRate);
        float s = std::sin(phase) * env * volume;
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

    castFire_    = MakeToneSound(520.0f, 220.0f, 0.14f, 0.22f);
    castGravity_ = MakeToneSound(240.0f, 110.0f, 0.22f, 0.28f);
    pickup_      = MakeToneSound(580.0f, 880.0f, 0.10f, 0.20f);
    vaultOpen_   = MakeToneSound(360.0f, 720.0f, 0.26f, 0.24f);
    extract_     = MakeToneSound(440.0f, 880.0f, 0.45f, 0.26f);
    ready_ = true;
}

void SoundSystem::Shutdown() {
    if (!ready_) return;
    UnloadSound(castFire_);
    UnloadSound(castGravity_);
    UnloadSound(pickup_);
    UnloadSound(vaultOpen_);
    UnloadSound(extract_);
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
