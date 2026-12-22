#include "ui.h"
#include "raymath.h"

#include <cmath>
#include <string>

static Texture2D LoadIconTex(const char* relPath) {
    if (FileExists(relPath)) return LoadTexture(relPath);
    std::string p2 = std::string("../../") + relPath;
    if (FileExists(p2.c_str())) return LoadTexture(p2.c_str());
    const char* appDir = GetApplicationDirectory();
    if (appDir && appDir[0] != '\0') {
        std::string inApp = std::string(appDir) + relPath;
        if (FileExists(inApp.c_str())) return LoadTexture(inApp.c_str());
        std::string appP2 = std::string(appDir) + "../../" + relPath;
        if (FileExists(appP2.c_str())) return LoadTexture(appP2.c_str());
    }
    return Texture2D{};
}

void UIManager::Init() {
    const char* candidatePaths[] = {
        // Windows
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "C:\\Windows\\Fonts\\arial.ttf",
        "C:\\Windows\\Fonts\\calibri.ttf",
        // Linux
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
    };

    for (const char* path : candidatePaths) {
        if (FileExists(path)) {
            font_ = LoadFontEx(path, 48, nullptr, 250);
            if (font_.texture.id > 0) {
                GenTextureMipmaps(&font_.texture);
                SetTextureFilter(font_.texture, TEXTURE_FILTER_TRILINEAR);
                customFontLoaded_ = true;
                break;
            }
        }
    }

    if (!customFontLoaded_) {
        font_ = GetFontDefault();
    }

    iconGrimoire_ = LoadIconTex("assets/icons/grimoire.png");
    iconRune_     = LoadIconTex("assets/icons/rune.png");
    iconPotion_   = LoadIconTex("assets/icons/potion.png");
    iconRelic_    = LoadIconTex("assets/icons/relic.png");
    iconGem_      = LoadIconTex("assets/icons/gem.png");
    iconGold_     = LoadIconTex("assets/icons/gold.png");
}

void UIManager::Shutdown() {
    auto unloadTex = [](Texture2D& t) { if (t.id > 0) { UnloadTexture(t); t.id = 0; } };
    unloadTex(iconGrimoire_);
    unloadTex(iconRune_);
    unloadTex(iconPotion_);
    unloadTex(iconRelic_);
    unloadTex(iconGem_);
    unloadTex(iconGold_);
    if (customFontLoaded_) {
        UnloadFont(font_);
        customFontLoaded_ = false;
    }
}

void UIManager::DrawTextSmooth(const char* text, float x, float y, float size, Color color) const {
    float spacing = size * 0.04f;
    DrawTextEx(font_, text, Vector2{ x, y }, size, spacing, color);
}

float UIManager::MeasureTextSmooth(const char* text, float size) const {
    float spacing = size * 0.04f;
    return MeasureTextEx(font_, text, size, spacing).x;
}

float UIManager::GetUIScale(int screenHeight) {
    float s = static_cast<float>(screenHeight) / 720.0f;
    if (s < 0.85f) s = 0.85f;
    if (s > 1.75f) s = 1.75f;
    return s;
}

void UIManager::DrawPanel(Rectangle rect, Color bg, Color border, float roundness) const {
    DrawRectangleRounded(rect, roundness, 8, bg);
    DrawRectangleRoundedLinesEx(rect, roundness, 8, 1.5f, border);
}

static uint64_t HashButtonId(Rectangle rect, const char* label) {
    uint64_t h = 14695981039346656037ULL;
    auto mix = [&](uint64_t v) {
        h ^= v;
        h *= 1099511628211ULL;
    };
    mix(static_cast<uint64_t>(static_cast<int>(rect.x)));
    mix(static_cast<uint64_t>(static_cast<int>(rect.y)));
    mix(static_cast<uint64_t>(static_cast<int>(rect.width)));
    mix(static_cast<uint64_t>(static_cast<int>(rect.height)));
    if (label) {
        for (const unsigned char* p = reinterpret_cast<const unsigned char*>(label); *p; ++p) {
            mix(*p);
        }
    }
    return (h == 0) ? 1ULL : h;
}

