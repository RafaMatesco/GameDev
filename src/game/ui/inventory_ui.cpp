#include "inventory_ui.h"

#include <algorithm>

static void UnequipIfMissingFromStash(SaveData& save, int itemId) {
    if (save.equippedGrimoireId != itemId && save.equippedRuneId != itemId) return;
    for (const auto& it : save.stashGrid.items) {
        if (it.id == itemId) return;
    }
    if (save.equippedGrimoireId == itemId) save.equippedGrimoireId = -1;
    if (save.equippedRuneId == itemId) save.equippedRuneId = -1;
}

static void DrawItemContextMenu(const UIManager& ui, GameAudioDirector& audio, DragState& drag,
                                Inventory* vaultGrid, Inventory* backpack, SaveData* save,
                                bool allowSell, float s) {
    ItemContextMenu& ctx = drag.contextMenu;
    if (!ctx.open) return;

    Inventory* inv = nullptr;
    Inventory* moveTarget = nullptr;
    const char* moveLabel = nullptr;
    if (ctx.source == DragSource::Stash && save) {
        inv = &save->stashGrid;
    } else if (ctx.source == DragSource::Backpack && backpack) {
        inv = backpack;
        if (vaultGrid) { moveTarget = vaultGrid; moveLabel = "Mover para Cofre"; }
    } else if (ctx.source == DragSource::Vault && vaultGrid) {
        inv = vaultGrid;
        if (backpack) { moveTarget = backpack; moveLabel = "Mover para Mochila"; }
    }

    if (!inv || ctx.itemIndex < 0 || ctx.itemIndex >= static_cast<int>(inv->items.size())) {
        ctx.Clear();
        return;
    }

    const ItemInstance item = inv->items[ctx.itemIndex];
    const ItemDef& def = GetItemDef(item.id);
    const bool isEquipable = (def.category == ItemCategory::Grimoire || def.category == ItemCategory::Rune);
    const bool isEquipped = save && ((def.category == ItemCategory::Grimoire && save->equippedGrimoireId == def.id) ||
                                     (def.category == ItemCategory::Rune && save->equippedRuneId == def.id));

    int btnCount = 1; // Descartar sempre disponível
    if (isEquipable && save) ++btnCount;
    if (moveTarget) ++btnCount;
    if (allowSell && save) ++btnCount;

    const float mw = 196.0f * s;
    const float headerH = 44.0f * s;
    const float btnH = 28.0f * s;
    const float btnGap = 5.0f * s;
    const float pad = 10.0f * s;
    const float mh = headerH + btnCount * btnH + (btnCount - 1) * btnGap + pad;

    float mx = std::clamp(ctx.pos.x, 8.0f, static_cast<float>(GetScreenWidth()) - mw - 8.0f);
    float my = std::clamp(ctx.pos.y, 8.0f, static_cast<float>(GetScreenHeight()) - mh - 8.0f);
    Rectangle panel{ mx, my, mw, mh };

    ui.DrawPanel(panel, Color{ 18, 22, 30, 250 }, GetRarityColor(def.rarity), 0.08f);
    ui.DrawTextSmooth(def.name, mx + pad, my + 8.0f * s, 13.0f * s, GetRarityColor(def.rarity));
    ui.DrawTextSmooth(TextFormat("Valor: $%d%s", def.valueGold * item.quantity, isEquipped ? "  (EQUIPADO)" : ""),
                      mx + pad, my + 24.0f * s, 10.5f * s, Color{ 210, 218, 232, 255 });

    float curY = my + headerH;
    bool actionTaken = false;

    if (isEquipable && save) {
        if (ui.DrawButton(Rectangle{ mx + pad, curY, mw - pad * 2.0f, btnH },
                          isEquipped ? "Desequipar" : "Equipar", 12.0f * s,
                          Color{ 44, 58, 86, 240 }, Color{ 115, 195, 255, 220 })) {
            if (def.category == ItemCategory::Grimoire) {
                save->equippedGrimoireId = isEquipped ? -1 : def.id;
            } else {
                save->equippedRuneId = isEquipped ? -1 : def.id;
            }
            save->Save();
            audio.PlayUIEquip();
            actionTaken = true;
        }
        curY += btnH + btnGap;
    }

    if (moveTarget && moveLabel) {
        if (ui.DrawButton(Rectangle{ mx + pad, curY, mw - pad * 2.0f, btnH },
                          moveLabel, 12.0f * s,
                          Color{ 38, 56, 68, 240 }, Color{ 120, 225, 195, 220 })) {
            if (moveTarget->AddItem(item.id, item.quantity)) {
                inv->RemoveAt(ctx.itemIndex);
                audio.PlayUIDrop();
            } else {
                audio.PlayUIError();
            }
            actionTaken = true;
        }
        curY += btnH + btnGap;
    }

    if (allowSell && save) {
        const int totalGold = def.valueGold * item.quantity;
        if (ui.DrawButton(Rectangle{ mx + pad, curY, mw - pad * 2.0f, btnH },
                          TextFormat("Vender (+$%d)", totalGold), 12.0f * s,
                          Color{ 64, 54, 28, 240 }, GOLD)) {
            if (save->SellFromStash(ctx.itemIndex)) {
                UnequipIfMissingFromStash(*save, def.id);
                save->Save();
                audio.PlayUISell();
            } else {
                audio.PlayUIError();
            }
            actionTaken = true;
        }
        curY += btnH + btnGap;
    }

    if (ui.DrawButton(Rectangle{ mx + pad, curY, mw - pad * 2.0f, btnH },
                      "Descartar (Jogar fora)", 12.0f * s,
                      Color{ 74, 30, 36, 240 }, Color{ 235, 95, 105, 230 })) {
        inv->RemoveAt(ctx.itemIndex);
        if (ctx.source == DragSource::Stash && save) {
            UnequipIfMissingFromStash(*save, def.id);
            save->Save();
        }
        audio.PlayUIClose();
        actionTaken = true;
    }

    if (actionTaken) {
        ctx.Clear();
        return;
    }

    // Fecha ao clicar fora do modal
    Vector2 mouse = GetMousePosition();
    if ((IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) &&
        !CheckCollisionPointRec(mouse, panel)) {
        ctx.Clear();
    }
}

