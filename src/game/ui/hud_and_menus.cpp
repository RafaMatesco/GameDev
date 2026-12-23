#include "hud_and_menus.h"
#include "../data/game_catalog.h"
#include "../data/inventory.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr int kFpsPresets[4] = { 0, 240, 144, 60 };
constexpr const char* kFpsLabels[4] = { "Ilimitado", "240 FPS", "144 FPS", "60 FPS" };

void RenderHubStations(const UIManager& ui, GameAudioDirector& audio, Player& simPlayer, ExtractionState& game,
                       HudViewState& view, const HudCallbacks& cb, int sw, int sh, float s) {
    if (game.phase != RunPhase::Hub || view.pausePage != PausePage::None) return;

    if (view.hubStation == HubStation::Stash) {
        bool closeStash = false;
        DrawHubStashUI(ui, audio, view.drag, game.save, closeStash, s);
        if (closeStash) {
            view.hubStation = HubStation::None;
            view.drag.Clear();
            audio.PlayUIClose();
        }
    } else if (view.hubStation == HubStation::Alchemy) {
        const float pw = 580.0f * s, ph = 320.0f * s;
        const float px = sw * 0.5f - pw * 0.5f, py = sh * 0.5f - ph * 0.5f;
        ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 18, 30, 26, 245 }, Color{ 95, 225, 145, 230 }, 0.05f);
        ui.DrawTextSmooth("ESTACAO DE ALQUIMIA", px + 22.0f * s, py + 18.0f * s, 21.0f * s, Color{ 115, 240, 165, 255 });
        if (ui.DrawButton(Rectangle{ px + pw - 96.0f * s, py + 14.0f * s, 78.0f * s, 30.0f * s },
                          "Fechar", 13.0f * s, Color{ 58, 36, 42, 235 }, Color{ 220, 100, 110, 220 })) {
            view.hubStation = HubStation::None;
        }

        const int runicStone = game.save.CountStashItem(0);
        const int etherEss   = game.save.CountStashItem(1);
        const int solarCrys  = game.save.CountStashItem(2);
        ui.DrawTextSmooth(TextFormat("Banco: $%d  |  Pedra Runica: %d  |  Essencia: %d  |  Cristal Solar: %d",
                                     game.save.bankGold, runicStone, etherEss, solarCrys),
                          px + 22.0f * s, py + 52.0f * s, 13.0f * s, LIGHTGRAY);

        if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 92.0f * s, pw - 44.0f * s, 54.0f * s },
                          "Criar Pocao de Vida (+45 HP)  —  1x Pedra Runica + $20", 15.0f * s,
                          Color{ 44, 58, 52, 240 }, Color{ 235, 95, 105, 220 })) {
            if (game.save.bankGold >= 20 && game.save.ConsumeStashItem(0, 1)) {
                game.save.bankGold -= 20;
                game.save.AddToStash(8, 1);
                game.save.Save();
                audio.PlayUIEquip();
                game.ShowMessage("Pocao de Vida criada e enviada ao Bau!", 2.2f);
            } else {
                audio.PlayUIError();
            }
        }
        if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 158.0f * s, pw - 44.0f * s, 54.0f * s },
                          "Criar Elixir de Mana (+50 Mana)  —  1x Essencia Eterea + $30", 15.0f * s,
                          Color{ 40, 52, 68, 240 }, SKYBLUE)) {
            if (game.save.bankGold >= 30 && game.save.ConsumeStashItem(1, 1)) {
                game.save.bankGold -= 30;
                game.save.AddToStash(9, 1);
                game.save.Save();
                audio.PlayUIEquip();
                game.ShowMessage("Elixir de Mana criado e enviada ao Bau!", 2.2f);
            } else {
                audio.PlayUIError();
            }
        }
        if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 224.0f * s, pw - 44.0f * s, 54.0f * s },
                          "Forjar Runa de Fogo (+15%% Dano)  —  2x Cristal Solar + $120", 15.0f * s,
                          Color{ 64, 46, 36, 240 }, GOLD)) {
            if (game.save.bankGold >= 120 && game.save.CountStashItem(2) >= 2) {
                game.save.ConsumeStashItem(2, 2);
                game.save.bankGold -= 120;
                game.save.AddToStash(10, 1);
                game.save.Save();
                audio.PlayUIEquip();
                game.ShowMessage("Runa de Fogo forjada e enviada ao Bau!", 2.5f);
            } else {
                audio.PlayUIError();
            }
        }
    } else if (view.hubStation == HubStation::Forge) {
        const float pw = 600.0f * s, ph = 370.0f * s;
        const float px = sw * 0.5f - pw * 0.5f, py = sh * 0.5f - ph * 0.5f;
        ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 22, 24, 40, 244 }, Color{ 185, 115, 255, 230 }, 0.05f);
        ui.DrawTextSmooth("FORJA & ALTAR DE UPGRADES", px + 22.0f * s, py + 18.0f * s, 21.0f * s, Color{ 205, 155, 255, 255 });
        ui.DrawTextSmooth(TextFormat("Banco: %d ouro  |  Runs: %d  |  Extracoes: %d  |  Abates: %d",
                                     game.save.bankGold, game.save.totalRuns, game.save.totalExtractions, game.save.totalKills),
                          px + 22.0f * s, py + 48.0f * s, 13.0f * s, Color{ 210, 225, 240, 255 });

        if (ui.DrawButton(Rectangle{ px + pw - 96.0f * s, py + 14.0f * s, 78.0f * s, 30.0f * s },
                          "Fechar", 13.0f * s, Color{ 58, 36, 42, 235 }, Color{ 220, 100, 110, 220 })) {
            view.hubStation = HubStation::None;
        }

        // Botões de Classe gerados diretamente do catálogo de Data Assets (ClassGrimoireDef)
        const float gap = 8.0f * s;
        const int classCount = static_cast<int>(ClassType::Count);
        const float btnW = (pw - 44.0f * s - gap * (classCount - 1)) / static_cast<float>(classCount);
        for (int ci = 0; ci < classCount; ++ci) {
            const ClassType cls = static_cast<ClassType>(ci);
            const ClassGrimoireDef& cdef = GetClassDef(cls);
            const bool active = (simPlayer.activeClass == cls);
            const float bx = px + 22.0f * s + ci * (btnW + gap);
            if (ui.DrawButton(Rectangle{ bx, py + 82.0f * s, btnW, 38.0f * s },
                              cdef.forgeButtonLabel, 12.0f * s,
                              active ? cdef.forgeActiveBg : Color{ 38, 44, 62, 225 },
                              active ? GOLD : Color{ 120, 140, 170, 180 })) {
                simPlayer.activeClass = cls;
            }
        }

        const int hpCost   = game.save.GetUpgradeCost(game.save.hpLevel);
        const int manaCost = game.save.GetUpgradeCost(game.save.manaLevel);
        const int dmgCost  = game.save.GetUpgradeCost(game.save.damageLevel);
        const int bagCost  = game.save.GetUpgradeCost(game.save.backpackLevel);

        if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 138.0f * s, pw - 44.0f * s, 42.0f * s },
                          TextFormat("[Z] +20 HP Max (Nv.%d -> %.0f)  —  %d ouro", game.save.hpLevel, game.save.GetMaxHp(), hpCost),
                          15.0f * s, Color{ 42, 52, 74, 235 }, Color{ 215, 85, 85, 210 })) {
            if (game.save.bankGold >= hpCost) {
                game.save.bankGold -= hpCost;
                game.save.hpLevel++;
                game.save.Save();
                cb.applyUpgradesToPlayer();
                audio.PlayPickup();
            }
        }
        if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 188.0f * s, pw - 44.0f * s, 42.0f * s },
                          TextFormat("[X] +20 Mana Max (Nv.%d -> %.0f)  —  %d ouro", game.save.manaLevel, game.save.GetMaxMana(), manaCost),
                          15.0f * s, Color{ 42, 52, 74, 235 }, Color{ 85, 165, 245, 210 })) {
            if (game.save.bankGold >= manaCost) {
                game.save.bankGold -= manaCost;
                game.save.manaLevel++;
                game.save.Save();
                cb.applyUpgradesToPlayer();
                audio.PlayPickup();
            }
        }
        if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 238.0f * s, pw - 44.0f * s, 42.0f * s },
                          TextFormat("[C] +20%% Dano (Nv.%d -> %.0f%%)  —  %d ouro", game.save.damageLevel, game.save.GetDamageMultiplier() * 100.0f, dmgCost),
                          15.0f * s, Color{ 42, 52, 74, 235 }, Color{ 255, 185, 70, 210 })) {
            if (game.save.bankGold >= dmgCost) {
                game.save.bankGold -= dmgCost;
                game.save.damageLevel++;
                game.save.Save();
                audio.PlayPickup();
            }
        }
        if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + 288.0f * s, pw - 44.0f * s, 42.0f * s },
                          TextFormat("[B] +4 Slots Mochila (Nv.%d -> %d)  —  %d ouro", game.save.backpackLevel, game.save.GetBackpackMaxSlots(), bagCost),
                          15.0f * s, Color{ 42, 52, 74, 235 }, Color{ 105, 225, 175, 210 })) {
            if (game.save.bankGold >= bagCost && game.save.GetBackpackMaxSlots() < 24) {
                game.save.bankGold -= bagCost;
                game.save.backpackLevel++;
                game.save.Save();
                audio.PlayPickup();
            }
        }
    } else if (view.hubStation == HubStation::Contracts) {
        const float pw = 620.0f * s, ph = 330.0f * s;
        const float px = sw * 0.5f - pw * 0.5f, py = sh * 0.5f - ph * 0.5f;
        ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 18, 26, 40, 245 }, Color{ 85, 215, 245, 235 }, 0.05f);
        ui.DrawTextSmooth("SELECIONE O CONTRATO", px + 22.0f * s, py + 18.0f * s, 22.0f * s, Color{ 95, 225, 250, 255 });
        if (ui.DrawButton(Rectangle{ px + pw - 96.0f * s, py + 14.0f * s, 78.0f * s, 30.0f * s },
                          "Fechar", 13.0f * s, Color{ 58, 36, 42, 235 }, Color{ 220, 100, 110, 220 })) {
            view.hubStation = HubStation::None;
        }

        // Cartões de Contrato gerados diretamente do catálogo de Data Assets (ContractDef)
        for (int ci = 0; ci < static_cast<int>(ContractId::Count); ++ci) {
            const ContractId cid = static_cast<ContractId>(ci);
            const ContractDef& cdef = GetContractDef(cid);
            if (ui.DrawButton(Rectangle{ px + 22.0f * s, py + (74.0f + ci * 76.0f) * s, pw - 44.0f * s, 64.0f * s },
                              cdef.menuCardLabel, 17.0f * s, cdef.cardBgColor, cdef.cardBorderColor)) {
                cb.scheduleResetRun(true, cid);
            }
        }
    }
}

