#pragma once

#include "raylib.h"

#include <filesystem>
#include <string>

namespace grimor {

class UiFont {
public:
  void Init(const std::filesystem::path &assetsRoot);
  void Shutdown();

  void Draw(const char *text, float x, float y, float fontSize,
            Color color) const;
  void Draw(const std::string &text, float x, float y, float fontSize,
            Color color) const {
    Draw(text.c_str(), x, y, fontSize, color);
  }
  float Measure(const char *text, float fontSize) const;
  float Measure(const std::string &text, float fontSize) const {
    return Measure(text.c_str(), fontSize);
  }

  bool HasCustomFont() const { return loaded_; }

private:
  Font font_{};
  bool loaded_ = false;
};

} // namespace grimor