static void DrawEmptyCell(Rectangle r, bool unlocked, float s) {
    Color bg = unlocked ? Color{ 32, 37, 46, 225 } : Color{ 22, 24, 30, 210 };
    Color border = unlocked ? Color{ 56, 64, 78, 190 } : Color{ 42, 46, 54, 150 };
    DrawRectangleRec(r, bg);
    DrawRectangleLinesEx(r, 1.0f, border);

    // X sutil no centro estilo Rob Run
    float pad = r.width * (unlocked ? 0.30f : 0.22f);
    Color xc = unlocked ? Color{ 58, 66, 80, 120 } : Color{ 95, 58, 62, 145 };
    DrawLineEx(Vector2{ r.x + pad, r.y + pad }, Vector2{ r.x + r.width - pad, r.y + r.height - pad }, 1.2f * s, xc);
    DrawLineEx(Vector2{ r.x + r.width - pad, r.y + pad }, Vector2{ r.x + pad, r.y + r.height - pad }, 1.2f * s, xc);
}

static void DrawItemCard(const UIManager& ui, Rectangle r, const ItemInstance& item, bool isDragged, float s) {
    const ItemDef& def = GetItemDef(item.id);
    Color rc = GetRarityColor(def.rarity);
    Color bg = Color{
        static_cast<unsigned char>(26 + rc.r / 6),
        static_cast<unsigned char>(30 + rc.g / 6),
        static_cast<unsigned char>(40 + rc.b / 6),
        static_cast<unsigned char>(isDragged ? 220 : 242)
    };

    DrawRectangleRounded(r, 0.12f, 6, bg);
    DrawRectangleRoundedLinesEx(r, 0.12f, 6, isDragged ? 2.2f : 1.5f, rc);

    // Ícone central
    ui.DrawItemIcon(r, item.id);

    // Faixa inferior discreta com nome ou valor
    if (r.width >= 80.0f * s) {
        ui.DrawTextSmooth(def.name, r.x + 6.0f * s, r.y + r.height - 17.0f * s, 10.5f * s, WHITE);
    } else {
        ui.DrawTextSmooth(TextFormat("$%d", def.valueGold), r.x + 4.0f * s, r.y + r.height - 14.0f * s, 9.5f * s, Color{ 235, 220, 165, 255 });
    }

    if (item.quantity > 1) {
        const char* qtyTxt = TextFormat("%d", item.quantity);
        float qw = ui.MeasureTextSmooth(qtyTxt, 11.0f * s);
        ui.DrawTextSmooth(qtyTxt, r.x + r.width - qw - 5.0f * s, r.y + 4.0f * s, 11.0f * s, WHITE);
    }
}

