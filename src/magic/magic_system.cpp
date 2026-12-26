#include "magic_system.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace grimor {

void MagicSystem::Init(const GameDatabase &db) {
  db_ = &db;
  active_.Reserve(128);
  sparks_.Reserve(512);
}

void MagicSystem::Reset() {
  active_.Clear();
  sparks_.Clear();
}

const GrimoireDef *MagicSystem::ActiveGrimoire(
    const PlayerMagicState &state) const {
  if (!db_ || db_->Grimoires().empty())
    return nullptr;
  const int idx = std::clamp(state.grimoireIndex, 0,
                             static_cast<int>(db_->Grimoires().size()) - 1);
  return &db_->Grimoires()[static_cast<size_t>(idx)];
}

void MagicSystem::EquipGrimoire(PlayerMagicState &state, int index) const {
  if (!db_ || db_->Grimoires().empty())
    return;
  state.grimoireIndex =
      ((index % static_cast<int>(db_->Grimoires().size())) +
       static_cast<int>(db_->Grimoires().size())) %
      static_cast<int>(db_->Grimoires().size());
  const GrimoireDef &g = db_->Grimoires()[static_cast<size_t>(state.grimoireIndex)];
  state.maxMana = g.maxMana;
  state.mana = g.maxMana;
  if (!g.allowsManaSkin) {
    state.manaSkinActive = false;
    state.manaSkinHp = 0.0f;
  }
  state.slotCooldowns = {0, 0, 0, 0};
}

void MagicSystem::ToggleManaSkin(PlayerMagicState &state) const {
  const GrimoireDef *g = ActiveGrimoire(state);
  if (!g || !g->allowsManaSkin) {
    state.manaSkinActive = false;
    state.manaSkinHp = 0.0f;
    return;
  }
  state.manaSkinActive = !state.manaSkinActive;
  if (state.manaSkinActive && state.mana > 12.0f) {
    state.mana -= 12.0f;
    state.manaSkinHp = state.manaSkinMax;
  } else if (!state.manaSkinActive) {
    state.manaSkinHp = 0.0f;
  }
}

bool MagicSystem::ActivateManaZone(PlayerMagicState &state, Vector3 playerPos,
                                   MagicStepReport &outReport) {
  if (state.manaZoneCooldown > 0.0f)
    return false;
  const GrimoireDef *g = ActiveGrimoire(state);
  if (!g)
    return false;

  if (g->attribute == MagicAttribute::AntiMagic) {
    state.manaZoneCooldown = 10.0f;
    SpawnBurst(Vector3Add(playerPos, {0, 1.0f, 0}), g->emissiveColor, 28, 9.0f);
    for (size_t i = active_.Size(); i > 0; --i) {
      const size_t idx = i - 1;
      if (active_[idx].nullifiable &&
          Vector3Distance(active_[idx].position, playerPos) <=
              state.manaZoneRadius) {
        SpawnBurst(active_[idx].position, g->emissiveColor, 12, 6.0f);
        active_.EraseSwap(idx);
        ++outReport.nullifiedCount;
      }
    }
    return true;
  }

  if (state.mana < 30.0f)
    return false;
  state.mana -= 30.0f;
  state.manaZoneActive = true;
  state.manaZoneTimer = 9.0f;
  state.manaZoneCooldown = 16.0f;
  SpawnBurst(Vector3Add(playerPos, {0, 1.0f, 0}), g->emissiveColor, 24, 8.0f);
  return true;
}

void MagicSystem::SpawnBurst(Vector3 pos, Color col, int count, float speed) {
  for (int i = 0; i < count; ++i) {
    if (sparks_.Size() >= 480)
      break;
    const float rx = (static_cast<float>(std::rand()) / RAND_MAX) * 2.0f - 1.0f;
    const float ry = (static_cast<float>(std::rand()) / RAND_MAX) * 1.4f + 0.1f;
    const float rz = (static_cast<float>(std::rand()) / RAND_MAX) * 2.0f - 1.0f;
    Vector3 v{rx, ry, rz};
    if (Vector3LengthSqr(v) > 1e-4f)
      v = Vector3Scale(Vector3Normalize(v), speed * (0.5f + 0.5f * (static_cast<float>(std::rand()) / RAND_MAX)));
    sparks_.Emplace(SparkParticle{pos, v, 0.45f, 0.45f, 0.09f, col});
  }
}

