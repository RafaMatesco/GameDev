#include "game_audio.h"

namespace grimor {

void GameAudioBank::Init(const std::filesystem::path &assetsRoot,
                         engine::AudioServer &audio) {
  if (initialized_ || !audio.IsReady())
    return;

  auto sfxPath = [&](const char *file) -> std::string {
    return (assetsRoot / "sfx" / file).string();
  };

  castFire_ = audio.LoadSfxOrProcedural(
      sfxPath("cast_fire.ogg").c_str(), 0.75f,
      {"sfx_fire", 320.0f, 110.0f, 0.22f, 0.25f, 0.45f});
  castGravity_ = audio.LoadSfxOrProcedural(
      sfxPath("cast_grav.ogg").c_str(), 0.75f,
      {"sfx_grav", 140.0f, 55.0f, 0.30f, 0.28f, 0.20f});
  hit_ = audio.LoadSfxOrProcedural(
      sfxPath("hit.ogg").c_str(), 0.70f,
      {"sfx_hit", 260.0f, 90.0f, 0.14f, 0.28f, 0.55f});
  vaultBreak_ = audio.LoadSfxOrProcedural(
      sfxPath("vault_open.ogg").c_str(), 0.85f,
      {"sfx_vault", 180.0f, 65.0f, 0.38f, 0.32f, 0.50f});
  extract_ = audio.LoadSfxOrProcedural(
      sfxPath("extract.ogg").c_str(), 0.80f,
      {"sfx_extract", 520.0f, 820.0f, 0.24f, 0.24f, 0.0f});
  sell_ = audio.LoadSfxOrProcedural(
      sfxPath("ui_sell.ogg").c_str(), 0.75f,
      {"sfx_sell", 580.0f, 880.0f, 0.18f, 0.22f, 0.0f});
  uiOpen_ = audio.LoadSfxOrProcedural(
      sfxPath("ui_open.ogg").c_str(), 0.65f,
      {"sfx_ui_open", 420.0f, 620.0f, 0.10f, 0.16f, 0.0f});
  uiClose_ = audio.LoadSfxOrProcedural(
      sfxPath("ui_close.ogg").c_str(), 0.65f,
      {"sfx_ui_close", 520.0f, 340.0f, 0.10f, 0.16f, 0.0f});
  uiEquip_ = audio.LoadSfxOrProcedural(
      sfxPath("ui_equip.ogg").c_str(), 0.75f,
      {"sfx_ui_equip", 480.0f, 740.0f, 0.14f, 0.20f, 0.0f});
  uiClick_ = audio.LoadSfxOrProcedural(
      sfxPath("ui_click.ogg").c_str(), 0.60f,
      {"sfx_ui_click", 660.0f, 540.0f, 0.06f, 0.15f, 0.0f});
  uiError_ = audio.LoadSfxOrProcedural(
      sfxPath("ui_error.ogg").c_str(), 0.70f,
      {"sfx_ui_error", 220.0f, 150.0f, 0.16f, 0.22f, 0.1f});

  // Complementos procedurais para atributos/técnicas específicas
  castWind_ = audio.CreateProceduralSfx(
      {"sfx_wind", 680.0f, 920.0f, 0.16f, 0.20f, 0.55f});
  castAntiMagic_ = audio.CreateProceduralSfx(
      {"sfx_antimagic", 520.0f, 95.0f, 0.18f, 0.30f, 0.65f});
  castSpatial_ = audio.CreateProceduralSfx(
      {"sfx_spatial", 880.0f, 340.0f, 0.20f, 0.24f, 0.15f});
  manaSkin_ = audio.CreateProceduralSfx(
      {"sfx_manaskin", 420.0f, 640.0f, 0.24f, 0.20f, 0.10f});
  manaZone_ = audio.CreateProceduralSfx(
      {"sfx_manazone", 220.0f, 560.0f, 0.45f, 0.26f, 0.15f});
  eclipseBell_ = audio.CreateProceduralSfx(
      {"sfx_eclipse", 196.0f, 146.0f, 0.65f, 0.30f, 0.05f});

  initialized_ = true;
}

void GameAudioBank::PlayCast(engine::AudioServer &audio,
                             MagicAttribute attr) const {
  if (!initialized_)
    return;
  switch (attr) {
  case MagicAttribute::Fire:      audio.Play(castFire_, 1.0f); break;
  case MagicAttribute::Wind:      audio.Play(castWind_, 1.05f); break;
  case MagicAttribute::Gravity:   audio.Play(castGravity_, 0.95f); break;
  case MagicAttribute::AntiMagic: audio.Play(castAntiMagic_, 1.0f); break;
  case MagicAttribute::Spatial:   audio.Play(castSpatial_, 1.1f); break;
  case MagicAttribute::Darkness:  audio.Play(castGravity_, 0.8f); break;
  case MagicAttribute::Water:     audio.Play(castWind_, 0.85f); break;
  case MagicAttribute::Paint:     audio.Play(castSpatial_, 1.25f); break;
  case MagicAttribute::Chains:    audio.Play(castFire_, 1.2f); break;
  default:                        audio.Play(castFire_, 1.0f); break;
  }
}

void GameAudioBank::PlayAntiMagicNullify(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(castAntiMagic_, 1.25f);
}

void GameAudioBank::PlayHit(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(hit_, 1.0f);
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

void GameAudioBank::PlayExtract(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(extract_, 1.0f);
}

void GameAudioBank::PlaySell(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(sell_, 1.0f);
}

void GameAudioBank::PlayUiOpen(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(uiOpen_, 1.0f);
}

void GameAudioBank::PlayUiClose(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(uiClose_, 1.0f);
}

void GameAudioBank::PlayUiEquip(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(uiEquip_, 1.0f);
}

void GameAudioBank::PlayUiClick(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(uiClick_, 1.0f);
}

void GameAudioBank::PlayUiError(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(uiError_, 1.0f);
}

void GameAudioBank::PlayEclipseBell(engine::AudioServer &audio) const {
  if (initialized_)
    audio.Play(eclipseBell_, 1.0f);
}

} // namespace grimor
