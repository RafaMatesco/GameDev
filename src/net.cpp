#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <ws2tcpip.h>
#endif
#include <enet/enet.h>

#include "net.h"
#include "raymath.h"

#include <cstdio>
#include <cstring>

namespace {
enum PacketType : uint8_t {
    PKT_ASSIGN_ID   = 1,
    PKT_PLAYER_STAT = 2,
    PKT_SPELL_CAST  = 3
};

#pragma pack(push, 1)
struct PacketAssignId {
    uint8_t type = PKT_ASSIGN_ID;
    uint32_t assignedId = 0;
};

struct PacketPlayerState {
    uint8_t type = PKT_PLAYER_STAT;
    uint32_t playerId = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float yaw = 0.0f, pitch = 0.0f;
    uint8_t classType = 0;
    uint8_t isHub = 1;
};

struct PacketSpellCast {
    uint8_t type = PKT_SPELL_CAST;
    uint32_t senderId = 0;
    uint8_t spellKind = 0;
    uint8_t classType = 0;
    uint8_t isHub = 1;
    float ox = 0.0f, oy = 0.0f, oz = 0.0f;
    float dx = 0.0f, dy = 0.0f, dz = 0.0f;
};
#pragma pack(pop)

static uint32_t gNextClientId = 2;
} // namespace

NetManager::NetManager() {
    enet_initialize();
}

NetManager::~NetManager() {
    Disconnect();
    enet_deinitialize();
}

bool NetManager::StartHost(uint16_t port) {
    Disconnect();

    ENetAddress address{};
    address.host = ENET_HOST_ANY;
    address.port = port;

    ENetHost* server = enet_host_create(&address, kMaxPeers, 2, 0, 0);
    if (!server) {
        return false;
    }

    host_ = server;
    role_ = NetRole::Host;
    localId_ = 1;
    gNextClientId = 2;
    return true;
}

bool NetManager::Connect(const char* addrStr, uint16_t port) {
    Disconnect();

    ENetHost* client = enet_host_create(nullptr, 1, 2, 0, 0);
    if (!client) {
        return false;
    }

    ENetAddress address{};
    if (enet_address_set_host(&address, addrStr) != 0) {
        enet_host_destroy(client);
        return false;
    }
    address.port = port;

    ENetPeer* peer = enet_host_connect(client, &address, 2, 0);
    if (!peer) {
        enet_host_destroy(client);
        return false;
    }

    host_ = client;
    peer_ = peer;
    role_ = NetRole::Client;
    localId_ = 0;
    return true;
}

void NetManager::Disconnect() {
    if (peer_) {
        enet_peer_disconnect(static_cast<ENetPeer*>(peer_), 0);
        peer_ = nullptr;
    }
    if (host_) {
        enet_host_destroy(static_cast<ENetHost*>(host_));
        host_ = nullptr;
    }
    role_ = NetRole::Offline;
    remotePlayers_.clear();
    spellEvents_.clear();
    sendTimer_ = 0.0f;
}

int NetManager::GetPeerCount() const {
    return static_cast<int>(remotePlayers_.size());
}

const char* NetManager::GetStatusText() const {
    if (role_ == NetRole::Host) return "HOST (27015)";
    if (role_ == NetRole::Client) return "CLIENT";
    return "OFFLINE";
}

