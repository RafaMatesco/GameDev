#pragma once

#include "../world/rob_run_world_types.h"
#include "engine/servers/audio_server.h"

#include <filesystem>
#include <string>
#include <unordered_map>

namespace grimor {

struct AudioBusVolumes {
  float master = 0.85f;
  float music = 0.60f;
  float sfx = 0.85f;
  float ui = 0.75f;
  float ambience = 0.65f;
};

struct AudioSlotEntry {
  std::string id;
  std::string bus;
  std::string path;
  bool loop = false;
  bool loadedOnDisk = false;
  engine::SfxClip clip{};
};

// AudioManager guiado por assets/data/audio_manifest.json.
// Politica inviolavel: NUNCA gera arquivos de audio; slots sem arquivo em disco
// operam em fallback silencioso seguro (zero erros/crashes).
class AudioManager {
public:
  bool Init(const std::filesystem::path &gameRoot,
            engine::AudioServer *audioServer = nullptr);
  void Shutdown();

  bool IsInitialized() const { return initialized_; }
  size_t SlotCount() const { return slots_.size(); }
  bool HasSlot(const std::string &slotId) const {
    return slots_.find(slotId) != slots_.end();
  }

  AudioBusVolumes &Volumes() { return volumes_; }
  const AudioBusVolumes &Volumes() const { return volumes_; }
  void SetBusVolume(const std::string &bus, float vol);
  float EffectiveVolume(const std::string &bus) const;

  // Dispara qualquer slot do manifesto (fallback silencioso seguro se ausente)
  bool PlaySlot(const std::string &slotId);
  void SetZoneMusic(ZoneId zone, bool alertActive = false);
  const std::string &ActiveMusicSlot() const { return activeMusicSlot_; }

private:
  engine::AudioServer *audio_ = nullptr;
  AudioBusVolumes volumes_{};
  std::unordered_map<std::string, AudioSlotEntry> slots_;
  std::string activeMusicSlot_;
  bool initialized_ = false;
};

} // namespace grimor
