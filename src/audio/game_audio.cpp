#include "game_audio.h"

namespace grimor {

// Áudio desativado temporariamente — será substituído por SFX dedicados
// em uma etapa futura. Mantém a API pública limpa sem reproduzir sons.
void GameAudioBank::Init(const std::filesystem::path &,
                         engine::AudioServer &) {
  initialized_ = false;
}

void GameAudioBank::PlayCast(engine::AudioServer &, MagicAttribute) const {}
void GameAudioBank::PlayAntiMagicNullify(engine::AudioServer &) const {}
void GameAudioBank::PlayHit(engine::AudioServer &) const {}
void GameAudioBank::PlayManaSkin(engine::AudioServer &) const {}
void GameAudioBank::PlayManaZone(engine::AudioServer &) const {}
void GameAudioBank::PlayVaultBreak(engine::AudioServer &) const {}
void GameAudioBank::PlayExtract(engine::AudioServer &) const {}
void GameAudioBank::PlaySell(engine::AudioServer &) const {}
void GameAudioBank::PlayUiOpen(engine::AudioServer &) const {}
void GameAudioBank::PlayUiClose(engine::AudioServer &) const {}
void GameAudioBank::PlayUiEquip(engine::AudioServer &) const {}
void GameAudioBank::PlayUiClick(engine::AudioServer &) const {}
void GameAudioBank::PlayUiError(engine::AudioServer &) const {}
void GameAudioBank::PlayEclipseBell(engine::AudioServer &) const {}

} // namespace grimor
