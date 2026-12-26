#pragma once

#include "../data/grimoire_types.h"
#include "../world/vespera_world.h"

#include "engine/net/net_transport.h"

#include <cstdint>
#include <string>
#include <vector>

namespace grimor {

struct RemotePlayerState {
  uint32_t peerId = 0;
  std::string name;
  Vector3 position{0, 0, 0};
  float yawDeg = 0.0f;
  float hp = 100.0f;
  float maxHp = 100.0f;
  PlayerRole role = PlayerRole::Citizen;
  MagicAttribute attribute = MagicAttribute::Fire;
  bool manaZoneActive = false;
  float staleSec = 0.0f;
};

struct SquadMemberInfo {
  std::string name;
  float hp = 100.0f;
  float maxHp = 100.0f;
  Color dotColor{120, 210, 255, 255};
  bool isLeader = false;
};

class GameSessionNet {
public:
  bool StartHost(uint16_t port = 7777);
  bool JoinHost(const std::string &ip, uint16_t port = 7777);
  void Stop();

  bool IsConnected() const { return transport_.IsRunning(); }
  bool IsHost() const { return transport_.IsHost(); }
  uint16_t LocalPort() const { return transport_.LocalPort(); }

  void SendChat(const std::string &sender, const std::string &text);

  void Tick(float dt, const std::string &localName, Vector3 localPos,
            float localYaw, float localHp, float localMaxHp, PlayerRole role,
            MagicAttribute attr, bool manaZoneActive,
            std::vector<ChatMessage> &chatOut);

  void SubmitRemoteVisuals(engine::RenderingServer &renderer,
                           bool skipCharacterBlockouts = false) const;
  std::vector<SquadMemberInfo> BuildSquadList(const std::string &localName,
                                              float localHp,
                                              float localMaxHp) const;

  const std::vector<RemotePlayerState> &RemotePlayers() const {
    return remotes_;
  }

private:
  engine::UdpTransport transport_;
  std::vector<RemotePlayerState> remotes_;
  float sendAccum_ = 0.0f;
};

} // namespace grimor