bool MagicSystem::CastPlayerSlot(PlayerMagicState &state, int slotIdx,
                                 Vector3 origin, Vector3 aimDir,
                                 Vector3 playerPos,
                                 MagicStepReport &outReport) {
  if (!db_ || slotIdx < 0 || slotIdx >= 4)
    return false;
  if (state.slotCooldowns[static_cast<size_t>(slotIdx)] > 0.0f)
    return false;

  const GrimoireDef *g = ActiveGrimoire(state);
  if (!g)
    return false;
  const SpellDef *spell = db_->FindSpell(g->pages[static_cast<size_t>(slotIdx)]);
  if (!spell)
    return false;

  // Aplica modificadores de Mana Method (Runa acoplada no Runógrafo)
  float manaCost = spell->manaCost;
  float radius = spell->radius;
  float damage = spell->damage;
  float duration = spell->durationSec;
  bool homing = false;
  bool pierce = false;
  const std::string &runeId = state.slotRunes[static_cast<size_t>(slotIdx)];
  if (!runeId.empty()) {
    if (const ManaMethodRuneDef *r = db_->FindRune(runeId)) {
      manaCost *= r->manaMult;
      radius *= r->radiusMult;
      damage *= r->damageMult;
      homing = r->homing;
      pierce = r->pierce;
      if (r->delayed)
        duration *= 1.35f;
    }
  }

  if (state.manaZoneActive) {
    damage *= 1.35f;
    radius *= 1.30f;
  }

  if (manaCost > 0.0f && state.mana < manaCost)
    return false;
  state.mana = std::max(0.0f, state.mana - manaCost);
  state.slotCooldowns[static_cast<size_t>(slotIdx)] = spell->cooldownSec;
  state.castGlowTimer = 0.45f;

  const Vector3 dir =
      (Vector3LengthSqr(aimDir) > 1e-5f) ? Vector3Normalize(aimDir) : Vector3{0, 0, 1};

  // --- Anti-Magia: corte/anulação imediata de entidades mágicas no arco!
  if (spell->antiMagicNullifier && spell->form != SpellForm::Reinforcement) {
    const Vector3 slashPos = Vector3Add(origin, Vector3Scale(dir, 2.0f));
    active_.Emplace(ActiveMagicEntity{
        ActiveMagicEntity::Kind::AntiMagicSlash, spell->attribute, true, false,
        false, false, slashPos, {0, 0, 0}, dir, radius, damage, duration,
        spell->emissiveColor});
    SpawnBurst(slashPos, spell->emissiveColor, 18, 7.5f);

    // Anula imediatamente qualquer magia anulável no raio do corte
    for (size_t i = active_.Size(); i > 0; --i) {
      const size_t idx = i - 1;
      const auto &m = active_[idx];
      if (!m.nullifiable)
        continue;
      if (Vector3Distance(m.position, slashPos) <= radius + m.radius) {
        SpawnBurst(m.position, Color{240, 35, 65, 255}, 14, 6.0f);
        active_.EraseSwap(idx);
        ++outReport.nullifiedCount;
      }
    }
    return true;
  }

  switch (spell->form) {
  case SpellForm::Attack: {
    active_.Emplace(ActiveMagicEntity{
        ActiveMagicEntity::Kind::Projectile, spell->attribute, true,
        spell->nullifiable, homing, pierce, origin,
        Vector3Scale(dir, spell->speed), dir, radius, damage, duration,
        spell->emissiveColor});
    SpawnBurst(origin, spell->emissiveColor, 8, 4.5f);
    break;
  }
  case SpellForm::Creation: {
    const Vector3 place = Vector3Add(
        playerPos, Vector3{dir.x * 3.8f, 1.25f, dir.z * 3.8f});
    active_.Emplace(ActiveMagicEntity{
        ActiveMagicEntity::Kind::Barrier, spell->attribute, true,
        spell->nullifiable, false, false, place, {0, 0, 0}, dir, radius, damage,
        duration, spell->emissiveColor});
    SpawnBurst(place, spell->emissiveColor, 14, 5.0f);
    break;
  }
  case SpellForm::Trap: {
    const Vector3 place =
        Vector3Add(playerPos, Vector3{dir.x * 5.0f, 0.08f, dir.z * 5.0f});
    active_.Emplace(ActiveMagicEntity{
        ActiveMagicEntity::Kind::Trap, spell->attribute, true,
        spell->nullifiable, false, false, place, {0, 0, 0}, dir, radius, damage,
        duration, spell->emissiveColor});
    SpawnBurst(place, spell->emissiveColor, 12, 3.5f);
    break;
  }
  case SpellForm::Reinforcement: {
    // Magia Espacial (Portal Curto / Blink): teleporte tático de fuga!
    if (spell->attribute == MagicAttribute::Spatial && spell->range > 2.0f) {
      Vector3 flatDir{dir.x, 0.0f, dir.z};
      if (Vector3LengthSqr(flatDir) < 1e-4f)
        flatDir = {0, 0, 1};
      flatDir = Vector3Normalize(flatDir);
      outReport.spatialTeleported = true;
      outReport.teleportTarget =
          Vector3Add(playerPos, Vector3Scale(flatDir, spell->range));
      SpawnBurst(Vector3Add(playerPos, {0, 1.0f, 0}), spell->emissiveColor, 18,
                 6.0f);
      SpawnBurst(Vector3Add(outReport.teleportTarget, {0, 1.0f, 0}),
                 spell->emissiveColor, 18, 6.0f);
      break;
    }
    // Água (Armadura Líquida): reforça Mana Skin imediatamente!
    if (spell->attribute == MagicAttribute::Water && g->allowsManaSkin) {
      state.manaSkinActive = true;
      state.manaSkinHp = state.manaSkinMax;
    }
    state.speedMultiplier = std::max(1.25f, spell->speed);
    state.reinforcementTimer = duration;
    SpawnBurst(Vector3Add(playerPos, {0, 1.0f, 0}), spell->emissiveColor, 16,
               5.5f);
    break;
  }
  case SpellForm::SealingSupport: {
    const Vector3 place = Vector3Add(origin, Vector3Scale(dir, 2.5f));
    active_.Emplace(ActiveMagicEntity{
        ActiveMagicEntity::Kind::AntiMagicSlash, spell->attribute, true, false,
        false, false, place, {0, 0, 0}, dir, radius, damage, duration,
        spell->emissiveColor});
    SpawnBurst(place, spell->emissiveColor, 16, 6.0f);
    break;
  }
  }
  return true;
}