void RenderCombatHud(const UIManager& ui, GameAudioDirector& audio, const Player& simPlayer, const Player& renderPlayer,
                     const MagicSystem& magic, ExtractionState& game, const Camera3D& camera,
                     HudViewState& view, int sw, int sh, float s) {
    if (!view.isMenu) {
        const Vector3 camFwd = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        if (!view.isHub && game.phase == RunPhase::Playing) {
            for (const auto& e : game.enemies) {
                if (!e.alive || e.hp >= e.maxHp || e.kind == EnemyKind::Boss) continue;
                if (Vector3Distance(e.position, camera.position) > 42.0f) continue;
                const Vector3 headPos = Vector3Add(e.position, Vector3{ 0.0f, e.height + 0.35f, 0.0f });
                if (Vector3DotProduct(Vector3Subtract(headPos, camera.position), camFwd) > 0.1f) {
                    const Vector2 sp = GetWorldToScreen(headPos, camera);
                    const float bw = 48.0f * s, bh = 5.0f * s;
                    const float ratio = std::clamp(e.hp / e.maxHp, 0.0f, 1.0f);
                    DrawRectangleRounded(Rectangle{ sp.x - bw * 0.5f, sp.y, bw, bh }, 0.5f, 4, Color{ 18, 20, 28, 210 });
                    DrawRectangleRounded(Rectangle{ sp.x - bw * 0.5f, sp.y, bw * ratio, bh }, 0.5f, 4, Color{ 235, 72, 78, 240 });
                }
            }
        }
        for (const auto& dn : game.damageNumbers) {
            const Vector3 toNum = Vector3Subtract(dn.position, camera.position);
            if (Vector3DotProduct(toNum, camFwd) > 0.1f) {
                const Vector2 sp = GetWorldToScreen(dn.position, camera);
                const float alpha = std::clamp(dn.lifetime / dn.maxLifetime, 0.0f, 1.0f);
                Color dc = dn.color;
                dc.a = static_cast<unsigned char>(255.0f * alpha);
                const char* txt = TextFormat("-%.0f", dn.amount);
                const float fs = 18.0f * s;
                const float tw = ui.MeasureTextSmooth(txt, fs);
                ui.DrawTextSmooth(txt, sp.x - tw * 0.5f + 1.5f, sp.y + 1.5f, fs,
                                  Color{ 12, 14, 18, static_cast<unsigned char>(200.0f * alpha) });
                ui.DrawTextSmooth(txt, sp.x - tw * 0.5f, sp.y, fs, dc);
            }
        }
        if (!view.uiOpen && simPlayer.chargeTime > 0.06f) {
            const float cr = std::clamp(simPlayer.chargeTime / 0.60f, 0.0f, 1.0f);
            const float bw = 64.0f * s;
            const float bx = sw * 0.5f - bw * 0.5f, by = sh * 0.5f + 22.0f * s;
            DrawRectangleRounded(Rectangle{ bx, by, bw, 6.0f * s }, 0.5f, 4, Color{ 20, 24, 34, 200 });
            DrawRectangleRounded(Rectangle{ bx, by, bw * cr, 6.0f * s }, 0.5f, 4,
                                 cr >= 0.75f ? GOLD : Color{ 110, 225, 255, 240 });
        }
        if (!view.uiOpen && simPlayer.parryTimer > 0.0f) {
            DrawRing(Vector2{ sw * 0.5f, sh * 0.5f }, 22.0f * s, 26.0f * s, 0, 360, 24, Color{ 120, 245, 255, 210 });
        }
        if (!view.uiOpen && game.damageIndicatorTimer > 0.0f) {
            const float deg = game.damageIndicatorAngle * RAD2DEG - 90.0f;
            const float a = std::clamp(game.damageIndicatorTimer / 0.65f, 0.0f, 1.0f);
            DrawRing(Vector2{ sw * 0.5f, sh * 0.5f }, 42.0f * s, 50.0f * s, deg - 24.0f, deg + 24.0f, 12,
                     Color{ 255, 65, 65, static_cast<unsigned char>(210.0f * a) });
        }
        if (!view.uiOpen && game.hitmarkerTimer > 0.0f) {
            const float cx = sw * 0.5f, cy = sh * 0.5f;
            const float r1 = 5.0f * s, r2 = 12.0f * s;
            const Color hc = game.hitmarkerKill ? Color{ 255, 72, 72, 245 } : Color{ 255, 255, 255, 235 };
            const float th = (game.hitmarkerKill ? 2.6f : 1.9f) * s;
            DrawLineEx(Vector2{ cx - r2, cy - r2 }, Vector2{ cx - r1, cy - r1 }, th, hc);
            DrawLineEx(Vector2{ cx + r1, cy - r1 }, Vector2{ cx + r2, cy - r2 }, th, hc);
            DrawLineEx(Vector2{ cx - r2, cy + r2 }, Vector2{ cx - r1, cy + r1 }, th, hc);
            DrawLineEx(Vector2{ cx + r1, cy + r1 }, Vector2{ cx + r2, cy + r2 }, th, hc);
        }
    }

    if (!view.isMenu && (view.isHub || game.phase == RunPhase::Playing)) {
        const Color stamCol = simPlayer.staminaExhausted ? Color{ 195, 110, 55, 255 } : Color{ 235, 192, 68, 255 };
        ui.DrawSmoothBar(16.0f * s, sh - 22.0f * s, 236.0f * s, 14.0f * s, simPlayer.stamina, simPlayer.maxStamina, stamCol, "ESTAMINA");
        if (game.phase == RunPhase::Playing && !game.backpack.items.empty() && game.backpack.maxSlots > 0) {
            const int weightPct = static_cast<int>(
                std::clamp(static_cast<float>(game.backpack.items.size()) / static_cast<float>(game.backpack.maxSlots), 0.0f, 1.0f) * 18.0f);
            if (weightPct > 0) {
                ui.DrawTextSmooth(TextFormat("Peso Mochila: -%d%% vel", weightPct),
                                  262.0f * s, sh - 21.0f * s, 11.5f * s, Color{ 235, 185, 110, 255 });
            }
        }
    }

    if (game.phase == RunPhase::Playing) {
        for (const auto& e : game.enemies) {
            if (e.alive && e.kind == EnemyKind::Boss && Vector3Distance(e.position, renderPlayer.position) <= 50.0f) {
                const float bw = 380.0f * s;
                ui.DrawSmoothBar(sw * 0.5f - bw * 0.5f, 56.0f * s, bw, 22.0f * s,
                                 e.hp, e.maxHp, Color{ 220, 65, 95, 255 }, "GUARDIAO DA RELIQUIA");
                break;
            }
        }

        const int mins = static_cast<int>(game.collapseTimer) / 60;
        const int secs = static_cast<int>(game.collapseTimer) % 60;
        const Color timerColor = (game.collapseTimer < 25.0f) ? Color{ 255, 95, 95, 255 } : Color{ 230, 240, 252, 255 };
        ui.DrawPanel(Rectangle{ static_cast<float>(sw) - 252.0f * s, 14.0f * s, 238.0f * s, 88.0f * s },
                     Color{ 16, 22, 34, 205 }, Color{ 255, 255, 255, 95 }, 0.16f);
        ui.DrawTextSmooth(TextFormat("Colapso  %02d:%02d", mins, secs), static_cast<float>(sw) - 236.0f * s, 24.0f * s, 18.0f * s, timerColor);
        ui.DrawTextSmooth(TextFormat("Alarme: %d / 3", game.alarmLevel), static_cast<float>(sw) - 236.0f * s, 50.0f * s, 14.0f * s,
                          (game.alarmLevel >= 2) ? Color{ 255, 130, 120, 255 } : LIGHTGRAY);
        ui.DrawTextSmooth(TextFormat("Ouro: %d  |  Mochila: %d/%d", game.bagGold, static_cast<int>(game.backpack.items.size()), game.backpack.maxSlots),
                          static_cast<float>(sw) - 236.0f * s, 72.0f * s, 13.0f * s, GOLD);

        const float portalDist = Vector3Distance(renderPlayer.position, game.portalCenter);
        ui.DrawTextSmooth(TextFormat("Portal: %.0fm", portalDist),
                          static_cast<float>(sw) - 236.0f * s, 108.0f * s, 13.0f * s, Color{ 95, 232, 255, 255 });

        for (int i = 0; i < static_cast<int>(game.killFeed.size()); ++i) {
            const auto& kf = game.killFeed[i];
            const float alpha = std::min(1.0f, kf.lifetime / 1.2f);
            const float kw = ui.MeasureTextSmooth(kf.text, 13.0f * s) + 20.0f * s;
            const float kx = static_cast<float>(sw) - kw - 14.0f * s;
            const float ky = 132.0f * s + i * (26.0f * s);
            DrawRectangleRounded(Rectangle{ kx, ky, kw, 22.0f * s }, 0.35f, 6,
                                 Color{ 14, 18, 28, static_cast<unsigned char>(180.0f * alpha) });
            Color tc = kf.color;
            tc.a = static_cast<unsigned char>(255.0f * alpha);
            ui.DrawTextSmooth(kf.text, kx + 10.0f * s, ky + 4.0f * s, 13.0f * s, tc);
        }

        if (game.openVaultIndex == -1 && !game.inventoryOpen && !view.mapExpanded && view.pausePage == PausePage::None) {
            if (game.nearClosedVault) {
                ui.DrawProgressBar(sw * 0.5f - 135.0f * s, sh - 120.0f * s, 270.0f * s, 16.0f * s,
                                   game.activeVaultProgress, GOLD, "Segure [F] para destrancar o cofre");
            } else if (game.nearOpenedVault) {
                const float tw = ui.MeasureTextSmooth("Pressione [F] para abrir o cofre", 17.0f * s);
                ui.DrawPanel(Rectangle{ sw * 0.5f - tw * 0.5f - 16.0f * s, sh - 128.0f * s, tw + 32.0f * s, 34.0f * s },
                             Color{ 18, 24, 36, 215 }, GOLD, 0.3f);
                ui.DrawTextSmooth("Pressione [F] para abrir o cofre", sw * 0.5f - tw * 0.5f, sh - 119.0f * s, 17.0f * s, GOLD);
            } else if (game.playerInPortal || game.extractProgress > 0.0f) {
                ui.DrawProgressBar(sw * 0.5f - 135.0f * s, sh - 120.0f * s, 270.0f * s, 16.0f * s,
                                   game.extractProgress, Color{ 70, 220, 250, 255 }, "Extraindo... permaneca no portal!");
            }
        }

        if ((game.openVaultIndex != -1 || game.inventoryOpen) && view.pausePage == PausePage::None) {
            Inventory* vaultPtr = nullptr;
            const char* vaultTitle = "COFRE";
            if (game.openVaultIndex >= 0 && game.openVaultIndex < static_cast<int>(game.vaults.size())) {
                vaultPtr = &game.vaults[game.openVaultIndex].grid;
                vaultTitle = game.vaults[game.openVaultIndex].isMain ? "COFRE PRINCIPAL" : "COFRE";
            }
            bool closeInv = false;
            DrawRunInventoryUI(ui, audio, view.drag, vaultPtr, vaultTitle, game.backpack, game.save, closeInv, s);
            if (closeInv) {
                game.openVaultIndex = -1;
                game.inventoryOpen = false;
                view.drag.Clear();
                audio.PlayUIClose();
            }
        }

        ui.DrawSmoothBar(16.0f * s, sh - 80.0f * s, 236.0f * s, 24.0f * s, simPlayer.hp, simPlayer.maxHp, Color{ 218, 72, 78, 255 }, "HP");
        ui.DrawSmoothBar(16.0f * s, sh - 50.0f * s, 236.0f * s, 24.0f * s, simPlayer.mana, simPlayer.maxMana, Color{ 62, 148, 238, 255 }, "MANA");

        ui.DrawKeyPill(262.0f * s, sh - 80.0f * s, "3", TextFormat("Vida x%d", game.backpack.CountItem(8)));
        ui.DrawKeyPill(262.0f * s, sh - 50.0f * s, "4", TextFormat("Mana x%d", game.backpack.CountItem(9)));

        const float cw = 156.0f * s, ch = 54.0f * s;
        const float cx = static_cast<float>(sw) - (cw * 3.0f + 20.0f * s + 16.0f * s);
        const float cy = static_cast<float>(sh) - 78.0f * s;
        ui.DrawAbilityCard(cx, cy, cw, ch, "LMB", MagicSystem::GetPrimaryName(simPlayer.activeClass), magic.primaryCooldown, magic.primaryMaxCooldown);
        ui.DrawAbilityCard(cx + cw + 10.0f * s, cy, cw, ch, "Q", MagicSystem::GetUtility1Name(simPlayer.activeClass), magic.utility1Cooldown, magic.utility1MaxCooldown);
        ui.DrawAbilityCard(cx + (cw + 10.0f * s) * 2.0f, cy, cw, ch, "E", MagicSystem::GetUtility2Name(simPlayer.activeClass), magic.utility2Cooldown, magic.utility2MaxCooldown);
    }
}

