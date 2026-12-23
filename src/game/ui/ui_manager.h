#pragma once

#include "../audio/game_audio.h"
#include "../data/inventory.h"
#include "../net/net.h"
#include "../systems/extraction_state.h"
#include "../systems/player.h"
#include "../world/world.h"
#include "engine/servers/asset_manager.h"
#include "raylib.h"

#include <cstdint>
#include <unordered_map>

class UIManager {
public:
    void Init(engine::AssetManager& assets);
    void Shutdown();
    void SetAudioDirector(GameAudioDirector* audio) { sound_ = audio; }

    Font GetFont() const { return font_; }
    void DrawTextSmooth(const char* text, float x, float y, float size, Color color) const;
    float MeasureTextSmooth(const char* text, float size) const;

    void DrawPanel(Rectangle rect, Color bg, Color border, float roundness = 0.14f) const;
    bool DrawButton(Rectangle rect, const char* label, float fontSize, Color bg, Color border, Color textColor = WHITE) const;
    void DrawSmoothBar(float x, float y, float width, float height, float value, float maxValue, Color fillColor, const char* label) const;
    void DrawProgressBar(float x, float y, float width, float height, float ratio, Color fillColor, const char* label) const;
    void DrawKeyPill(float x, float y, const char* key, const char* label) const;
    void DrawAbilityCard(float x, float y, float width, float height, const char* key, const char* name, float cd, float maxCd) const;
    void DrawItemIcon(Rectangle rect, int itemId) const;
    static float GetUIScale(int screenHeight);

    void DrawMapWidget(Rectangle rect, const World& world, const Player& player, const ExtractionState& game,
                       const std::unordered_map<uint32_t, RemotePlayer>* remotePlayers, bool isHub, bool expanded,
                       uint32_t localPartyId = 0) const;

private:
    engine::AssetManager* assets_ = nullptr;
    Font font_{};
    engine::FontHandle fontHandle_{};
    GameAudioDirector* sound_ = nullptr;
    mutable uint64_t lastHoveredBtnId_ = 0;
    engine::TextureHandle iconGrimoire_{};
    engine::TextureHandle iconRune_{};
    engine::TextureHandle iconPotion_{};
    engine::TextureHandle iconRelic_{};
    engine::TextureHandle iconGem_{};
    engine::TextureHandle iconGold_{};
};
