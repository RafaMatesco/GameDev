#pragma once

#include "../data/game_database.h"

#include "engine/core/object_pool.h"
#include "engine/servers/physics_server.h"
#include "engine/servers/rendering_server.h"

#include <array>
#include <cstdint>
#include <string>

namespace grimor {

struct ActiveMagicEntity {
  enum class Kind : uint8_t { Projectile, Barrier, Trap, AntiMagicSlash };
  Kind kind = Kind::Projectile;
  MagicAttribute attribute = MagicAttribute::Fire;
  bool fromPlayer = true;
  bool nullifiable = true;
  bool homing = false;
  bool pierce = false;
  Vector3 position{0, 0, 0};
  Vector3 velocity{0, 0, 0};
  Vector3 forward{0, 0, 1};
  float radius = 0.5f;
  float damage = 20.0f;
  float remainingSec = 2.0f;
  Color color{255, 120, 40, 255};
};

struct SparkParticle {
  Vector3 pos{};
  Vector3 vel{};
  float life = 0.0f;
  float maxLife = 0.5f;
  float radius = 0.08f;
  Color color{255, 200, 100, 255};
};

struct PlayerMagicState {
  int grimoireIndex = 0;
  float mana = 100.0f;
  float maxMana = 100.0f;
  float manaRegenPerSec = 11.0f;

  // Mana Skin (escudo azul na HUD)
  bool manaSkinActive = false;
  float manaSkinHp = 0.0f;
  float manaSkinMax = 60.0f;

  // Mana Zone (Domínio de Mana — amplifica dano/raio e revela alvos no escuro)
  bool manaZoneActive = false;
  float manaZoneTimer = 0.0f;
  float manaZoneCooldown = 0.0f;
  float manaZoneRadius = 12.0f;

  // Reforço (speed/turbo)
  float speedMultiplier = 1.0f;
  float reinforcementTimer = 0.0f;

  // Cooldowns dos 4 slots do Grimório + Runa Mana Method acoplada por slot
  std::array<float, 4> slotCooldowns{0, 0, 0, 0};
  std::array<std::string, 4> slotRunes{};

  // Posição suavizada do Grimório flutuante
  Vector3 floatingGrimoirePos{0, 1.5f, 0};
  float castGlowTimer = 0.0f;
};

struct MagicStepReport {
  int nullifiedCount = 0;
  float playerDamageTaken = 0.0f;
  int inquisitorsHit = 0;
  float vaultSealDamage = 0.0f;
  bool gravityAppliedToVehicle = false;
  bool spatialTeleported = false;
  Vector3 teleportTarget{0, 0, 0};
};

class MagicSystem {
public:
  void Init(const GameDatabase &db);
  void Reset();

  void EquipGrimoire(PlayerMagicState &state, int index) const;
  const GrimoireDef *ActiveGrimoire(const PlayerMagicState &state) const;

  void ToggleManaSkin(PlayerMagicState &state) const;
  bool ActivateManaZone(PlayerMagicState &state, Vector3 playerPos,
                        MagicStepReport &outReport);

  // Conjura o feitiço do slot [0..3] do Grimório equipado.
  bool CastPlayerSlot(PlayerMagicState &state, int slotIdx, Vector3 origin,
                      Vector3 aimDir, Vector3 playerPos,
                      MagicStepReport &outReport);

  // Disparo de projétil de um Inquisidor (pode ser cortado por Anti-Magia!).
  void SpawnEnemySpell(Vector3 origin, Vector3 dir, Color col, float damage);

  void Step(float dt, PlayerMagicState &playerState, Vector3 playerPos,
            Vector3 playerRight, Vector3 playerFwd,
            const engine::PhysicsServer &physics,
            std::vector<Vector3> &inquisitorPositions,
            std::vector<float> &inquisitorHps, Vector3 vaultPos,
            bool vaultSealed, MagicStepReport &outReport);

  void SubmitVisuals(engine::RenderingServer &renderer,
                     const PlayerMagicState &playerState, Vector3 playerPos,
                     bool firstPerson, bool skipGrimoireBox = false) const;

  size_t ActiveMagicCount() const { return active_.Size(); }

private:
  void SpawnBurst(Vector3 pos, Color col, int count, float speed);

  const GameDatabase *db_ = nullptr;
  engine::FlatPool<ActiveMagicEntity> active_{128};
  engine::FlatPool<SparkParticle> sparks_{512};
  float animTime_ = 0.0f;
};

} // namespace grimor