void RenderPartyMenu(const UIManager& ui, const ExtractionState& game, NetManager& net,
                     HudViewState& view, int sw, int sh, float s) {
    if (!view.partyMenuOpen || view.isMenu || view.pausePage != PausePage::None) return;

    const float pw = 540.0f * s, ph = 380.0f * s;
    const float px = sw * 0.5f - pw * 0.5f, py = sh * 0.5f - ph * 0.5f;
    ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 18, 26, 40, 245 }, Color{ 85, 190, 255, 230 }, 0.05f);
    ui.DrawTextSmooth("GRUPO (PARTY) & CLA", px + 22.0f * s, py + 18.0f * s, 21.0f * s, SKYBLUE);
    if (ui.DrawButton(Rectangle{ px + pw - 96.0f * s, py + 14.0f * s, 78.0f * s, 30.0f * s },
                      "Fechar", 13.0f * s, Color{ 58, 36, 42, 235 }, Color{ 220, 100, 110, 220 })) {
        view.partyMenuOpen = false;
    }

    ui.DrawTextSmooth(TextFormat("Voce: %s%s  |  Grupo atual: %s  |  Rede: %s",
                                 game.save.clanTag.empty() ? "" : TextFormat("[%s] ", game.save.clanTag.c_str()),
                                 game.save.playerName.c_str(),
                                 net.GetPartyId() == 0 ? "SOLO" : TextFormat("Grupo #%u", net.GetPartyId()),
                                 net.GetStatusText()),
                      px + 22.0f * s, py + 52.0f * s, 13.5f * s, LIGHTGRAY);

    ui.DrawTextSmooth("Escolha um Grupo (fogo amigo desativado entre aliados):", px + 22.0f * s, py + 84.0f * s, 13.5f * s, WHITE);
    for (uint32_t g = 0; g <= 5; ++g) {
        const float bx = px + 22.0f * s + g * 84.0f * s;
        const bool active = (net.GetPartyId() == g);
        const char* glbl = (g == 0) ? "Solo" : TextFormat("G%u", g);
        if (ui.DrawButton(Rectangle{ bx, py + 108.0f * s, 76.0f * s, 36.0f * s }, glbl, 14.0f * s,
                          active ? Color{ 38, 86, 128, 242 } : Color{ 32, 40, 56, 230 },
                          active ? GOLD : SKYBLUE)) {
            net.SetPartyId(g);
        }
    }

    ui.DrawTextSmooth(TextFormat("Jogadores Online (%d):", net.GetPeerCount()), px + 22.0f * s, py + 164.0f * s, 15.0f * s, GOLD);
    if (net.GetRemotePlayers().empty()) {
        ui.DrawTextSmooth("(nenhum outro jogador conectado — use F5 Host / F6 Join)", px + 22.0f * s, py + 194.0f * s, 13.5f * s, GRAY);
    } else {
        int idx = 0;
        for (const auto& [rid, rp] : net.GetRemotePlayers()) {
            if (idx >= 5) break;
            const bool ally = net.IsFriendly(rp);
            const char* rname = (rp.name[0] != '\0') ? rp.name : TextFormat("Player %u", rid);
            const char* rtag = (rp.clanTag[0] != '\0') ? TextFormat("[%s] ", rp.clanTag) : "";
            ui.DrawTextSmooth(TextFormat("- %s%s  (%s)  [%s]",
                                         rtag, rname, rp.isHub ? "Hub" : "Ilhas", ally ? "ALIADO" : "RIVAL"),
                              px + 24.0f * s, py + 194.0f * s + idx * 28.0f * s, 14.5f * s,
                              ally ? Color{ 100, 205, 255, 255 } : Color{ 255, 120, 120, 255 });
            idx++;
        }
    }
}