const char* NetManager::GetBestLocalIP() {
    static char bestIp[64] = "127.0.0.1";
    std::snprintf(bestIp, sizeof(bestIp), "127.0.0.1");

#if defined(_WIN32)
    char hostname[256] = {};
    if (gethostname(hostname, sizeof(hostname) - 1) == 0) {
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        addrinfo* res = nullptr;
        if (getaddrinfo(hostname, nullptr, &hints, &res) == 0) {
            bool foundLan = false;
            for (addrinfo* p = res; p != nullptr; p = p->ai_next) {
                auto* sin = reinterpret_cast<sockaddr_in*>(p->ai_addr);
                const uint8_t* b = reinterpret_cast<const uint8_t*>(&sin->sin_addr);
                char buf[64] = {};
                std::snprintf(buf, sizeof(buf), "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);

                // Prioridade 1: Radmin VPN (faixa 26.0.0.0/8)
                if (b[0] == 26) {
                    std::snprintf(bestIp, sizeof(bestIp), "%s", buf);
                    break;
                }
                // Prioridade 2: LAN / outras VPNs privadas
                if (!foundLan && b[0] != 127) {
                    std::snprintf(bestIp, sizeof(bestIp), "%s", buf);
                    foundLan = true;
                }
            }
            freeaddrinfo(res);
        }
    }
#endif
    return bestIp;
}

std::vector<RemoteSpellEvent> NetManager::ConsumeSpellEvents() {
    std::vector<RemoteSpellEvent> out = std::move(spellEvents_);
    spellEvents_.clear();
    return out;
}

void NetManager::SendLocalState(const Vector3& pos, float yaw, float pitch, ClassType activeClass, bool isHub) {
    if (!host_ || role_ == NetRole::Offline) return;

    PacketPlayerState pkt{};
    pkt.playerId = localId_;
    pkt.x = pos.x; pkt.y = pos.y; pkt.z = pos.z;
    pkt.yaw = yaw; pkt.pitch = pitch;
    pkt.classType = static_cast<uint8_t>(activeClass);
    pkt.isHub = isHub ? 1 : 0;

    ENetPacket* ep = enet_packet_create(&pkt, sizeof(pkt), 0); // unreliable for low latency
    ENetHost* h = static_cast<ENetHost*>(host_);
    if (role_ == NetRole::Host) {
        enet_host_broadcast(h, 1, ep);
    } else if (peer_) {
        enet_peer_send(static_cast<ENetPeer*>(peer_), 1, ep);
    }
}

void NetManager::SendSpellCast(uint8_t spellKind, const Vector3& origin, const Vector3& dir, ClassType activeClass, bool isHub) {
    if (!host_ || role_ == NetRole::Offline) return;

    PacketSpellCast pkt{};
    pkt.senderId = localId_;
    pkt.spellKind = spellKind;
    pkt.classType = static_cast<uint8_t>(activeClass);
    pkt.isHub = isHub ? 1 : 0;
    pkt.ox = origin.x; pkt.oy = origin.y; pkt.oz = origin.z;
    pkt.dx = dir.x; pkt.dy = dir.y; pkt.dz = dir.z;

    ENetPacket* ep = enet_packet_create(&pkt, sizeof(pkt), ENET_PACKET_FLAG_RELIABLE);
    ENetHost* h = static_cast<ENetHost*>(host_);
    if (role_ == NetRole::Host) {
        enet_host_broadcast(h, 0, ep);
    } else if (peer_) {
        enet_peer_send(static_cast<ENetPeer*>(peer_), 0, ep);
    }
}

void NetManager::Update(float dt) {
    sendTimer_ += dt;

    // Interpola suavemente jogadores remotos
    for (auto& [id, rp] : remotePlayers_) {
        rp.timeSincePacket += dt;
        float t = dt * 14.0f;
        if (t > 1.0f) t = 1.0f;
        rp.position = Vector3Lerp(rp.position, rp.targetPosition, t);
    }

    if (!host_ || role_ == NetRole::Offline) return;

    ENetHost* h = static_cast<ENetHost*>(host_);
    ENetEvent event{};
    while (enet_host_service(h, &event, 0) > 0) {
        switch (event.type) {
            case ENET_EVENT_TYPE_CONNECT:
                if (role_ == NetRole::Host) {
                    uint32_t newId = gNextClientId++;
                    event.peer->data = reinterpret_cast<void*>(static_cast<uintptr_t>(newId));
                    PacketAssignId assign{};
                    assign.assignedId = newId;
                    ENetPacket* ep = enet_packet_create(&assign, sizeof(assign), ENET_PACKET_FLAG_RELIABLE);
                    enet_peer_send(event.peer, 0, ep);
                }
                break;

            case ENET_EVENT_TYPE_DISCONNECT:
                if (role_ == NetRole::Host) {
                    uint32_t pid = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(event.peer->data));
                    remotePlayers_.erase(pid);
                } else {
                    role_ = NetRole::Offline;
                    peer_ = nullptr;
                    remotePlayers_.clear();
                }
                break;

            case ENET_EVENT_TYPE_RECEIVE:
                if (event.packet->dataLength >= 1) {
                    uint8_t type = event.packet->data[0];
                    if (type == PKT_ASSIGN_ID && event.packet->dataLength == sizeof(PacketAssignId)) {
                        PacketAssignId pkt{};
                        std::memcpy(&pkt, event.packet->data, sizeof(pkt));
                        localId_ = pkt.assignedId;
                    } else if (type == PKT_PLAYER_STAT && event.packet->dataLength == sizeof(PacketPlayerState)) {
                        PacketPlayerState pkt{};
                        std::memcpy(&pkt, event.packet->data, sizeof(pkt));
                        if (pkt.playerId != 0 && pkt.playerId != localId_) {
                            auto& rp = remotePlayers_[pkt.playerId];
                            bool first = (rp.id == 0);
                            rp.id = pkt.playerId;
                            rp.targetPosition = Vector3{ pkt.x, pkt.y, pkt.z };
                            if (first) rp.position = rp.targetPosition;
                            rp.yaw = pkt.yaw;
                            rp.pitch = pkt.pitch;
                            rp.activeClass = static_cast<ClassType>(pkt.classType);
                            rp.isHub = (pkt.isHub != 0);
                            rp.timeSincePacket = 0.0f;
                        }
                        if (role_ == NetRole::Host) {
                            ENetPacket* relay = enet_packet_create(event.packet->data, event.packet->dataLength, 0);
                            enet_host_broadcast(h, 1, relay);
                        }
                    } else if (type == PKT_SPELL_CAST && event.packet->dataLength == sizeof(PacketSpellCast)) {
                        PacketSpellCast pkt{};
                        std::memcpy(&pkt, event.packet->data, sizeof(pkt));
                        if (pkt.senderId != localId_) {
                            spellEvents_.push_back(RemoteSpellEvent{
                                pkt.senderId,
                                pkt.spellKind,
                                Vector3{ pkt.ox, pkt.oy, pkt.oz },
                                Vector3{ pkt.dx, pkt.dy, pkt.dz },
                                static_cast<ClassType>(pkt.classType),
                                pkt.isHub != 0
                            });
                        }
                        if (role_ == NetRole::Host) {
                            ENetPacket* relay = enet_packet_create(event.packet->data, event.packet->dataLength, ENET_PACKET_FLAG_RELIABLE);
                            enet_host_broadcast(h, 0, relay);
                        }
                    }
                }
                enet_packet_destroy(event.packet);
                break;

            default:
                break;
        }
    }
}