bool UIManager::DrawButton(Rectangle rect, const char* label, float fontSize, Color bg, Color border, Color textColor) const {
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, rect);
    const uint64_t btnId = HashButtonId(rect, label);
    if (hovered) {
        if (lastHoveredBtnId_ != btnId) {
            lastHoveredBtnId_ = btnId;
            if (sound_) sound_->PlayUIHover();
        }
    } else if (lastHoveredBtnId_ == btnId) {
        lastHoveredBtnId_ = 0;
    }

    Color fill = hovered
        ? Color{ static_cast<unsigned char>(bg.r < 225 ? bg.r + 24 : 255),
                 static_cast<unsigned char>(bg.g < 225 ? bg.g + 24 : 255),
                 static_cast<unsigned char>(bg.b < 225 ? bg.b + 24 : 255),
                 bg.a }
        : bg;
    DrawRectangleRounded(rect, 0.22f, 8, fill);
    DrawRectangleRoundedLinesEx(rect, 0.22f, 8, hovered ? 2.0f : 1.3f, hovered ? GOLD : border);

    float tw = MeasureTextSmooth(label, fontSize);
    DrawTextSmooth(label, rect.x + (rect.width - tw) * 0.5f, rect.y + (rect.height - fontSize) * 0.5f, fontSize, textColor);
    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (sound_) sound_->PlayUIClick();
        return true;
    }
    return false;
}

void UIManager::DrawItemIcon(Rectangle rect, int itemId) const {
    const ItemDef& def = GetItemDef(itemId);
    Color rc = GetRarityColor(def.rarity);

    const Texture2D* tex = nullptr;
    switch (def.category) {
        case ItemCategory::Grimoire:   tex = &iconGrimoire_; break;
        case ItemCategory::Rune:       tex = &iconRune_; break;
        case ItemCategory::Consumable: tex = &iconPotion_; break;
        case ItemCategory::Relic:      tex = &iconRelic_; break;
        case ItemCategory::Material:   tex = (def.valueGold >= 120) ? &iconGold_ : &iconGem_; break;
    }
    if (tex && tex->id > 0) {
        float side = ((rect.width < rect.height) ? rect.width : rect.height) * 0.56f;
        Rectangle src{ 0.0f, 0.0f, static_cast<float>(tex->width), static_cast<float>(tex->height) };
        Rectangle dst{ rect.x + (rect.width - side) * 0.5f, rect.y + (rect.height - side) * 0.44f, side, side };
        DrawTexturePro(*tex, src, dst, Vector2{ 0, 0 }, 0.0f, rc);
        return;
    }

    float cx = rect.x + rect.width * 0.5f;
    float cy = rect.y + rect.height * 0.48f;
    float r = ((rect.width < rect.height) ? rect.width : rect.height) * 0.26f;

    switch (def.category) {
        case ItemCategory::Material:
            DrawPoly(Vector2{ cx, cy }, 6, r, 30.0f, Color{ rc.r, rc.g, rc.b, 220 });
            DrawPolyLines(Vector2{ cx, cy }, 6, r, 30.0f, WHITE);
            break;
        case ItemCategory::Relic:
            DrawPoly(Vector2{ cx, cy }, 4, r * 1.05f, 0.0f, Color{ rc.r, rc.g, rc.b, 235 });
            DrawCircleV(Vector2{ cx, cy }, r * 0.35f, Color{ 255, 250, 220, 220 });
            break;
        case ItemCategory::Consumable: {
            Color liquid = (itemId == 8) ? Color{ 235, 72, 78, 240 } : Color{ 68, 155, 245, 240 };
            DrawRectangleRounded(Rectangle{ cx - r * 0.3f, cy - r * 1.05f, r * 0.6f, r * 0.5f }, 0.3f, 4, Color{ 225, 232, 240, 240 });
            DrawCircleV(Vector2{ cx, cy + r * 0.15f }, r * 0.78f, liquid);
            DrawCircleLinesV(Vector2{ cx, cy + r * 0.15f }, r * 0.78f, WHITE);
            break;
        }
        case ItemCategory::Rune:
            DrawCircleLinesV(Vector2{ cx, cy }, r * 0.92f, rc);
            DrawPoly(Vector2{ cx, cy }, 3, r * 0.62f, -90.0f, Color{ rc.r, rc.g, rc.b, 235 });
            break;
        case ItemCategory::Grimoire:
            DrawRectangleRounded(Rectangle{ cx - r * 0.85f, cy - r * 0.95f, r * 1.7f, r * 1.9f }, 0.16f, 4, Color{ rc.r, rc.g, rc.b, 235 });
            DrawRectangle(static_cast<int>(cx - r * 0.85f), static_cast<int>(cy - r * 0.95f), static_cast<int>(r * 0.35f), static_cast<int>(r * 1.9f), Color{ 40, 32, 52, 240 });
            DrawCircleV(Vector2{ cx + r * 0.15f, cy }, r * 0.35f, GOLD);
            break;
    }
}