void RenderEndOfRun(engine::EngineContext& ctx, const UIManager& ui, ExtractionState& game,
                    const HudViewState& view, const HudCallbacks& cb, int sw, int sh, float s) {
    if ((game.phase != RunPhase::Extracted && game.phase != RunPhase::Defeated) || view.pausePage != PausePage::None) {
        return;
    }

    DrawRectangle(0, 0, sw, sh, Color{ 10, 14, 22, 170 });
    const bool won = (game.phase == RunPhase::Extracted);
    const char* title = won ? "EXTRAIDO!" : "DERROTADO";
    const Color titleColor = won ? Color{ 90, 235, 195, 255 } : Color{ 255, 90, 95, 255 };
    const float tw = ui.MeasureTextSmooth(title, 52.0f * s);
    ui.DrawTextSmooth(title, sw * 0.5f - tw * 0.5f, sh * 0.5f - 96.0f * s, 52.0f * s, titleColor);

    const char* summary = won
        ? TextFormat("Saque salvo: %d ouro  |  %d itens  |  Banco: %d",
                     game.bagGold, static_cast<int>(game.backpack.items.size()), game.save.bankGold)
        : TextFormat("Saque perdido: %d ouro  |  %d itens  |  Banco: %d",
                     game.bagGold, static_cast<int>(game.backpack.items.size()), game.save.bankGold);
    const int mins = static_cast<int>(game.runElapsedTime) / 60;
    const int secs = static_cast<int>(game.runElapsedTime) % 60;
    const char* statsLine = TextFormat("Tempo: %02d:%02d  |  Abates: %d  |  Dano: %.0f  |  Poder da Run: %.1f (HP x%.2f)",
                                       mins, secs, game.enemiesDefeated, game.totalDamageDealt,
                                       game.activeWorldPower, game.enemyHpScale);
    const float stw = ui.MeasureTextSmooth(statsLine, 15.0f * s);
    ui.DrawTextSmooth(statsLine, sw * 0.5f - stw * 0.5f, sh * 0.5f - 6.0f * s, 15.0f * s, Color{ 175, 220, 255, 255 });
    const float swText = ui.MeasureTextSmooth(summary, 22.0f * s);
    ui.DrawTextSmooth(summary, sw * 0.5f - swText * 0.5f, sh * 0.5f - 28.0f * s, 22.0f * s, WHITE);

    const float bw = 180.0f * s, bh = 44.0f * s, bg = 16.0f * s;
    const float bx = sw * 0.5f - (bw * 3.0f + bg * 2.0f) * 0.5f;
    const float by = sh * 0.5f + 26.0f * s;
    if (ui.DrawButton(Rectangle{ bx, by, bw, bh }, "[R] Nova Run", 16.0f * s, Color{ 38, 78, 66, 235 }, Color{ 90, 235, 195, 220 })) {
        cb.scheduleResetRun(true, game.activeContract);
    }
    if (ui.DrawButton(Rectangle{ bx + bw + bg, by, bw, bh }, "[H] Esconderijo", 16.0f * s, Color{ 38, 52, 82, 235 }, SKYBLUE)) {
        cb.scheduleResetRun(false, ContractId::WindRuins);
    }
    if (ui.DrawButton(Rectangle{ bx + (bw + bg) * 2.0f, by, bw, bh }, "Sair do Jogo", 16.0f * s, Color{ 78, 36, 44, 235 }, Color{ 235, 95, 105, 220 })) {
        game.save.Save();
        ctx.RequestQuit();
    }
}

