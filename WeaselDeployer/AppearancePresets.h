#pragma once

#include "UIStyleSettings.h"
#include <array>
#include <string>
#include <vector>

struct AppearancePreset {
  std::wstring id, name;
  weasel::UIStyle style;
  std::array<BackgroundProfile, 4> backgrounds;
  std::array<int, 2> active_modes{0, 0};
  int direction = 0;
};

class AppearancePresetStore {
 public:
  static std::vector<AppearancePreset> List();
  static bool Load(const std::wstring& id, AppearancePreset& preset);
  static bool Save(AppearancePreset& preset);
  static bool Remove(const std::wstring& id);
};
