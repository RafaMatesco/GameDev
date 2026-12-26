#pragma once

#include "../data/grimoire_types.h"
#include "engine/servers/audio_server.h"

#include <filesystem>

namespace grimor {

// Banco de efeitos sonoros: carrega arquivos .ogg/.wav reais de assets/sfx/
// com fallback automático para síntese procedural no AudioServer.
class GameAudioBank {
public:
  void Init(const std::filesystem::path &assetsRoot,
            engine::AudioServer &audio);

  void PlayCast(engine::AudioServer &audio, MagicAttribute attr) const;
  void PlayAntiMagicNullify(engine::AudioServer &audio) const;
  void PlayHit(engine::AudioServer &audio) const;
  void PlayManaSkin(engine::AudioServer &audio) const;
  void PlayManaZone(engine::AudioServer &audio) const;
  void PlayVaultBreak(engine::AudioServer &audio) const;
  void PlayExtract(engine::AudioServer &audio) const;
  void PlaySell(engine::AudioServer &audio) const;
  void PlayUiOpen(engine::AudioServer &audio) const;
  void PlayUiClose(engine::AudioServer &audio) const;
  void PlayUiEquip(engine::AudioServer &audio) const;
  void PlayUiClick(engine::AudioServer &audio) const;
  void PlayUiError(engine::AudioServer &audio) const;
  void PlayEclipseBell(engine::AudioServer &audio) const;

private:
  engine::SfxClip castFire_{};
  engine::SfxClip castWind_{};
  engine::SfxClip castGravity_{};
  engine::SfxClip castAntiMagic_{};
  engine::SfxClip castSpatial_{};
  engine::SfxClip hit_{};
  engine::SfxClip manaSkin_{};
  engine::SfxClip manaZone_{};
  engine::SfxClip vaultBreak_{};
  engine::SfxClip extract_{};
  engine::SfxClip sell_{};
  engine::SfxClip uiOpen_{};
  engine::SfxClip uiClose_{};
  engine::SfxClip uiEquip_{};
  engine::SfxClip uiClick_{};
  engine::SfxClip uiError_{};
  engine::SfxClip eclipseBell_{};
  bool initialized_ = false;
};

} // namespace grimor