void RenderMainMenu(engine::EngineContext& ctx, const UIManager& ui, ExtractionState& game,
                    const HudViewState& view, const HudCallbacks& cb, int sw, int sh, float s) {
    if (!view.isMenu) return;

    DrawRectangle(0, 0, sw, sh, Color{ 10, 14, 24, 155 });
    const float pw = 700.0f * s, ph = 490.0f * s;
    const float px = sw * 0.5f - pw * 0.5f, py = sh * 0.5f - ph * 0.5f;
    ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 18, 24, 36, 244 }, GOLD, 0.05f);

    const char* title = "ARCANE HEIST";
    const float tw = ui.MeasureTextSmooth(title, 34.0f * s);
    ui.DrawTextSmooth(title, sw * 0.5f - tw * 0.5f, py + 18.0f * s, 34.0f * s, GOLD);
    ui.DrawTextSmooth("SELECIONE OU CRIE UM MUNDO (SAVE ISOLADO)", px + 24.0f * s, py + 62.0f * s, 14.0f * s, SKYBLUE);

    for (int i = 0; i < static_cast<int>(view.savePreviews.size()) && i < 4; ++i) {
        const SaveData& preview = view.savePreviews[i];
        const bool selected = (i == view.selectedSaveIdx);
        const float rowY = py + 90.0f * s + i * 54.0f * s;
        const Rectangle slotRect{ px + 24.0f * s, rowY, pw - 134.0f * s, 46.0f * s };
        const char* tagPrefix = preview.clanTag.empty() ? "" : TextFormat("[%s] ", preview.clanTag.c_str());
        const char* rowLabel = TextFormat("%s%s  —  $%d  |  Runs: %d  |  Extracoes: %d",
                                          tagPrefix, preview.playerName.c_str(), preview.bankGold,
                                          preview.totalRuns, preview.totalExtractions);
        if (ui.DrawButton(slotRect, rowLabel, 14.5f * s,
                          selected ? Color{ 44, 68, 92, 242 } : Color{ 28, 34, 48, 232 },
                          selected ? GOLD : Color{ 85, 102, 128, 190 })) {
            cb.selectSaveSlot(i);
        }

        if (view.saveSlots.size() > 1) {
            if (ui.DrawButton(Rectangle{ px + pw - 100.0f * s, rowY, 76.0f * s, 46.0f * s },
                              "Excluir", 13.0f * s, Color{ 76, 34, 42, 235 }, Color{ 225, 95, 105, 220 })) {
                cb.deleteSaveSlot(i);
                break;
            }
        }
    }

    const float idY = py + 316.0f * s;
    ui.DrawTextSmooth("Identidade no Servidor (clique para digitar):", px + 24.0f * s, idY, 13.0f * s, LIGHTGRAY);
    if (ui.DrawButton(Rectangle{ px + 24.0f * s, idY + 22.0f * s, 360.0f * s, 38.0f * s },
                      TextFormat("Nome: %s%s", game.save.playerName.c_str(), view.menuEditField == 1 ? "_" : ""),
                      15.0f * s, Color{ 28, 36, 52, 240 }, view.menuEditField == 1 ? GOLD : SKYBLUE)) {
        cb.toggleEditIdentityField(1);
    }
    if (ui.DrawButton(Rectangle{ px + 398.0f * s, idY + 22.0f * s, 278.0f * s, 38.0f * s },
                      TextFormat("Cla [TAG]: %s%s", game.save.clanTag.c_str(), view.menuEditField == 2 ? "_" : ""),
                      15.0f * s, Color{ 28, 36, 52, 240 }, view.menuEditField == 2 ? GOLD : SKYBLUE)) {
        cb.toggleEditIdentityField(2);
    }

    const float btnY = py + ph - 68.0f * s;
    if (ui.DrawButton(Rectangle{ px + 24.0f * s, btnY, 195.0f * s, 46.0f * s },
                      "+ Novo Mundo", 16.0f * s, Color{ 38, 52, 82, 240 }, SKYBLUE)) {
        cb.createSaveSlot();
    }
    if (ui.DrawButton(Rectangle{ px + 232.0f * s, btnY, 276.0f * s, 46.0f * s },
                      "ENTRAR NO MUNDO", 18.0f * s, Color{ 38, 86, 68, 245 }, Color{ 100, 240, 190, 235 })) {
        cb.enterSelectedWorld();
    }
    if (ui.DrawButton(Rectangle{ px + 522.0f * s, btnY, 154.0f * s, 46.0f * s },
                      "Sair", 16.0f * s, Color{ 82, 36, 44, 240 }, Color{ 235, 95, 105, 220 })) {
        game.save.Save();
        ctx.RequestQuit();
    }
}

