#include "game_session_net.h"

#include <algorithm>
#include <cstring>

namespace grimor {

namespace {

enum class PacketType : uint8_t { Snapshot = 1, Chat = 2 };

#pragma pack(push, 1)
struct SnapshotPacket {
  uint8_t type = static_cast<uint8_t>(PacketType::Snapshot);
  uint32_t senderId = 0;
  float px = 0, py = 0, pz = 0;
  float yawDeg = 0;
  float hp = 100.0f;
  float maxHp = 100.0f;
  uint8_t role = 0;
  uint8_t attribute = 0;
  uint8_t manaZone = 0;
  char name[24]{};
};

struct ChatPacket {
  uint8_t type = static_cast<uint8_t>(PacketType::Chat);
  char sender[24]{};
  char text[120]{};
};
#pragma pack(pop)

} // namespace

bool GameSessionNet::StartHost(uint16_t port) {
  remotes_.clear();
  return transport_.StartHost(port);
}

bool GameSessionNet::JoinHost(const std::string &ip, uint16_t port) {
  remotes_.clear();
  return transport_.ConnectClient(ip, port);
}

void GameSessionNet::Stop() {
  transport_.Stop();
  remotes_.clear();
}

void GameSessionNet::SendChat(const std::string &sender,
                              const std::string &text) {
  if (!transport_.IsRunning())
    return;
  ChatPacket pkt{};
  std::strncpy(pkt.sender, sender.c_str(), sizeof(pkt.sender) - 1);
  std::strncpy(pkt.text, text.c_str(), sizeof(pkt.text) - 1);
  transport_.Broadcast(&pkt, sizeof(pkt));
}

void GameSessionNet::Tick(float dt, const std::string &localName,
                          Vector3 localPos, float localYaw, float localHp,
                          float localMaxHp, PlayerRole role,
                          MagicAttribute attr, bool manaZoneActive,
                          std::vector<ChatMessage> &chatOut) {
  if (!transport_.IsRunning())
    return;

  // Envia snapshot a 20 Hz
  sendAccum_ += dt;
  if (sendAccum_ >= 0.05f) {
    sendAccum_ = 0.0f;
    SnapshotPacket pkt{};
    pkt.senderId = 0;
    pkt.px = localPos.x;
    pkt.py = localPos.y;
    pkt.pz = localPos.z;
    pkt.yawDeg = localYaw;
    pkt.hp = localHp;
    pkt.maxHp = localMaxHp;
    pkt.role = static_cast<uint8_t>(role);
    pkt.attribute = static_cast<uint8_t>(attr);
    pkt.manaZone = manaZoneActive ? 1 : 0;
    std::strncpy(pkt.name, localName.c_str(), sizeof(pkt.name) - 1);
    transport_.Broadcast(&pkt, sizeof(pkt));
  }

  // Drena todos os pacotes recebidos
  uint8_t buf[engine::UdpTransport::kMaxPacketBytes];
  uint32_t peerId = 0;
  size_t n = 0;
  while ((n = transport_.PollPacket(peerId, buf, sizeof(buf))) > 0) {
    const auto ptype = static_cast<PacketType>(buf[0]);
    if (ptype == PacketType::Snapshot && n >= sizeof(SnapshotPacket)) {
      SnapshotPacket pkt{};
      std::memcpy(&pkt, buf, sizeof(pkt));
      const uint32_t effectiveId = transport_.IsHost() ? peerId : pkt.senderId;

      RemotePlayerState *rp = nullptr;
      for (auto &r : remotes_) {
        if (r.peerId == effectiveId) {
          rp = &r;
          break;
        }
      }
      if (!rp) {
        remotes_.push_back(RemotePlayerState{effectiveId});
        rp = &remotes_.back();
      }
      rp->name = pkt.name[0] ? std::string(pkt.name)
                             : ("Mago_" + std::to_string(effectiveId));
      rp->position = {pkt.px, pkt.py, pkt.pz};
      rp->yawDeg = pkt.yawDeg;
      rp->hp = pkt.hp;
      rp->maxHp = pkt.maxHp;
      rp->role = static_cast<PlayerRole>(pkt.role);
      rp->attribute = static_cast<MagicAttribute>(pkt.attribute);
      rp->manaZoneActive = (pkt.manaZone != 0);
      rp->staleSec = 0.0f;

      // Host replica para os demais peers
      if (transport_.IsHost()) {
        pkt.senderId = peerId;
        transport_.Broadcast(&pkt, sizeof(pkt), peerId);
      }
    } else if (ptype == PacketType::Chat && n >= sizeof(ChatPacket)) {
      ChatPacket pkt{};
      std::memcpy(&pkt, buf, sizeof(pkt));
      chatOut.push_back(
          {"[" + std::string(pkt.sender) + "]", std::string(pkt.text),
           Color{165, 225, 255, 255}});
      if (transport_.IsHost()) {
        transport_.Broadcast(&pkt, sizeof(pkt), peerId);
      }
    }
  }

  // Remove peers inativos (> 5s)
  for (size_t i = remotes_.size(); i > 0; --i) {
    remotes_[i - 1].staleSec += dt;
    if (remotes_[i - 1].staleSec > 5.0f) {
      remotes_.erase(remotes_.begin() + static_cast<ptrdiff_t>(i - 1));
    }
  }
}

void GameSessionNet::SubmitRemoteVisuals(engine::RenderingServer &renderer,
                                         bool skipCharacterBlockouts) const {
  for (const auto &rp : remotes_) {
    if (!skipCharacterBlockouts) {
      const Color body = (rp.role == PlayerRole::Inquisitor)
                             ? Color{45, 36, 70, 255}
                             : Color{32, 62, 95, 255};
      renderer.SubmitVfxBox(
          {{rp.position.x, rp.position.y + 0.9f, rp.position.z},
           {0.62f, 1.45f, 0.42f},
           body,
           false});
      renderer.SubmitVfxOrb(
          {{rp.position.x, rp.position.y + 1.78f, rp.position.z},
           0.24f,
           {215, 190, 170, 255},
           {215, 190, 170, 255},
           0.0f});
    }
    if (rp.manaZoneActive) {
      renderer.SubmitVfxRing(
          {{rp.position.x, rp.position.y + 0.12f, rp.position.z},
           12.0f,
           Color{120, 220, 255, 180},
           32});
    }
  }
}

std::vector<SquadMemberInfo>
GameSessionNet::BuildSquadList(const std::string &localName, float localHp,
                               float localMaxHp) const {
  const Color palette[3] = {
      {190, 110, 255, 255}, // Líder (roxo)
      {85, 225, 210, 255},  // Ciano
      {245, 145, 65, 255},  // Laranja
  };
  std::vector<SquadMemberInfo> list;
  list.push_back({localName, localHp, localMaxHp, palette[0], true});
  for (size_t i = 0; i < remotes_.size() && list.size() < 3; ++i) {
    list.push_back({remotes_[i].name, remotes_[i].hp, remotes_[i].maxHp,
                    palette[list.size()], false});
  }
  return list;
}

} // namespace grimor