void MagicSystem::SpawnEnemySpell(Vector3 origin, Vector3 dir, Color col,
                                  float damage) {
  const Vector3 d =
      (Vector3LengthSqr(dir) > 1e-5f) ? Vector3Normalize(dir) : Vector3{0, 0, 1};
  active_.Emplace(ActiveMagicEntity{
      ActiveMagicEntity::Kind::Projectile, MagicAttribute::Chains, false, true,
      false, false, origin, Vector3Scale(d, 22.0f), d, 0.45f, damage, 3.0f,
      col});
}

void MagicSystem::Step(float dt, PlayerMagicState &playerState,
                       Vector3 playerPos, Vector3 playerRight,
                       Vector3 playerFwd, const engine::PhysicsServer &physics,
                       std::vector<Vector3> &inquisitorPositions,
                       std::vector<float> &inquisitorHps, Vector3 vaultPos,
                       bool vaultSealed, MagicStepReport &outReport) {
  animTime_ += dt;

  // Cooldowns & regeneração de mana
  for (float &cd : playerState.slotCooldowns)
    cd = std::max(0.0f, cd - dt);

  if (playerState.castGlowTimer > 0.0f)
    playerState.castGlowTimer = std::max(0.0f, playerState.castGlowTimer - dt);

  if (playerState.manaZoneCooldown > 0.0f)
    playerState.manaZoneCooldown =
        std::max(0.0f, playerState.manaZoneCooldown - dt);
  if (playerState.manaZoneActive) {
    playerState.manaZoneTimer -= dt;
    if (playerState.manaZoneTimer <= 0.0f) {
      playerState.manaZoneActive = false;
      playerState.manaZoneTimer = 0.0f;
    }
  }

  if (playerState.reinforcementTimer > 0.0f) {
    playerState.reinforcementTimer -= dt;
    if (playerState.reinforcementTimer <= 0.0f) {
      playerState.reinforcementTimer = 0.0f;
      playerState.speedMultiplier = 1.0f;
    }
  }

  if (playerState.maxMana > 0.0f) {
    if (playerState.manaSkinActive) {
      playerState.mana = std::max(0.0f, playerState.mana - 4.5f * dt);
      if (playerState.mana <= 0.1f || playerState.manaSkinHp <= 0.0f) {
        playerState.manaSkinActive = false;
        playerState.manaSkinHp = 0.0f;
      }
    } else {
      playerState.mana = std::min(
          playerState.maxMana,
          playerState.mana + playerState.manaRegenPerSec * dt);
    }
  }

  // Grimório flutuante segue suavemente ao lado do ombro direito
  const float bob = std::sin(animTime_ * 3.2f) * 0.09f;
  const Vector3 targetGrimPos = Vector3Add(
      playerPos,
      Vector3Add(Vector3Scale(playerRight, 0.62f),
                 Vector3{playerFwd.x * 0.25f, 1.55f + bob, playerFwd.z * 0.25f}));
  playerState.floatingGrimoirePos =
      Vector3Lerp(playerState.floatingGrimoirePos, targetGrimPos,
                  std::clamp(dt * 12.0f, 0.0f, 1.0f));

  // Atualiza entidades mágicas ativas (pool O(1) swap-and-pop)
  for (size_t i = active_.Size(); i > 0; --i) {
    const size_t idx = i - 1;
    auto &m = active_[idx];
    m.remainingSec -= dt;
    if (m.remainingSec <= 0.0f) {
      active_.EraseSwap(idx);
      continue;
    }

    if (m.kind == ActiveMagicEntity::Kind::Projectile) {
      // Runa Teleguiada (Mana Method): curva suavemente para o Inquisidor mais próximo
      if (m.fromPlayer && m.homing && !inquisitorPositions.empty()) {
        float bestD = 18.0f;
        int bestK = -1;
        for (size_t k = 0; k < inquisitorPositions.size(); ++k) {
          if (inquisitorHps[k] <= 0.0f)
            continue;
          const float d = Vector3Distance(
              m.position, Vector3Add(inquisitorPositions[k], {0, 1.0f, 0}));
          if (d < bestD) {
            bestD = d;
            bestK = static_cast<int>(k);
          }
        }
        if (bestK >= 0) {
          const float spd = Vector3Length(m.velocity);
          const Vector3 desired = Vector3Normalize(Vector3Subtract(
              Vector3Add(inquisitorPositions[static_cast<size_t>(bestK)],
                         {0, 1.0f, 0}),
              m.position));
          const Vector3 curDir = Vector3Normalize(m.velocity);
          const Vector3 blended = Vector3Normalize(
              Vector3Lerp(curDir, desired, std::clamp(dt * 6.5f, 0.0f, 1.0f)));
          m.velocity = Vector3Scale(blended, spd);
        }
      }

      const Vector3 nextPos = Vector3Add(m.position, Vector3Scale(m.velocity, dt));
      engine::RaycastHit wallHit{};
      const float stepLen = Vector3Distance(m.position, nextPos);
      if (stepLen > 1e-4f &&
          physics.Raycast(m.position, Vector3Normalize(m.velocity),
                          stepLen + m.radius, wallHit,
                          engine::CollisionLayerBit(1))) {
        SpawnBurst(wallHit.point, m.color, 12, 6.0f);
        active_.EraseSwap(idx);
        continue;
      }
      m.position = nextPos;

      // Colisão com Inquisidores (projétil do jogador)
      bool hitSomething = false;
      if (m.fromPlayer) {
        for (size_t k = 0; k < inquisitorPositions.size(); ++k) {
          if (inquisitorHps[k] <= 0.0f)
            continue;
          const Vector3 inqCenter =
              Vector3Add(inquisitorPositions[k], {0, 1.0f, 0});
          if (Vector3Distance(m.position, inqCenter) <= m.radius + 0.75f) {
            inquisitorHps[k] -= m.damage;
            ++outReport.inquisitorsHit;
            SpawnBurst(m.position, m.color, 14, 6.5f);
            if (!m.pierce) {
              hitSomething = true;
              break;
            }
          }
        }
        // Dano ao selo do cofre (ex.: Fogo derrete tranca)
        if (!hitSomething && vaultSealed &&
            Vector3Distance(m.position, vaultPos) <= m.radius + 1.5f) {
          outReport.vaultSealDamage += m.damage * 0.5f;
          SpawnBurst(m.position, m.color, 10, 5.0f);
          hitSomething = true;
        }
      } else {
        // Projétil inimigo contra barreiras do jogador
        for (size_t b = 0; b < active_.Size(); ++b) {
          if (b == idx)
            continue;
          const auto &bar = active_[b];
          if (bar.kind == ActiveMagicEntity::Kind::Barrier && bar.fromPlayer &&
              Vector3Distance(m.position, bar.position) <=
                  bar.radius + m.radius) {
            SpawnBurst(m.position, bar.color, 10, 5.0f);
            hitSomething = true;
            break;
          }
        }
        // Projétil inimigo contra o jogador
        const Vector3 pCenter = Vector3Add(playerPos, {0, 1.0f, 0});
        if (!hitSomething &&
            Vector3Distance(m.position, pCenter) <= m.radius + 0.65f) {
          if (playerState.manaSkinActive && playerState.manaSkinHp > 0.0f) {
            const float absorbed = std::min(playerState.manaSkinHp, m.damage);
            playerState.manaSkinHp -= absorbed;
            outReport.playerDamageTaken += (m.damage - absorbed);
          } else {
            outReport.playerDamageTaken += m.damage;
          }
          SpawnBurst(m.position, m.color, 10, 5.0f);
          hitSomething = true;
        }
      }
      if (hitSomething) {
        active_.EraseSwap(idx);
        continue;
      }
    } else if (m.kind == ActiveMagicEntity::Kind::Trap) {
      // Armadilha rúnica detona quando Inquisidor pisa nela
      bool detonated = false;
      for (size_t k = 0; k < inquisitorPositions.size(); ++k) {
        if (inquisitorHps[k] <= 0.0f)
          continue;
        if (Vector3Distance(m.position, inquisitorPositions[k]) <= m.radius) {
          inquisitorHps[k] -= m.damage;
          ++outReport.inquisitorsHit;
          if (m.attribute == MagicAttribute::Gravity)
            outReport.gravityAppliedToVehicle = true;
          SpawnBurst(m.position, m.color, 22, 8.0f);
          detonated = true;
        }
      }
      if (detonated) {
        active_.EraseSwap(idx);
        continue;
      }
    } else if (m.kind == ActiveMagicEntity::Kind::AntiMagicSlash) {
      // Corte Anti-Magia acerta Inquisidores + Selo do Cofre + Anula magias
      for (size_t k = 0; k < inquisitorPositions.size(); ++k) {
        if (inquisitorHps[k] <= 0.0f)
          continue;
        if (Vector3Distance(m.position, Vector3Add(inquisitorPositions[k], {0, 1.0f, 0})) <=
            m.radius + 0.8f) {
          inquisitorHps[k] -= m.damage * dt * 4.0f;
          ++outReport.inquisitorsHit;
        }
      }
      if (vaultSealed && Vector3Distance(m.position, vaultPos) <= m.radius + 1.8f) {
        outReport.vaultSealDamage += 65.0f * dt * 4.0f; // Anti-Magia rompe selos muito rápido!
      }
    }
  }

  // Atualiza partículas do pool
  for (size_t i = sparks_.Size(); i > 0; --i) {
    const size_t idx = i - 1;
    auto &p = sparks_[idx];
    p.life -= dt;
    if (p.life <= 0.0f) {
      sparks_.EraseSwap(idx);
      continue;
    }
    p.vel.y -= 6.0f * dt;
    p.pos = Vector3Add(p.pos, Vector3Scale(p.vel, dt));
  }
}