void UIManager::DrawSmoothBar(float x, float y, float width, float height, float value, float maxValue, Color fillColor, const char* label) const {
    const float s = GetUIScale(GetScreenHeight());
    float ratio = (maxValue > 0.0f) ? (value / maxValue) : 0.0f;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    Rectangle bg{ x, y, width, height };
    DrawRectangleRounded(bg, 0.45f, 8, Color{ 18, 22, 32, 205 });
    if (ratio > 0.01f) {
        Rectangle fill{ x + 2.0f, y + 2.0f, (width - 4.0f) * ratio, height - 4.0f };
        DrawRectangleRounded(fill, 0.45f, 8, fillColor);
    }
    DrawRectangleRoundedLinesEx(bg, 0.45f, 8, 1.2f, Color{ 255, 255, 255, 110 });

    const float fontSize = 14.0f * s;
    const char* txt = TextFormat("%s  %.0f / %.0f", label, value, maxValue);
    DrawTextSmooth(txt, x + 10.0f * s, y + (height - fontSize) * 0.5f, fontSize, WHITE);
}

void UIManager::DrawProgressBar(float x, float y, float width, float height, float ratio, Color fillColor, const char* label) const {
    const float s = GetUIScale(GetScreenHeight());
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    const float fontSize = 16.0f * s;
    float tw = MeasureTextSmooth(label, fontSize);
    DrawTextSmooth(label, x + (width - tw) * 0.5f, y - fontSize - 8.0f * s, fontSize, WHITE);

    Rectangle bg{ x, y, width, height };
    DrawRectangleRounded(bg, 0.45f, 8, Color{ 18, 24, 34, 215 });
    if (ratio > 0.01f) {
        Rectangle fill{ x + 2.0f, y + 2.0f, (width - 4.0f) * ratio, height - 4.0f };
        DrawRectangleRounded(fill, 0.45f, 8, fillColor);
    }
    DrawRectangleRoundedLinesEx(bg, 0.45f, 8, 1.2f, Color{ 255, 255, 255, 150 });
}

void UIManager::DrawKeyPill(float x, float y, const char* key, const char* label) const {
    const float s = GetUIScale(GetScreenHeight());
    const float keyFont = 13.0f * s;
    const float lblFont = 14.0f * s;
    const float pillH = 28.0f * s;
    const float pad = 4.0f * s;
    float kw = MeasureTextSmooth(key, keyFont) + 14.0f * s;
    float lw = MeasureTextSmooth(label, lblFont);
    float totalW = kw + lw + 18.0f * s;

    DrawRectangleRounded(Rectangle{ x, y, totalW, pillH }, 0.35f, 6, Color{ 18, 24, 34, 195 });
    DrawRectangleRounded(Rectangle{ x + pad, y + pad, kw, pillH - pad * 2.0f }, 0.3f, 6, Color{ 52, 68, 92, 240 });
    DrawTextSmooth(key, x + pad + 7.0f * s, y + (pillH - keyFont) * 0.5f, keyFont, GOLD);
    DrawTextSmooth(label, x + kw + 10.0f * s, y + (pillH - lblFont) * 0.5f, lblFont, Color{ 228, 235, 245, 255 });
}

void UIManager::DrawAbilityCard(float x, float y, float width, float height, const char* key, const char* name, float cd, float maxCd) const {
    const float s = GetUIScale(GetScreenHeight());
    const bool ready = (cd <= 0.0f);
    Color bg = ready ? Color{ 22, 30, 44, 222 } : Color{ 38, 26, 30, 218 };
    Color border = ready ? Color{ 100, 200, 255, 210 } : Color{ 165, 100, 105, 175 };

    Rectangle rect{ x, y, width, height };
    DrawPanel(rect, bg, border, 0.22f);

    if (!ready && maxCd > 0.0f) {
        float ratio = cd / maxCd;
        if (ratio > 1.0f) ratio = 1.0f;
        DrawRectangleRounded(Rectangle{ x + 2.0f, y + height - 6.0f * s, (width - 4.0f) * ratio, 4.0f * s }, 0.5f, 4, Color{ 255, 130, 95, 220 });
    }

    const float keyFont = 15.0f * s;
    const float nameFont = 12.5f * s;
    const float cdFont = 13.0f * s;
    DrawTextSmooth(key, x + 10.0f * s, y + 7.0f * s, keyFont, ready ? GOLD : Color{ 195, 195, 200, 255 });
    DrawTextSmooth(name, x + 10.0f * s, y + 28.0f * s, nameFont, Color{ 230, 236, 244, 255 });

    if (!ready) {
        const char* cdTxt = TextFormat("%.1fs", cd);
        float cw = MeasureTextSmooth(cdTxt, cdFont);
        DrawTextSmooth(cdTxt, x + width - cw - 10.0f * s, y + 8.0f * s, cdFont, Color{ 255, 175, 135, 255 });
    }
}

