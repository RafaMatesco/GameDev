#include "game_audio.h"

namespace grimor {

void GameAudioBank::Init(engine::AudioServer &audio) {
  if (initialized_ || !audio.IsReady())
    return;
  castFire_ = audio.CreateProceduralSfx(
      {"sfx_fire", 320.0f, 110.0f, 0.22f, 0.25f, 0.45f});
  castWind_ = audio.CreateProceduralSfx(
      {"sfx_wind", 680.0f, 920.0f, 0.16f, 0.20f, 0.55f});
  castGravity_ = audio.CreateProceduralSfx(
      {"sfx_grav", 140.0f, 55.0f, 0.30f, 0.28f, 0.20f});
  castAntiMagic_ = audio.CreateProceduralSfx(
      {"sfx_antimagic", 520.0f, 95.0f, 0.18f, 0.30f, 0.65f});
  castSpatial_ = audio.CreateProceduralSfx(
      {"sfx_spatial", 880.0f, 340.0f, 0.20f, 0.24f, 0.15f});
  manaSkin_ = audio.CreateProceduralSfx(
      {"sfx_manaskin", 420.0f, 640.0f, 0.24f, 0.20f, 0.10f});
  manaZone_ = audio.CreateProceduralSfx(
      {"sfx_manazone", 220.0f, 560.0f, 0.45f, 0.26f, 0.15f});
  vaultBreak_ = audio.CreateProceduralSfx(
      {"sfx_vault", 180.0f, 65.0f, 0.38f, 0.32f, 0.50f});
  reward_ = audio.CreateProceduralSfx(
      {"sfx_reward", 580.0f, 880.0f, 0.18f, 0.22f, 0.0f});
  eclipseBell_ = audio.CreateProceduralSfx(
      {"sfx_eclipse", 196.0f, 146.0f, 0.65f, 0.30f, 0.05f});
  initialized_ = true;
}

void GameAudioBank::PlayCast(engine::AudioServer &audio,
                             MagicAttribute attr) const {
  if (!initialized_)
    return;
  switch (attr) {
  case MagicAttribute::Fire: audio.Play(castFire_, 1.0f); break;
  case MagicAttribute::Wind: audio.Play(castWind_, 1.05f); break;
  case MagicAttribute::Gravity: audio.Play(castGravity_, 0.95f); break;
  case MagicAttribute::AntiMagic: audio.Play(castAntiMagic_, 1.0f); break;
  case MagicAttribute::Spatial: audio.Play(castSpatial_, 1.1f); break;
  case MagicAttribute::Darkness: audio.Play(castAntiMagic_, 0.8f); break;
  default: audio.Play(castWind_, 0.9f); break;
  }
}

void GameAudioBank::PlayAntiMagicNullify(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(castAntiMagic_, 1.25f);
}

void GameAudioBank::PlayManaSkin(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(manaSkin_, 1.0f);
}

void GameAudioBank::PlayManaZone(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(manaZone_, 1.0f);
}

void GameAudioBank::PlayVaultBreak(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(vaultBreak_, 1.0f);
}

void GameAudioBank::PlayReward(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(reward_, 1.0f);
}

void GameAudioBank::PlayEclipseBell(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(eclipseBell_, 1.0f);
}

} // namespace grimor
