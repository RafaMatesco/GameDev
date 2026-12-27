#include "ui_font.h"

#include <vector>

namespace grimor {

void UiFont::Init(const std::filesystem::path &assetsRoot) {
  Shutdown();

  const std::filesystem::path candidates[] = {
      assetsRoot / "fonts" / "ui_font.ttf",
      "C:/Windows/Fonts/segoeui.ttf",
      "C:/Windows/Fonts/arial.ttf",
  };

  // Latin-1 + PT-BR completo (ASCII 32..126 + 160..255 + travessao 0x2014)
  std::vector<int> codepoints;
  for (int cp = 32; cp <= 126; ++cp)
    codepoints.push_back(cp);
  for (int cp = 160; cp <= 255; ++cp)
    codepoints.push_back(cp);
  codepoints.push_back(0x2014); // em-dash —
  codepoints.push_back(0x2022); // bullet •

  for (const auto &p : candidates) {
    if (!std::filesystem::exists(p))
      continue;
    font_ = LoadFontEx(p.string().c_str(), 32, codepoints.data(),
                       static_cast<int>(codepoints.size()));
    if (font_.texture.id != 0) {
      SetTextureFilter(font_.texture, TEXTURE_FILTER_BILINEAR);
      loaded_ = true;
      return;
    }
  }
}

void UiFont::Shutdown() {
  if (loaded_) {
    UnloadFont(font_);
    font_ = {};
    loaded_ = false;
  }
}

void UiFont::Draw(const char *text, float x, float y, float fontSize,
                  Color color) const {
  if (!text || !text[0])
    return;
  if (loaded_) {
    DrawTextEx(font_, text, {x, y}, fontSize, 1.0f, color);
  } else {
    DrawText(text, static_cast<int>(x), static_cast<int>(y),
             static_cast<int>(fontSize), color);
  }
}

float UiFont::Measure(const char *text, float fontSize) const {
  if (!text || !text[0])
    return 0.0f;
  if (loaded_) {
    return MeasureTextEx(font_, text, fontSize, 1.0f).x;
  }
  return static_cast<float>(MeasureText(text, static_cast<int>(fontSize)));
}

} // namespace grimor