void UIManager::DrawMapWidget(Rectangle rect, const World& world, const Player& player, const ExtractionState& game,
                              const std::unordered_map<uint32_t, RemotePlayer>* remotePlayers, bool isHub, bool expanded,
                              uint32_t localPartyId) const {
    const float s = GetUIScale(GetScreenHeight());
    Color bg = expanded ? Color{ 14, 20, 30, 215 } : Color{ 16, 22, 34, 195 };
    Color border = expanded ? Color{ 110, 205, 255, 230 } : Color{ 255, 255, 255, 130 };
    DrawPanel(rect, bg, border, expanded ? 0.06f : 0.14f);

    if (expanded) {
        const char* title = isHub ? "MAPA DO ESCONDERIJO  [M] fechar" : "MAPA DAS ILHAS  [M] fechar";
        DrawTextSmooth(title, rect.x + 18.0f * s, rect.y + 12.0f * s, 18.0f * s, Color{ 225, 238, 252, 255 });
    }

    const float pad = expanded ? 36.0f * s : 8.0f * s;
    const float cx = rect.x + rect.width * 0.5f;
    const float cy = rect.y + (expanded ? (rect.height * 0.5f + 12.0f * s) : (rect.height * 0.5f));
    const float scale = (expanded ? 5.2f : 2.35f) * s; // pixels por metro no mundo

    BeginScissorMode(static_cast<int>(rect.x + 4), static_cast<int>(rect.y + 4),
                     static_cast<int>(rect.width - 8), static_cast<int>(rect.height - 8));

    auto toMap = [&](const Vector3& wp) -> Vector2 {
        return Vector2{
            cx + (wp.x - player.position.x) * scale,
            cy + (wp.z - player.position.z) * scale
        };
    };

    // Blocos / Ilhas
    for (const auto& b : world.blocks) {
        Vector2 p = toMap(b.center);
        float w = b.size.x * scale;
        float h = b.size.z * scale;
        Color c = Color{ 95, 118, 142, 180 };
        if (b.kind == BlockKind::Floor) c = Color{ 165, 188, 200, 140 };
        else if (b.kind == BlockKind::Platform) c = Color{ 120, 175, 145, 165 };
        else if (b.kind == BlockKind::Portal) c = Color{ 70, 218, 245, 230 };
        else if (b.kind == BlockKind::Vault) c = Color{ 235, 182, 65, 210 };
        DrawRectangleRec(Rectangle{ p.x - w * 0.5f, p.y - h * 0.5f, w, h }, c);
    }

    if (!isHub) {
        // Cofres
        for (const auto& v : game.vaults) {
            Vector2 p = toMap(v.position);
            Color vc = v.opened ? Color{ 120, 125, 132, 210 } : (v.isMain ? GOLD : Color{ 245, 195, 78, 255 });
            DrawCircleV(p, expanded ? (v.isMain ? 7.0f : 5.0f) : (v.isMain ? 4.5f : 3.2f), vc);
        }
        // Inimigos
        for (const auto& e : game.enemies) {
            if (!e.alive) continue;
            Vector2 p = toMap(e.position);
            Color ec = (e.kind == EnemyKind::Brute) ? Color{ 195, 85, 225, 255 }
                     : (e.kind == EnemyKind::Scout) ? Color{ 255, 165, 55, 255 }
                     : Color{ 240, 72, 78, 255 };
            DrawCircleV(p, expanded ? 4.5f : 2.8f, ec);
        }
    }

    // Jogadores remotos (azul = aliado do grupo, vermelho = rival)
    if (remotePlayers) {
        for (const auto& [id, rp] : *remotePlayers) {
            if (rp.isHub != isHub) continue;
            Vector2 p = toMap(rp.position);
            bool ally = (localPartyId != 0 && rp.partyId == localPartyId);
            Color rc = ally ? Color{ 85, 190, 255, 255 } : Color{ 255, 95, 95, 255 };
            DrawCircleV(p, expanded ? 5.5f : 3.5f, rc);
        }
    }

    // Jogador local sempre no centro com seta direcional
    Vector2 fwd{ std::sin(player.yaw), -std::cos(player.yaw) };
    Vector2 side{ -fwd.y, fwd.x };
    float sz = expanded ? 9.0f : 6.5f;
    Vector2 tip{ cx + fwd.x * sz, cy + fwd.y * sz };
    Vector2 left{ cx - fwd.x * (sz * 0.65f) + side.x * (sz * 0.55f), cy - fwd.y * (sz * 0.65f) + side.y * (sz * 0.55f) };
    Vector2 right{ cx - fwd.x * (sz * 0.65f) - side.x * (sz * 0.55f), cy - fwd.y * (sz * 0.65f) - side.y * (sz * 0.55f) };
    DrawTriangle(tip, left, right, WHITE);
    DrawTriangleLines(tip, left, right, DARKBLUE);

    EndScissorMode();

    (void)pad;
}
