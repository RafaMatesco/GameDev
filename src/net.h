#pragma once

#include "raylib.h"
#include "magic.h"
#include <cstdint>
#include <unordered_map>
#include <vector>

enum class NetRole {
    Offline,
    Host,
    Client
};

struct RemotePlayer {
    uint32_t id = 0;
    Vector3 position{};
    Vector3 targetPosition{};
    float yaw = 0.0f;
    float pitch = 0.0f;
    ClassType activeClass = ClassType::FireMage;
    bool isHub = true;
    float timeSincePacket = 0.0f;
};

struct RemoteSpellEvent {
    uint32_t senderId = 0;
    uint8_t spellKind = 0; // 0 = primary, 1 = utility1, 2 = utility2
    Vector3 origin{};
    Vector3 dir{};
    ClassType activeClass = ClassType::FireMage;
    bool isHub = true;
};

class NetManager {
public:
    static constexpr uint16_t kDefaultPort = 27015;
    static constexpr size_t kMaxPeers = 8;

    NetManager();
    ~NetManager();

    bool StartHost(uint16_t port = kDefaultPort);
    bool Connect(const char* address, uint16_t port = kDefaultPort);
    void Disconnect();

    void Update(float dt);
    void SendLocalState(const Vector3& pos, float yaw, float pitch, ClassType activeClass, bool isHub);
    void SendSpellCast(uint8_t spellKind, const Vector3& origin, const Vector3& dir, ClassType activeClass, bool isHub);

    NetRole GetRole() const { return role_; }
    bool IsConnected() const { return role_ != NetRole::Offline; }
    int GetPeerCount() const;
    const std::unordered_map<uint32_t, RemotePlayer>& GetRemotePlayers() const { return remotePlayers_; }
    std::vector<RemoteSpellEvent> ConsumeSpellEvents();
    const char* GetStatusText() const;
    static const char* GetBestLocalIP();

private:
    NetRole role_ = NetRole::Offline;
    void* host_ = nullptr; // ENetHost* opaco
    void* peer_ = nullptr; // ENetPeer* opaco (somente para Client)
    uint32_t localId_ = 1;
    float sendTimer_ = 0.0f;
    std::unordered_map<uint32_t, RemotePlayer> remotePlayers_;
    std::vector<RemoteSpellEvent> spellEvents_;
};
