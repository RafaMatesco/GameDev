#pragma once

#include "../data/grimoire_types.h"
#include "engine/servers/audio_server.h"

namespace grimor {

// Banco de efeitos sonoros procedurais ligados ao AudioServer da ArcaneEngine.
// Zero dependência de arquivos .ogg/.wav externos; pronto para combate e UI.
class GameAudioBank {
public:
  void Init(engine::AudioServer &audio);

  void PlayCast(engine::AudioServer &audio, MagicAttribute attr) const;
  void PlayAntiMagicNullify(engine::AudioServer &audio) const;
  void PlayManaSkin(engine::AudioServer &audio) const;
  void PlayManaZone(engine::AudioServer &audio) const;
  void PlayVaultBreak(engine::AudioServer &audio) const;
  void PlayReward(engine::AudioServer &audio) const;
  void PlayEclipseBell(engine::AudioServer &audio) const;

private:
  engine::SfxClip castFire_{};
  engine::SfxClip castWind_{};
  engine::SfxClip castGravity_{};
  engine::SfxClip castAntiMagic_{};
  engine::SfxClip castSpatial_{};
  engine::SfxClip manaSkin_{};
  engine::SfxClip manaZone_{};
  engine::SfxClip vaultBreak_{};
  engine::SfxClip reward_{};
  engine::SfxClip eclipseBell_{};
  bool initialized_ = false;
};

} // namespace grimor