static void DrawGridCellsAndItems(const UIManager& ui, GameAudioDirector& audio, DragState& drag,
                                  Inventory& inv, DragSource sourceTag,
                                  float originX, float originY, float cellSize, float s,
                                  Inventory* quickTarget, bool allowRightClickSell, SaveData* sellSave) {
    inv.EnsureSpatialLayout();
    Vector2 mouse = GetMousePosition();

    // 1) Fundo das células
    for (int y = 0; y < inv.rows; ++y) {
        for (int x = 0; x < inv.cols; ++x) {
            Rectangle cr{ originX + x * cellSize, originY + y * cellSize, cellSize - 2.0f * s, cellSize - 2.0f * s };
            DrawEmptyCell(cr, inv.IsCellUnlocked(x, y), s);
        }
    }

    // 2) Preview de encaixe se estiver arrastando um item sobre esta grade
    if (drag.IsActive()) {
        int gx = static_cast<int>((mouse.x - originX) / cellSize);
        int gy = static_cast<int>((mouse.y - originY) / cellSize);
        if (gx >= 0 && gy >= 0 && gx < inv.cols && gy < inv.rows) {
            const ItemDef& def = GetItemDef(drag.item.id);
            int ignoreIdx = (drag.source == sourceTag) ? drag.sourceIndex : -1;
            bool ok = inv.CanPlaceAt(drag.item.id, gx, gy, ignoreIdx);
            Color pc = ok ? Color{ 125, 235, 95, 75 } : Color{ 235, 75, 85, 80 };
            Color pb = ok ? Color{ 140, 250, 110, 220 } : Color{ 245, 85, 95, 220 };
            Rectangle pr{ originX + gx * cellSize, originY + gy * cellSize, def.gridW * cellSize - 2.0f * s, def.gridH * cellSize - 2.0f * s };
            DrawRectangleRec(pr, pc);
            DrawRectangleLinesEx(pr, 2.0f, pb);
        }
    }

    // 3) Itens posicionados na grade
    for (int i = 0; i < static_cast<int>(inv.items.size()); ++i) {
        if (drag.IsActive() && drag.source == sourceTag && drag.sourceIndex == i) {
            continue; // desenhado preso ao cursor
        }
        const auto& item = inv.items[i];
        const ItemDef& def = GetItemDef(item.id);
        Rectangle r{
            originX + item.gx * cellSize,
            originY + item.gy * cellSize,
            def.gridW * cellSize - 2.0f * s,
            def.gridH * cellSize - 2.0f * s
        };
        DrawItemCard(ui, r, item, false, s);

        if (!drag.IsActive() && !drag.contextMenu.open && CheckCollisionPointRec(mouse, r)) {
            DrawRectangleRoundedLinesEx(r, 0.12f, 6, 2.2f, WHITE);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
                if (ctrl && quickTarget) {
                    if (quickTarget->AddItem(item.id, item.quantity)) {
                        inv.RemoveAt(i);
                        audio.PlayUIDrop();
                    } else {
                        audio.PlayUIError();
                    }
                    break;
                } else {
                    drag.source = sourceTag;
                    drag.sourceIndex = i;
                    drag.item = item;
                    drag.grabOffsetX = mouse.x - r.x;
                    drag.grabOffsetY = mouse.y - r.y;
                    audio.PlayUIDragStart();
                }
            } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
                drag.contextMenu.open = true;
                drag.contextMenu.source = sourceTag;
                drag.contextMenu.itemIndex = i;
                drag.contextMenu.pos = mouse;
                audio.PlayUIClick();
                break;
            }
        }
    }
}

