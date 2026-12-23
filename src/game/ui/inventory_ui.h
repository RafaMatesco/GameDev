#pragma once

#include "../audio/game_audio.h"
#include "../data/inventory.h"
#include "../data/save.h"
#include "raylib.h"
#include "ui_manager.h"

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

void DrawRunInventoryUI(const UIManager& ui, GameAudioDirector& audio, DragState& drag,
                        Inventory* vaultGrid, const char* vaultTitle,
                        Inventory& backpack, SaveData& save,
                        bool& closeRequested, float s);

void DrawHubStashUI(const UIManager& ui, GameAudioDirector& audio, DragState& drag,
                    SaveData& save, bool& closeRequested, float s);
