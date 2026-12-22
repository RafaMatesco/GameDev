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
    uint8_t animState = 0;
    float powerScore = 0.0f;
    bool isHub = true;
    uint32_t partyId = 0;
    char clanTag[8]{};
    char name[20]{};
    float timeSincePacket = 0.0f;
};

struct RemoteSpellEvent {
    uint32_t senderId = 0;
    uint8_t spellKind = 0; // 0 = primary, 1 = utility1, 2 = utility2
    Vector3 origin{};
    Vector3 dir{};
    ClassType activeClass = ClassType::FireMage;
    uint8_t animState = 0;
    float powerScore = 0.0f;
    bool isHub = true;
};

struct RemoteHitEvent {
    uint32_t attackerId = 0;
    uint32_t targetId = 0;
    float damage = 0.0f;
};

struct TacticalPing {
    uint32_t senderId = 0;
    Vector3 position{};
    bool isHub = true;
    char senderName[20]{};
    float lifetime = 6.0f;
};

struct NetEnemySync {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float hp = 0.0f;
    uint8_t alive = 0;
};

class NetManager {
public:
    static constexpr uint16_t kDefaultPort = 27015;
    static constexpr size_t kMaxPeers = 12; // limite ideal player-hosted PvPvE

    NetManager();
    ~NetManager();

    bool StartHost(uint16_t port = kDefaultPort);
    bool Connect(const char* address, uint16_t port = kDefaultPort);
    void Disconnect();

    void Update(float dt);
    void SendLocalState(const Vector3& pos, float yaw, float pitch, ClassType activeClass, bool isHub, uint8_t animState = 0, float powerScore = 0.0f);
    void GetRunScaling(float localPower, float& outAvgPower, int& outPlayerCount) const;
    void SendSpellCast(uint8_t spellKind, const Vector3& origin, const Vector3& dir, ClassType activeClass, bool isHub);
    void SendPvPHit(uint32_t targetId, float damage);
    void SendPing(const Vector3& pos, bool isHub);
    void SendWorldSync(const std::vector<NetEnemySync>& enemies, uint16_t vaultOpenedMask);
    bool ConsumeWorldSync(std::vector<NetEnemySync>& outEnemies, uint16_t& outVaultMask);
    const std::vector<TacticalPing>& GetActivePings() const { return activePings_; }

    void SetPartyId(uint32_t id) { localPartyId_ = id; }
    uint32_t GetPartyId() const { return localPartyId_; }
    void SetIdentity(const char* name, const char* clanTag);
    bool IsFriendly(const RemotePlayer& rp) const;

    NetRole GetRole() const { return role_; }
    bool IsConnected() const { return role_ != NetRole::Offline; }
    uint32_t GetLocalId() const { return localId_; }
    int GetPeerCount() const;
    const std::unordered_map<uint32_t, RemotePlayer>& GetRemotePlayers() const { return remotePlayers_; }
    std::vector<RemoteSpellEvent> ConsumeSpellEvents();
    std::vector<RemoteHitEvent> ConsumeHitEvents();
    const char* GetStatusText() const;
    const char* GetRoomCode() const { return roomCode_; }
    static const char* GetBestLocalIP();

private:
    NetRole role_ = NetRole::Offline;
    void* host_ = nullptr; // ENetHost* opaco
    void* peer_ = nullptr; // ENetPeer* opaco (somente para Client)
    uint32_t localId_ = 1;
    uint32_t localPartyId_ = 0;
    char localClanTag_[8]{};
    char localName_[20]{ "Aprendiz" };
    char roomCode_[12]{ "LOCAL" };
    float sendTimer_ = 0.0f;
    std::unordered_map<uint32_t, RemotePlayer> remotePlayers_;
    std::vector<RemoteSpellEvent> spellEvents_;
    std::vector<RemoteHitEvent> hitEvents_;
    std::vector<TacticalPing> activePings_;
    bool hasWorldSync_ = false;
    std::vector<NetEnemySync> pendingEnemySync_;
    uint16_t pendingVaultMask_ = 0;
};
