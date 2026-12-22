#pragma once

#include "raylib.h"
#include "audio.h"
#include "inventory.h"
#include "save.h"
#include "ui.h"

enum class DragSource {
    None,
    Vault,
    Backpack,
    Stash
};

struct ItemContextMenu {
    bool open = false;
    DragSource source = DragSource::None;
    int itemIndex = -1;
    Vector2 pos{};

    void Clear() {
        open = false;
        source = DragSource::None;
        itemIndex = -1;
    }
};

struct DragState {
    DragSource source = DragSource::None;
    int sourceIndex = -1;
    ItemInstance item{};
    float grabOffsetX = 0.0f;
    float grabOffsetY = 0.0f;
    ItemContextMenu contextMenu{};

    bool IsActive() const { return source != DragSource::None; }
    void Clear() {
        source = DragSource::None;
        sourceIndex = -1;
        item = ItemInstance{};
    }
};

// Desenha a interface completa estilo Rob Run (Cofre <-> Mochila + Equipamento/Pouch)
void DrawRunInventoryUI(const UIManager& ui, SoundSystem& audio, DragState& drag,
                        Inventory* vaultGrid, const char* vaultTitle,
                        Inventory& backpack, SaveData& save,
                        bool& closeRequested, float s);

// Desenha a interface do Baú Permanente no Hub (Baú <-> Equipamento/Pouch + Venda)
void DrawHubStashUI(const UIManager& ui, SoundSystem& audio, DragState& drag,
                    SaveData& save, bool& closeRequested, float s);