void RenderPauseMenu(engine::EngineContext& ctx, const UIManager& ui, ExtractionState& game,
                     HudViewState& view, const HudCallbacks& cb, int sw, int sh, float s) {
    if (view.pausePage == PausePage::None) return;

    DrawRectangle(0, 0, sw, sh, Color{ 8, 12, 20, 175 });
    const float pw = 420.0f * s;
    const float ph = (view.pausePage == PausePage::Main) ? (350.0f * s) : (360.0f * s);
    const float px = sw * 0.5f - pw * 0.5f, py = sh * 0.5f - ph * 0.5f;
    ui.DrawPanel(Rectangle{ px, py, pw, ph }, Color{ 20, 26, 40, 246 }, Color{ 110, 195, 250, 220 }, 0.06f);

    if (view.pausePage == PausePage::Main) {
        const float tw = ui.MeasureTextSmooth("MENU", 28.0f * s);
        ui.DrawTextSmooth("MENU", sw * 0.5f - tw * 0.5f, py + 24.0f * s, 28.0f * s, GOLD);

        if (ui.DrawButton(Rectangle{ px + 40.0f * s, py + 82.0f * s, pw - 80.0f * s, 48.0f * s },
                          "Voltar ao Jogo", 18.0f * s, Color{ 38, 72, 62, 240 }, Color{ 100, 235, 190, 220 })) {
            view.pausePage = PausePage::None;
        }
        if (ui.DrawButton(Rectangle{ px + 40.0f * s, py + 144.0f * s, pw - 80.0f * s, 48.0f * s },
                          "Configuracoes", 18.0f * s, Color{ 38, 52, 78, 240 }, SKYBLUE)) {
            view.pausePage = PausePage::Settings;
        }
        if (ui.DrawButton(Rectangle{ px + 40.0f * s, py + 206.0f * s, pw - 80.0f * s, 48.0f * s },
                          "Trocar Mundo (Menu)", 18.0f * s, Color{ 56, 48, 78, 240 }, GOLD)) {
            cb.returnToMainMenu();
        }
        if (ui.DrawButton(Rectangle{ px + 40.0f * s, py + 268.0f * s, pw - 80.0f * s, 48.0f * s },
                          "Sair do Jogo (Salvar)", 18.0f * s, Color{ 82, 36, 44, 240 }, Color{ 235, 95, 105, 220 })) {
            game.save.Save();
            ctx.RequestQuit();
        }
    } else {
        const float tw = ui.MeasureTextSmooth("CONFIGURACOES", 24.0f * s);
        ui.DrawTextSmooth("CONFIGURACOES", sw * 0.5f - tw * 0.5f, py + 20.0f * s, 24.0f * s, SKYBLUE);

        if (ui.DrawButton(Rectangle{ px + 32.0f * s, py + 72.0f * s, pw - 64.0f * s, 42.0f * s },
                          TextFormat("Tela Cheia: %s", ctx.window.IsFullscreen() ? "LIGADA" : "DESLIGADA"),
                          16.0f * s, Color{ 38, 50, 72, 240 }, Color{ 140, 195, 240, 200 })) {
            ctx.window.ToggleFullscreen();
        }
        if (ui.DrawButton(Rectangle{ px + 32.0f * s, py + 126.0f * s, pw - 64.0f * s, 42.0f * s },
                          TextFormat("FPS Alvo: %s", kFpsLabels[view.fpsPresetIndex]),
                          16.0f * s, Color{ 38, 50, 72, 240 }, Color{ 140, 195, 240, 200 })) {
            view.fpsPresetIndex = (view.fpsPresetIndex + 1) % 4;
            ctx.window.SetTargetFPS(kFpsPresets[view.fpsPresetIndex]);
        }
        if (ui.DrawButton(Rectangle{ px + 32.0f * s, py + 180.0f * s, pw - 64.0f * s, 42.0f * s },
                          TextFormat("HUD Debug [F3]: %s", view.showDebugHud ? "LIGADO" : "DESLIGADO"),
                          16.0f * s, Color{ 38, 50, 72, 240 }, Color{ 140, 195, 240, 200 })) {
            view.showDebugHud = !view.showDebugHud;
        }

        ui.DrawTextSmooth(TextFormat("Volume Geral: %d%%", static_cast<int>(view.masterVolume * 100.0f + 0.5f)),
                          px + 34.0f * s, py + 236.0f * s, 15.0f * s, WHITE);
        if (ui.DrawButton(Rectangle{ px + 32.0f * s, py + 260.0f * s, 50.0f * s, 32.0f * s }, "-", 18.0f * s, Color{ 44, 54, 74, 240 }, SKYBLUE)) {
            view.masterVolume = std::max(0.0f, view.masterVolume - 0.1f);
            ctx.audio.SetMasterVolume(view.masterVolume);
        }
        ui.DrawSmoothBar(px + 92.0f * s, py + 264.0f * s, pw - 184.0f * s, 24.0f * s,
                         view.masterVolume * 100.0f, 100.0f, Color{ 85, 210, 165, 255 }, "VOL");
        if (ui.DrawButton(Rectangle{ px + pw - 82.0f * s, py + 260.0f * s, 50.0f * s, 32.0f * s }, "+", 18.0f * s, Color{ 44, 54, 74, 240 }, SKYBLUE)) {
            view.masterVolume = std::min(1.0f, view.masterVolume + 0.1f);
            ctx.audio.SetMasterVolume(view.masterVolume);
        }

        if (ui.DrawButton(Rectangle{ px + 40.0f * s, py + 306.0f * s, pw - 80.0f * s, 40.0f * s },
                          "Voltar", 16.0f * s, Color{ 44, 54, 74, 240 }, GOLD)) {
            view.pausePage = PausePage::Main;
        }
    }
}

} // namespace

