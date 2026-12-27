#include "audio_manager.h"

#include "engine/platform/file_io.h"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace grimor {

bool AudioManager::Init(const std::filesystem::path &gameRoot,
                        engine::AudioServer *audioServer) {
  audio_ = audioServer;
  slots_.clear();
  activeMusicSlot_.clear();
  initialized_ = false;

  const auto manifestPath = gameRoot / "assets" / "data" / "audio_manifest.json";
  std::string text;
  if (!engine::ReadFileToString(manifestPath, text))
    return false;

  nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
  if (j.is_discarded() || !j.is_object())
    return false;

  if (j.contains("buses") && j["buses"].is_object()) {
    const auto &b = j["buses"];
    volumes_.master = std::clamp(b.value("master", 0.85f), 0.0f, 1.0f);
    volumes_.music = std::clamp(b.value("music", 0.60f), 0.0f, 1.0f);
    volumes_.sfx = std::clamp(b.value("sfx", 0.85f), 0.0f, 1.0f);
    volumes_.ui = std::clamp(b.value("ui", 0.75f), 0.0f, 1.0f);
    volumes_.ambience = std::clamp(b.value("ambience", 0.65f), 0.0f, 1.0f);
  }

  if (j.contains("slots") && j["slots"].is_object()) {
    for (auto it = j["slots"].begin(); it != j["slots"].end(); ++it) {
      if (!it.value().is_object())
        continue;
      AudioSlotEntry entry;
      entry.id = it.key();
      entry.bus = it.value().value("bus", std::string("sfx"));
      entry.path = it.value().value("path", std::string(""));
      entry.loop = it.value().value("loop", false);

      // Carrega apenas se o arquivo existir no disco; caso contrario, fallback
      // silencioso seguro (sem erro nem warning).
      const auto fullPath = gameRoot / entry.path;
      if (audio_ && !entry.path.empty() && std::filesystem::exists(fullPath)) {
        entry.loadedOnDisk = true;
      }
      slots_[entry.id] = std::move(entry);
    }
  }

  initialized_ = !slots_.empty();
  return initialized_;
}

void AudioManager::Shutdown() {
  slots_.clear();
  activeMusicSlot_.clear();
  audio_ = nullptr;
  initialized_ = false;
}

void AudioManager::SetBusVolume(const std::string &bus, float vol) {
  const float v = std::clamp(vol, 0.0f, 1.0f);
  if (bus == "master") {
    volumes_.master = v;
    if (audio_)
      audio_->SetMasterVolume(v);
  } else if (bus == "music") volumes_.music = v;
  else if (bus == "sfx") volumes_.sfx = v;
  else if (bus == "ui") volumes_.ui = v;
  else if (bus == "ambience") volumes_.ambience = v;
}

float AudioManager::EffectiveVolume(const std::string &bus) const {
  float b = volumes_.sfx;
  if (bus == "master") return volumes_.master;
  if (bus == "music") b = volumes_.music;
  else if (bus == "ui") b = volumes_.ui;
  else if (bus == "ambience") b = volumes_.ambience;
  return std::clamp(volumes_.master * b, 0.0f, 1.0f);
}

bool AudioManager::PlaySlot(const std::string &slotId) {
  auto it = slots_.find(slotId);
  if (it == slots_.end())
    return false;
  const float gain = EffectiveVolume(it->second.bus);
  if (audio_ && it->second.loadedOnDisk && gain > 0.001f) {
    if (it->second.bus == "music") {
      audio_->StartMusic(it->second.path.c_str(), gain);
    } else if (it->second.clip.handle.IsValid()) {
      audio_->Play(it->second.clip, 1.0f);
    }
  }
  // Fallback silencioso seguro retorna true para slots validos no manifesto
  return true;
}

void AudioManager::SetZoneMusic(ZoneId zone, bool alertActive) {
  std::string next = "music_overworld";
  if (zone == ZoneId::LootyBay) {
    next = alertActive ? "music_heist_alert" : "music_looty_bay";
  } else if (zone == ZoneId::HubMotel) {
    next = "music_hub_motel";
  } else if (zone == ZoneId::Overworld) {
    next = "music_overworld";
  }
  if (next != activeMusicSlot_) {
    activeMusicSlot_ = next;
    PlaySlot(activeMusicSlot_);
  }
}

} // namespace grimor