void MagicSystem::SubmitVisuals(engine::RenderingServer &renderer,
                                const PlayerMagicState &playerState,
                                Vector3 playerPos, bool firstPerson,
                                bool skipGrimoireBox) const {
  const GrimoireDef *g = ActiveGrimoire(playerState);
  if (g) {
    // Grimório flutuante luminoso (visível em 3ª pessoa)
    if (!firstPerson) {
      const Color col = g->emissiveColor;
      if (!skipGrimoireBox) {
        renderer.SubmitVfxBox(
            {playerState.floatingGrimoirePos, {0.26f, 0.34f, 0.08f}, col, false});
      }
      renderer.SubmitVfxRing(
          {playerState.floatingGrimoirePos,
           0.35f + (playerState.castGlowTimer > 0.0f ? 0.25f : 0.0f), col, 16});
      renderer.SubmitPointLight(
          {playerState.floatingGrimoirePos, col, 4.5f,
           playerState.castGlowTimer > 0.0f ? 2.2f : 1.0f});
    }

    // Aura luminosa de Mana Skin ao redor do corpo
    if (playerState.manaSkinActive && playerState.manaSkinHp > 0.0f &&
        !firstPerson) {
      renderer.SubmitVfxWireCylinder(
          {Vector3Add(playerPos, {0, 0.95f, 0}), 0.62f, 0.62f, 1.85f, 14,
           Color{70, 200, 255, 190}});
      renderer.SubmitPointLight(
          {Vector3Add(playerPos, {0, 1.0f, 0}), Color{70, 200, 255, 255}, 5.0f,
           1.1f});
    }

    // Domínio luminoso de Mana Zone ao redor do conjurador
    if (playerState.manaZoneActive) {
      const Color zc = g->emissiveColor;
      renderer.SubmitVfxRing(
          {{playerPos.x, playerPos.y + 0.14f, playerPos.z},
           playerState.manaZoneRadius,
           zc,
           36});
      renderer.SubmitVfxRing(
          {{playerPos.x, playerPos.y + 2.6f, playerPos.z},
           playerState.manaZoneRadius * 0.85f,
           Color{zc.r, zc.g, zc.b, 150},
           32});
      renderer.SubmitPointLight(
          {{playerPos.x, playerPos.y + 2.2f, playerPos.z}, zc, 16.0f, 1.5f});
    }
  }

  for (const auto &m : active_) {
    if (m.kind == ActiveMagicEntity::Kind::Projectile) {
      renderer.SubmitVfxOrb({m.position, m.radius, m.color, WHITE, 0.55f});
      renderer.SubmitPointLight({m.position, m.color, 7.5f, 1.6f});
    } else if (m.kind == ActiveMagicEntity::Kind::Barrier) {
      renderer.SubmitVfxBox(
          {m.position, {m.radius * 1.6f, 2.4f, 0.45f}, m.color, false});
      renderer.SubmitPointLight({m.position, m.color, 8.0f, 1.3f});
    } else if (m.kind == ActiveMagicEntity::Kind::Trap) {
      renderer.SubmitVfxRing({m.position, m.radius, m.color, 28});
      renderer.SubmitVfxRing({m.position, m.radius * 0.55f, WHITE, 16});
      renderer.SubmitPointLight(
          {Vector3Add(m.position, {0, 0.4f, 0}), m.color, 6.5f, 1.2f});
    } else if (m.kind == ActiveMagicEntity::Kind::AntiMagicSlash) {
      const Vector3 side{-m.forward.z, 0.0f, m.forward.x};
      const Vector3 a = Vector3Add(m.position, Vector3Scale(side, -m.radius * 0.7f));
      const Vector3 b = Vector3Add(m.position, Vector3Scale(side, m.radius * 0.7f));
      renderer.SubmitVfxBeam({a, b, 0.16f, m.color});
      renderer.SubmitVfxBeam(
          {Vector3Add(a, {0, 0.2f, 0}), Vector3Add(b, {0, -0.2f, 0}), 0.08f,
           Color{20, 10, 15, 255}});
      renderer.SubmitPointLight({m.position, m.color, 7.0f, 2.0f});
    }
  }

  for (const auto &p : sparks_) {
    const float t = std::clamp(p.life / std::max(0.01f, p.maxLife), 0.0f, 1.0f);
    renderer.SubmitVfxParticle(p.pos, p.radius * t, p.color);
  }
}

} // namespace grimor