void GameHudAndMenus::RenderAll(engine::EngineContext& ctx,
                                const UIManager& ui,
                                GameAudioDirector& audio,
                                const World& activeWorld,
                                Player& simPlayer,
                                const Player& renderPlayer,
                                const MagicSystem& magic,
                                ExtractionState& game,
                                NetManager& net,
                                const Camera3D& camera,
                                HudViewState& view,
                                const HudCallbacks& cb) {
    const int sw = ctx.window.GetWidth();
    const int sh = ctx.window.GetHeight();
    const float s = UIManager::GetUIScale(sh);

    // Nameplates 3D -> 2D sobre jogadores remotos
    if (!view.isMenu) {
        const Vector3 camFwd = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        for (const auto& [id, rp] : net.GetRemotePlayers()) {
            if (rp.isHub != view.isHub) continue;
            const Vector3 headWorld = Vector3Add(rp.position, Vector3{ 0.0f, 2.45f, 0.0f });
            if (Vector3DotProduct(camFwd, Vector3Subtract(headWorld, camera.position)) <= 0.1f) continue;

            const Vector2 screenPos = GetWorldToScreen(headWorld, camera);
            const char* displayName = (rp.name[0] != '\0') ? rp.name : TextFormat("Player %u", rp.id);
            const char* label = (rp.clanTag[0] != '\0') ? TextFormat("[%s] %s", rp.clanTag, displayName) : displayName;
            const bool friendly = net.IsFriendly(rp);
            const float fontSize = 13.0f * s;
            const float tw = ui.MeasureTextSmooth(label, fontSize);
            const Rectangle tagRect{ screenPos.x - tw * 0.5f - 8.0f * s, screenPos.y - 12.0f * s, tw + 16.0f * s, 22.0f * s };
            ui.DrawPanel(tagRect, Color{ 16, 22, 34, 205 },
                         friendly ? Color{ 85, 185, 255, 230 } : Color{ 235, 105, 110, 220 }, 0.35f);
            ui.DrawTextSmooth(label, tagRect.x + 8.0f * s, tagRect.y + 4.0f * s, fontSize,
                              friendly ? Color{ 140, 215, 255, 255 } : WHITE);
        }
    }

    // Mira central
    if (!view.uiOpen && !view.isMenu && (view.isHub || game.phase == RunPhase::Playing)) {
        DrawCircle(sw / 2, sh / 2, 3.0f * s, Color{ 255, 255, 255, 225 });
        DrawCircleLines(sw / 2, sh / 2, 6.5f * s, Color{ 255, 255, 255, 115 });
    }

    // FPS
    ui.DrawPanel(Rectangle{ 14.0f * s, 14.0f * s, 112.0f * s, 32.0f * s }, Color{ 16, 22, 34, 200 }, Color{ 255, 255, 255, 95 }, 0.35f);
    ui.DrawTextSmooth(TextFormat("FPS: %d", ctx.window.GetFPS()), 26.0f * s, 21.0f * s, 16.0f * s, Color{ 125, 225, 255, 255 });

    // Mini-mapa fixo
    if (!view.isMenu && !view.mapExpanded && view.pausePage == PausePage::None && (view.isHub || game.phase == RunPhase::Playing)) {
        ui.DrawMapWidget(Rectangle{ 14.0f * s, 54.0f * s, 164.0f * s, 164.0f * s },
                         activeWorld, renderPlayer, game, &net.GetRemotePlayers(), view.isHub, false, net.GetPartyId());
    }

    // HUD de Telemetria da Engine ([F3]) — exibe métricas reais de Assets, Frustum Culling e Render Passes!
    if (view.showDebugHud) {
        ui.DrawPanel(Rectangle{ 14.0f * s, 228.0f * s, 415.0f * s, 116.0f * s }, Color{ 16, 22, 34, 210 }, Color{ 120, 190, 240, 140 }, 0.14f);
        ui.DrawTextSmooth(
            TextFormat("Local: %s  |  Cam: %s  |  ENet: %s (%d)",
                       view.isHub ? "ESCONDERIJO" : "ILHAS",
                       view.viewMode == CameraModeView::FirstPerson ? "1P" : "3P",
                       net.GetStatusText(), net.GetPeerCount()),
            24.0f * s, 238.0f * s, 13.0f * s, Color{ 225, 235, 248, 255 }
        );
        ui.DrawTextSmooth(
            TextFormat("Pos: %.1f, %.1f, %.1f  |  Runa: %s",
                       renderPlayer.position.x, renderPlayer.position.y, renderPlayer.position.z,
                       game.save.equippedRuneId >= 0 ? GetItemDef(game.save.equippedRuneId).name : "nenhuma"),
            24.0f * s, 258.0f * s, 13.0f * s, Color{ 195, 212, 230, 255 }
        );
        const engine::AssetStats as = ctx.assets.GetStats();
        const engine::RenderStats& rs = ctx.renderer.GetLastFrameStats();
        ui.DrawTextSmooth(
            TextFormat("Assets: %d mdl | %d tex | %d sfx | %d shd",
                       static_cast<int>(as.models), static_cast<int>(as.textures),
                       static_cast<int>(as.sounds), static_cast<int>(as.shaders)),
            24.0f * s, 279.0f * s, 12.0f * s, Color{ 255, 215, 150, 255 }
        );
        ui.DrawTextSmooth(
            TextFormat("RenderPass: %u/%u vis (%u culled) | %u rigs (%u skin)",
                       rs.visibleStatic, rs.submittedStatic, rs.culledByFrustum,
                       rs.visibleActors, rs.skinningUpdates),
            24.0f * s, 299.0f * s, 12.0f * s, Color{ 145, 225, 175, 255 }
        );
        ui.DrawTextSmooth("F5: Host  |  F6: Join (IP clip)  |  F7: Sair rede",
                          24.0f * s, 319.0f * s, 11.5f * s, Color{ 160, 205, 245, 255 });
    }

    // Pílulas de atalhos
    if (!view.uiOpen && (view.isHub || game.phase == RunPhase::Playing)) {
        const float py = static_cast<float>(sh) - 38.0f * s;
        if (view.isHub) {
            const float startX = sw * 0.5f - 280.0f * s, step = 92.0f * s;
            ui.DrawKeyPill(startX + step * 0, py, "V", "Cam");
            ui.DrawKeyPill(startX + step * 1, py, "X", "Ombro");
            ui.DrawKeyPill(startX + step * 2, py, "1-5", "Classe");
            ui.DrawKeyPill(startX + step * 3, py, "M", "Mapa");
            ui.DrawKeyPill(startX + step * 4, py, "F", "Usar");
            ui.DrawKeyPill(startX + step * 5, py, "ESC", "Menu");
        } else {
            const float startX = sw * 0.5f - 260.0f * s, step = 88.0f * s;
            ui.DrawKeyPill(startX + step * 0, py, "V", "Cam");
            ui.DrawKeyPill(startX + step * 1, py, "X", "Ombro");
            ui.DrawKeyPill(startX + step * 2, py, "M", "Mapa");
            ui.DrawKeyPill(startX + step * 3, py, "I", "Mochila");
            ui.DrawKeyPill(startX + step * 4, py, "ESC", "Menu");
        }
    }

    // Mensagem temporária no topo
    if (game.statusTimer > 0.0f) {
        const float msgW = ui.MeasureTextSmooth(game.statusMessage, 17.0f * s);
        const Rectangle mr{ sw * 0.5f - msgW * 0.5f - 18.0f * s, 18.0f * s, msgW + 36.0f * s, 36.0f * s };
        ui.DrawPanel(mr, Color{ 18, 24, 36, 220 }, Color{ 255, 215, 110, 180 }, 0.35f);
        ui.DrawTextSmooth(game.statusMessage, mr.x + 18.0f * s, mr.y + 9.0f * s, 17.0f * s, Color{ 255, 238, 175, 255 });
    }

    // Prompt de estação no Hub
    if (view.isHub && !view.uiOpen && view.hubPrompt) {
        const float tw = ui.MeasureTextSmooth(view.hubPrompt, 18.0f * s);
        const Rectangle pr{ sw * 0.5f - tw * 0.5f - 18.0f * s, sh - 122.0f * s, tw + 36.0f * s, 38.0f * s };
        ui.DrawPanel(pr, Color{ 18, 24, 36, 222 }, GOLD, 0.3f);
        ui.DrawTextSmooth(view.hubPrompt, pr.x + 18.0f * s, pr.y + 9.0f * s, 18.0f * s, GOLD);
    }

    RenderHubStations(ui, audio, simPlayer, game, view, cb, sw, sh, s);
    RenderCombatHud(ui, audio, simPlayer, renderPlayer, magic, game, camera, view, sw, sh, s);

    if (view.mapExpanded && view.pausePage == PausePage::None && (view.isHub || game.phase == RunPhase::Playing)) {
        const float mw = static_cast<float>(sw) * 0.62f;
        const float mh = static_cast<float>(sh) * 0.62f;
        ui.DrawMapWidget(Rectangle{ (sw - mw) * 0.5f, (sh - mh) * 0.5f, mw, mh },
                         activeWorld, renderPlayer, game, &net.GetRemotePlayers(), view.isHub, true, net.GetPartyId());
    }

    RenderPartyMenu(ui, game, net, view, sw, sh, s);
    RenderEndOfRun(ctx, ui, game, view, cb, sw, sh, s);
    RenderMainMenu(ctx, ui, game, view, cb, sw, sh, s);
    RenderPauseMenu(ctx, ui, game, view, cb, sw, sh, s);
}