static void HandleDropOnGrid(Inventory& target, DragSource targetTag, Inventory* sourceInv,
                             DragState& drag, float originX, float originY, float cellSize,
                             GameAudioDirector& audio, bool& handled) {
    if (handled || !drag.IsActive() || !IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) return;
    Vector2 mouse = GetMousePosition();
    float gridW = target.cols * cellSize;
    float gridH = target.rows * cellSize;
    if (!CheckCollisionPointRec(mouse, Rectangle{ originX, originY, gridW, gridH })) return;

    int gx = static_cast<int>((mouse.x - originX) / cellSize);
    int gy = static_cast<int>((mouse.y - originY) / cellSize);
    handled = true;

    if (drag.source == targetTag) {
        if (target.CanPlaceAt(drag.item.id, gx, gy, drag.sourceIndex)) {
            target.items[drag.sourceIndex].gx = gx;
            target.items[drag.sourceIndex].gy = gy;
            audio.PlayUIDrop();
        } else {
            audio.PlayUIError();
        }
    } else if (sourceInv) {
        if (target.PlaceItemAt(drag.item.id, drag.item.quantity, gx, gy)) {
            sourceInv->RemoveAt(drag.sourceIndex);
            audio.PlayUIDrop();
        } else {
            audio.PlayUIError();
        }
    }
    drag.Clear();
}

static void DrawEquipmentPanel(const UIManager& ui, Rectangle rect, SaveData& save, DragState& drag,
                               Inventory* sourceInv, GameAudioDirector& audio, bool& handled, float s) {
    ui.DrawPanel(rect, Color{ 22, 26, 34, 240 }, Color{ 70, 82, 102, 210 }, 0.04f);
    ui.DrawTextSmooth("EQUIPMENT", rect.x + 14.0f * s, rect.y + 12.0f * s, 16.0f * s, WHITE);

    float pad = 14.0f * s;
    float innerW = rect.width - pad * 2.0f;

    // Slot 1: Grimório
    Rectangle grimSlot{ rect.x + pad, rect.y + 42.0f * s, innerW, 74.0f * s };
    DrawEmptyCell(grimSlot, true, s);
    ui.DrawTextSmooth("GRIMORIO", grimSlot.x + 6.0f * s, grimSlot.y + 4.0f * s, 10.0f * s, Color{ 165, 178, 198, 255 });
    if (save.equippedGrimoireId >= 0) {
        DrawItemCard(ui, grimSlot, ItemInstance{ save.equippedGrimoireId, 1, 0, 0 }, false, s);
    }

    // Slot 2: Runa
    Rectangle runeSlot{ rect.x + pad, rect.y + 126.0f * s, innerW, 74.0f * s };
    DrawEmptyCell(runeSlot, true, s);
    ui.DrawTextSmooth("RUNA", runeSlot.x + 6.0f * s, runeSlot.y + 4.0f * s, 10.0f * s, Color{ 165, 178, 198, 255 });
    if (save.equippedRuneId >= 0) {
        DrawItemCard(ui, runeSlot, ItemInstance{ save.equippedRuneId, 1, 0, 0 }, false, s);
    }

    // Seção POUCH (Bolsa Segura - 4 slots)
    float pouchY = rect.y + 216.0f * s;
    ui.DrawTextSmooth("POUCH (SEGURO)", rect.x + pad, pouchY, 12.0f * s, Color{ 160, 225, 130, 255 });
    float pSize = (innerW - 8.0f * s) * 0.5f;
    int unlockedPouch = save.GetPouchUnlockedSlots();
    for (int i = 0; i < 4; ++i) {
        int col = i % 2;
        int row = i / 2;
        Rectangle ps{ rect.x + pad + col * (pSize + 8.0f * s), pouchY + 20.0f * s + row * (pSize * 0.85f + 8.0f * s), pSize, pSize * 0.85f };
        bool unlocked = (i < unlockedPouch);
        DrawEmptyCell(ps, unlocked, s);
        if (unlocked && save.pouchSlots[i].id >= 0 && save.pouchSlots[i].quantity > 0) {
            DrawItemCard(ui, ps, save.pouchSlots[i], false, s);
        }

        if (!handled && unlocked && drag.IsActive() && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) &&
            CheckCollisionPointRec(GetMousePosition(), ps) && sourceInv) {
            const ItemDef& def = GetItemDef(drag.item.id);
            if (def.gridW == 1 && def.gridH == 1 && save.pouchSlots[i].id < 0) {
                save.pouchSlots[i] = drag.item;
                sourceInv->RemoveAt(drag.sourceIndex);
                save.Save();
                audio.PlayUIEquip();
            } else {
                audio.PlayUIError();
            }
            drag.Clear();
            handled = true;
        }
    }

    // Drop de Grimório / Runa
    if (!handled && drag.IsActive() && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && sourceInv) {
        Vector2 m = GetMousePosition();
        const ItemDef& def = GetItemDef(drag.item.id);
        if (CheckCollisionPointRec(m, grimSlot) && def.category == ItemCategory::Grimoire) {
            save.equippedGrimoireId = def.id;
            save.Save();
            audio.PlayUIEquip();
            drag.Clear();
            handled = true;
        } else if (CheckCollisionPointRec(m, runeSlot) && def.category == ItemCategory::Rune) {
            save.equippedRuneId = def.id;
            save.Save();
            audio.PlayUIEquip();
            drag.Clear();
            handled = true;
        }
    }
}

