#pragma once

#include <string>
#include <vector>
#include <array>
#include <rime_levers_api.h>
#include <WeaselUI.h>

struct ColorSchemeInfo {
  std::string color_scheme_id;
  std::string name;
  std::string author;
};

struct BackgroundFraming {
  double x = 0.5, y = 0.5, zoom = 1.0;
};
struct BackgroundProfile {
  std::wstring image, source;
  BackgroundFraming framing;
  int opacity = 255, mode = 0;
  int skin_width = 0, skin_height = 0;
  int skin_layout = 0;
  int skin_left = 0, skin_top = 0, skin_right = 0, skin_bottom = 0;
  int skin_preedit_top = 0, skin_preedit_bottom = 0;
  int skin_preedit_left = 0, skin_preedit_right = 0;
  int skin_candidate_top = 0, skin_candidate_bottom = 0;
  int skin_candidate_left = 0, skin_candidate_right = 0;
  bool fixed = false;
  bool preedit_background = true;
  bool image_dirty = false, source_dirty = false;
};

class UIStyleSettings {
 public:
  UIStyleSettings();
  ~UIStyleSettings();
  UIStyleSettings(const UIStyleSettings&) = delete;
  UIStyleSettings& operator=(const UIStyleSettings&) = delete;

  bool GetPresetColorSchemes(std::vector<ColorSchemeInfo>* result);
  std::string GetColorSchemePreview(const std::string& color_scheme_id);
  std::string GetActiveColorScheme();
  bool SelectColorScheme(const std::string& color_scheme_id);
  void ReadStyle(weasel::UI& ui);
  bool SetBackground(const std::string& path, int opacity,
                     const std::string& mode, bool horizontal);
  bool SetAppearance(const weasel::UIStyle& style);
  std::array<BackgroundProfile, 4> ReadBackgrounds(
      const weasel::UIStyle& fallback, std::array<int, 2>& active_modes);
  bool SetBackgrounds(const std::array<BackgroundProfile, 4>& profiles,
                      const std::array<int, 2>& active_modes);

  RimeCustomSettings* settings() { return settings_; }

 private:
  RimeLeversApi* api_;
  RimeCustomSettings* settings_;
};
