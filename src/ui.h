#pragma once

#include "raylib.h"
#include "audio.h"
#include "game.h"
#include "inventory.h"
#include "net.h"
#include "player.h"
#include "world.h"

class UIManager {
public:
    void Init();
    void Shutdown();
    void SetSoundSystem(SoundSystem* sound) { sound_ = sound; }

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

    // Desenha minimapa ou mapa expandido ([M]) focado no jogador sem travar controles.
    void DrawMapWidget(Rectangle rect, const World& world, const Player& player, const ExtractionState& game,
                       const std::unordered_map<uint32_t, RemotePlayer>* remotePlayers, bool isHub, bool expanded,
                       uint32_t localPartyId = 0) const;

private:
    Font font_{};
    SoundSystem* sound_ = nullptr;
    bool customFontLoaded_ = false;
    mutable uint64_t lastHoveredBtnId_ = 0;
    Texture2D iconGrimoire_{};
    Texture2D iconRune_{};
    Texture2D iconPotion_{};
    Texture2D iconRelic_{};
    Texture2D iconGem_{};
    Texture2D iconGold_{};
};