void DrawRunInventoryUI(const UIManager& ui, GameAudioDirector& audio, DragState& drag,
                        Inventory* vaultGrid, const char* vaultTitle,
                        Inventory& backpack, SaveData& save,
                        bool& closeRequested, float s) {
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const float cell = 54.0f * s;
    const float pad = 14.0f * s;
    const float gridW = 6.0f * cell;
    const float gridH = 6.0f * cell;

    const float panelH = gridH + 106.0f * s;
    const float vaultW = gridW + pad * 2.0f;
    const float bagW = gridW + pad * 2.0f;
    const float eqW = 192.0f * s;
    const float gap = 12.0f * s;

    const float totalW = (vaultGrid ? vaultW + gap : 0.0f) + bagW + gap + eqW;
    const float startX = sw * 0.5f - totalW * 0.5f;
    float curX = startX;
    float topY = sh * 0.5f - panelH * 0.5f;
    const Rectangle uiBounds{ startX, topY, totalW, panelH };

    Inventory* srcInv = nullptr;
    if (drag.source == DragSource::Vault) srcInv = vaultGrid;
    else if (drag.source == DragSource::Backpack) srcInv = &backpack;

    bool handled = false;

    // 1) Painel do COFRE (se aberto)
    if (vaultGrid) {
        Rectangle vp{ curX, topY, vaultW, panelH };
        ui.DrawPanel(vp, Color{ 22, 26, 34, 240 }, GOLD, 0.04f);
        ui.DrawTextSmooth(vaultTitle, vp.x + pad, vp.y + 12.0f * s, 17.0f * s, GOLD);
        ui.DrawTextSmooth(TextFormat("$%d", vaultGrid->GetTotalValueGold()),
                          vp.x + vp.width - ui.MeasureTextSmooth(TextFormat("$%d", vaultGrid->GetTotalValueGold()), 15.0f * s) - pad,
                          vp.y + 14.0f * s, 15.0f * s, Color{ 245, 225, 165, 255 });

        // Faixa verde-limão estilo Rob Run
        DrawRectangleRounded(Rectangle{ vp.x + pad, vp.y + 38.0f * s, 128.0f * s, 22.0f * s }, 0.25f, 4, Color{ 168, 228, 52, 245 });
        ui.DrawTextSmooth(TextFormat("LOOT  %d", static_cast<int>(vaultGrid->items.size())), vp.x + pad + 10.0f * s, vp.y + 42.0f * s, 12.0f * s, Color{ 18, 24, 18, 255 });

        float gx = vp.x + pad;
        float gy = vp.y + 68.0f * s;
        DrawGridCellsAndItems(ui, audio, drag, *vaultGrid, DragSource::Vault, gx, gy, cell, s, &backpack, false, nullptr);
        HandleDropOnGrid(*vaultGrid, DragSource::Vault, srcInv, drag, gx, gy, cell, audio, handled);

        // Botão Pegar Tudo (estilo TAKE ALL do Rob Run)
        if (ui.DrawButton(Rectangle{ vp.x + vp.width - 134.0f * s, vp.y + vp.height - 32.0f * s, 120.0f * s, 24.0f * s },
                          "PEGAR TUDO", 11.5f * s, Color{ 44, 62, 42, 240 }, Color{ 168, 228, 52, 220 })) {
            for (int i = static_cast<int>(vaultGrid->items.size()) - 1; i >= 0; --i) {
                if (backpack.AddItem(vaultGrid->items[i].id, vaultGrid->items[i].quantity)) {
                    vaultGrid->RemoveAt(i);
                }
            }
            audio.PlayUIDrop();
        }
        curX += vaultW + gap;
    }

    // 2) Painel da MOCHILA (BAG)
    Rectangle bp{ curX, topY, bagW, panelH };
    ui.DrawPanel(bp, Color{ 22, 26, 34, 240 }, Color{ 95, 195, 250, 215 }, 0.04f);
    ui.DrawTextSmooth("MOCHILA", bp.x + pad, bp.y + 12.0f * s, 17.0f * s, WHITE);
    const char* bagVal = TextFormat("$%d", backpack.GetTotalValueGold());
    ui.DrawTextSmooth(bagVal, bp.x + bp.width - ui.MeasureTextSmooth(bagVal, 15.0f * s) - pad, bp.y + 14.0f * s, 15.0f * s, Color{ 245, 225, 165, 255 });
    ui.DrawTextSmooth("Arraste itens ou Ctrl+Clique para transferencia rapida", bp.x + pad, bp.y + 42.0f * s, 11.0f * s, Color{ 180, 194, 212, 255 });

    float bgx = bp.x + pad;
    float bgy = bp.y + 68.0f * s;
    DrawGridCellsAndItems(ui, audio, drag, backpack, DragSource::Backpack, bgx, bgy, cell, s, vaultGrid, false, nullptr);
    HandleDropOnGrid(backpack, DragSource::Backpack, srcInv, drag, bgx, bgy, cell, audio, handled);

    if (ui.DrawButton(Rectangle{ bp.x + bp.width - 96.0f * s, bp.y + bp.height - 32.0f * s, 82.0f * s, 24.0f * s },
                      "FECHAR", 11.5f * s, Color{ 62, 36, 44, 240 }, Color{ 225, 100, 110, 220 })) {
        closeRequested = true;
    }
    curX += bagW + gap;

    // 3) Painel EQUIPMENT + POUCH
    DrawEquipmentPanel(ui, Rectangle{ curX, topY, eqW, panelH }, save, drag, srcInv, audio, handled, s);

    // Se soltou fora de toda a UI, descarta o item; se soltou dentro em local inválido, cancela
    if (!handled && drag.IsActive() && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        Vector2 m = GetMousePosition();
        if (!CheckCollisionPointRec(m, uiBounds) && srcInv && drag.sourceIndex >= 0 &&
            drag.sourceIndex < static_cast<int>(srcInv->items.size())) {
            srcInv->RemoveAt(drag.sourceIndex);
            audio.PlayUIClose();
        } else {
            audio.PlayUIError();
        }
        drag.Clear();
    }

    // Modal de opções ao clicar com botão direito em um item
    DrawItemContextMenu(ui, audio, drag, vaultGrid, &backpack, &save, false, s);

    // Desenha o item sendo arrastado preso ao mouse
    if (drag.IsActive()) {
        const ItemDef& def = GetItemDef(drag.item.id);
        Vector2 m = GetMousePosition();
        Rectangle dr{ m.x - drag.grabOffsetX, m.y - drag.grabOffsetY, def.gridW * cell - 2.0f * s, def.gridH * cell - 2.0f * s };
        DrawItemCard(ui, dr, drag.item, true, s);
        if (!CheckCollisionPointRec(m, uiBounds)) {
            DrawRectangleRoundedLinesEx(dr, 0.12f, 6, 2.5f, Color{ 245, 75, 85, 255 });
            ui.DrawTextSmooth("SOLTE PARA DESCARTAR", dr.x, dr.y + dr.height + 4.0f * s, 11.0f * s, Color{ 255, 110, 115, 255 });
        }
    }
}

void DrawHubStashUI(const UIManager& ui, GameAudioDirector& audio, DragState& drag,
                    SaveData& save, bool& closeRequested, float s) {
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const float cell = 54.0f * s;
    const float pad = 14.0f * s;
    const float gridW = 6.0f * cell;
    const float gridH = 8.0f * cell;

    const float panelH = gridH + 106.0f * s;
    const float stashW = gridW + pad * 2.0f;
    const float eqW = 200.0f * s;
    const float gap = 14.0f * s;

    const float totalW = stashW + gap + eqW;
    float startX = sw * 0.5f - totalW * 0.5f;
    float topY = sh * 0.5f - panelH * 0.5f;
    const Rectangle uiBounds{ startX, topY, totalW, panelH };

    bool handled = false;
    Inventory* srcInv = (drag.source == DragSource::Stash) ? &save.stashGrid : nullptr;

    Rectangle sp{ startX, topY, stashW, panelH };
    ui.DrawPanel(sp, Color{ 22, 26, 34, 244 }, GOLD, 0.04f);
    ui.DrawTextSmooth(TextFormat("BAU PERMANENTE  —  Banco: $%d", save.bankGold), sp.x + pad, sp.y + 12.0f * s, 17.0f * s, GOLD);
    ui.DrawTextSmooth("Arraste fora da UI para descartar | Botao direito: Opcoes (Equipar/Vender/Descartar)", sp.x + pad, sp.y + 40.0f * s, 10.5f * s, LIGHTGRAY);

    float gx = sp.x + pad;
    float gy = sp.y + 66.0f * s;
    DrawGridCellsAndItems(ui, audio, drag, save.stashGrid, DragSource::Stash, gx, gy, cell, s, nullptr, true, &save);
    HandleDropOnGrid(save.stashGrid, DragSource::Stash, srcInv, drag, gx, gy, cell, audio, handled);

    if (ui.DrawButton(Rectangle{ sp.x + sp.width - 96.0f * s, sp.y + sp.height - 32.0f * s, 82.0f * s, 24.0f * s },
                      "FECHAR", 11.5f * s, Color{ 62, 36, 44, 240 }, Color{ 225, 100, 110, 220 })) {
        closeRequested = true;
    }

    DrawEquipmentPanel(ui, Rectangle{ startX + stashW + gap, topY, eqW, panelH }, save, drag, srcInv, audio, handled, s);

    if (!handled && drag.IsActive() && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        Vector2 m = GetMousePosition();
        if (!CheckCollisionPointRec(m, uiBounds) && srcInv && drag.sourceIndex >= 0 &&
            drag.sourceIndex < static_cast<int>(srcInv->items.size())) {
            int droppedId = srcInv->items[drag.sourceIndex].id;
            srcInv->RemoveAt(drag.sourceIndex);
            UnequipIfMissingFromStash(save, droppedId);
            save.Save();
            audio.PlayUIClose();
        } else {
            audio.PlayUIError();
        }
        drag.Clear();
    }

    // Modal de opções ao clicar com botão direito em um item do Baú
    DrawItemContextMenu(ui, audio, drag, nullptr, nullptr, &save, true, s);

    if (drag.IsActive()) {
        const ItemDef& def = GetItemDef(drag.item.id);
        Vector2 m = GetMousePosition();
        Rectangle dr{ m.x - drag.grabOffsetX, m.y - drag.grabOffsetY, def.gridW * cell - 2.0f * s, def.gridH * cell - 2.0f * s };
        DrawItemCard(ui, dr, drag.item, true, s);
        if (!CheckCollisionPointRec(m, uiBounds)) {
            DrawRectangleRoundedLinesEx(dr, 0.12f, 6, 2.5f, Color{ 245, 75, 85, 255 });
            ui.DrawTextSmooth("SOLTE PARA DESCARTAR", dr.x, dr.y + dr.height + 4.0f * s, 11.0f * s, Color{ 255, 110, 115, 255 });
        }
    }
}
