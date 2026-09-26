#include "stdafx.h"
#include <WeaselUtility.h>
#include "UIStyleSettings.h"
#include <algorithm>
#include <filesystem>

void LoadWeaselStyleForPreview(RimeConfig*, weasel::UI*);

void UIStyleSettings::ReadStyle(weasel::UI& ui) {
  RimeConfig config = {};
  if (api_->settings_get_config(settings_, &config)) {
    LoadWeaselStyleForPreview(&config, &ui);
    // settings_get_config borrows the settings-owned Config; do not close it.
  }
}

bool UIStyleSettings::SetBackground(const std::string& path, int opacity,
                                   const std::string& mode, bool horizontal) {
  const bool saved = api_->customize_string(settings_, "style/background_image", path.c_str()) &&
         api_->customize_int(settings_, "style/background_image_opacity", opacity) &&
         api_->customize_string(settings_, "style/background_image_mode", mode.c_str()) &&
         api_->customize_bool(settings_, "style/horizontal", horizontal);
  // Keep repeated previews in the same settings session in sync with staged edits.
  RimeConfig config = {};
  if (saved && api_->settings_get_config(settings_, &config)) {
    auto* rime = rime_get_api();
    rime->config_set_string(&config, "style/background_image", path.c_str());
    rime->config_set_int(&config, "style/background_image_opacity", opacity);
    rime->config_set_string(&config, "style/background_image_mode", mode.c_str());
    rime->config_set_bool(&config, "style/horizontal", horizontal);
  }
  return saved;
}

UIStyleSettings::UIStyleSettings() {
  api_ = (RimeLeversApi*)rime_get_api()->find_module("levers")->get_api();
  settings_ = api_->custom_settings_init("weasel", "Weasel::UIStyleSettings");
}

std::array<BackgroundProfile, 4> UIStyleSettings::ReadBackgrounds(
    const weasel::UIStyle& fallback, std::array<int, 2>& active_modes) {
  std::array<BackgroundProfile, 4> profiles;
  RimeConfig config = {}; api_->settings_get_config(settings_, &config);
  auto* rime = rime_get_api();
  auto resolve = [&](const char* value) -> std::wstring {
    if (!value || !*value) return {};
    std::filesystem::path p(u8tow(value));
    if (p.is_absolute()) return p.wstring();
    auto user = WeaselUserDataPath() / p;
    std::error_code error;
    return std::filesystem::exists(user, error) ? user.wstring() :
        (std::filesystem::path(u8tow(rime->get_shared_data_dir())) / p).wstring();
  };
  auto read = [&](const std::string& base, BackgroundProfile p) {
    if (const auto value = rime->config_get_cstring(&config, (base + "path").c_str())) p.image = resolve(value);
    p.source = p.image;
    if (const auto value = rime->config_get_cstring(&config, (base + "source").c_str())) p.source = resolve(value);
    auto number = [&](const char* key, int fallback_value) {
      int value = fallback_value; rime->config_get_int(&config, (base + key).c_str(), &value); return value;
    };
    p.opacity = std::clamp(number("opacity", p.opacity), 0, 255);
    p.mode = std::clamp(number("mode", p.mode), 0, 4);
    p.fixed = number("fixed", 0) == 1;
    Bool preedit_background = True;
    rime->config_get_bool(&config, (base + "preedit_background").c_str(), &preedit_background);
    p.preedit_background = preedit_background != False;
    p.framing.x = std::clamp(number("center_x", 5000), 0, 10000) / 10000.0;
    p.framing.y = std::clamp(number("center_y", 5000), 0, 10000) / 10000.0;
    p.framing.zoom = std::clamp(number("zoom", 1000), 1000, 5000) / 1000.0;
    p.skin_width = (std::max)(0, number("skin_width", 0));
    p.skin_layout = std::clamp(number("skin_layout", 0), 0, 1);
    p.skin_height = (std::max)(0, number("skin_height", 0));
    p.skin_left = (std::max)(0, number("skin_left", 0));
    p.skin_top = (std::max)(0, number("skin_top", 0));
    p.skin_right = (std::max)(0, number("skin_right", 0));
    p.skin_bottom = (std::max)(0, number("skin_bottom", 0));
    p.skin_preedit_top = (std::max)(0, number("skin_preedit_top", 0));
    p.skin_preedit_bottom = (std::max)(0, number("skin_preedit_bottom", 0));
    p.skin_preedit_left = (std::max)(0, number("skin_preedit_left", 0));
    p.skin_preedit_right = (std::max)(0, number("skin_preedit_right", 0));
    p.skin_candidate_top = (std::max)(0, number("skin_candidate_top", 0));
    p.skin_candidate_bottom = (std::max)(0, number("skin_candidate_bottom", 0));
    p.skin_candidate_left = (std::max)(0, number("skin_candidate_left", 0));
    p.skin_candidate_right = (std::max)(0, number("skin_candidate_right", 0));
    return p;
  };
  for (int i = 0; i < 2; ++i) {
    BackgroundProfile legacy;
    legacy.image = legacy.source = fallback.background_image;
    legacy.opacity = fallback.background_image_opacity;
    legacy.mode = fallback.background_image_mode;
    const std::string direction = i ? "style/background_horizontal" : "style/background_vertical";
    legacy = read(direction + "/", legacy);
    active_modes[i] = legacy.mode == weasel::UIStyle::IMAGE_SKIN ? 1 : 0;
    for (int mode = 0; mode < 2; ++mode) {
      BackgroundProfile initial;
      initial.opacity = legacy.opacity;
      initial.preedit_background = legacy.preedit_background;
      initial.mode = mode ? weasel::UIStyle::IMAGE_SKIN : weasel::UIStyle::IMAGE_FILL;
      const std::string base = direction + (mode ? "_skin/" : "_image/");
      profiles[i * 2 + mode] = rime->config_get_cstring(&config, (base + "path").c_str())
          ? read(base, initial) : (mode == active_modes[i] ? legacy : initial);
      if (mode) profiles[i * 2 + mode].mode = weasel::UIStyle::IMAGE_SKIN;
      else profiles[i * 2 + mode].mode = std::clamp(profiles[i * 2 + mode].mode, 0, 3);
    }
  }
  return profiles;
}

bool UIStyleSettings::SetBackgrounds(const std::array<BackgroundProfile, 4>& profiles,
                                     const std::array<int, 2>& active_modes) {
  bool ok = true;
  RimeConfig config = {}; api_->settings_get_config(settings_, &config);
  auto write = [&](const std::string& base, const BackgroundProfile& p) {
    auto str = [&](const char* name, const std::wstring& value) {
      const std::string key = base + name, utf8 = wtou8(value);
      ok = api_->customize_string(settings_, key.c_str(), utf8.c_str()) && ok;
      rime_get_api()->config_set_string(&config, key.c_str(), utf8.c_str());
    };
    auto number = [&](const char* name, int value) {
      const std::string key = base + name;
      ok = api_->customize_int(settings_, key.c_str(), value) && ok;
      rime_get_api()->config_set_int(&config, key.c_str(), value);
    };
    str("path", p.image); str("source", p.source);
    number("opacity", p.opacity); number("mode", p.mode); number("fixed", p.fixed ? 1 : 0);
    const std::string preedit_key = base + "preedit_background";
    ok = api_->customize_bool(settings_, preedit_key.c_str(), p.preedit_background) && ok;
    rime_get_api()->config_set_bool(&config, preedit_key.c_str(), p.preedit_background);
    number("center_x", static_cast<int>(p.framing.x * 10000 + 0.5));
    number("center_y", static_cast<int>(p.framing.y * 10000 + 0.5));
    number("zoom", static_cast<int>(p.framing.zoom * 1000 + 0.5));
    number("skin_width", p.skin_width); number("skin_height", p.skin_height);
    number("skin_layout", p.skin_layout);
    number("skin_left", p.skin_left); number("skin_top", p.skin_top);
    number("skin_right", p.skin_right); number("skin_bottom", p.skin_bottom);
    number("skin_preedit_top", p.skin_preedit_top);
    number("skin_preedit_bottom", p.skin_preedit_bottom);
    number("skin_preedit_left", p.skin_preedit_left);
    number("skin_preedit_right", p.skin_preedit_right);
    number("skin_candidate_top", p.skin_candidate_top);
    number("skin_candidate_bottom", p.skin_candidate_bottom);
    number("skin_candidate_left", p.skin_candidate_left);
    number("skin_candidate_right", p.skin_candidate_right);
  };
  for (int i = 0; i < 2; ++i) {
    const std::string direction = i ? "style/background_horizontal" : "style/background_vertical";
    write(direction + "_image/", profiles[i * 2]);
    write(direction + "_skin/", profiles[i * 2 + 1]);
    write(direction + "/", profiles[i * 2 + std::clamp(active_modes[i], 0, 1)]);
  }
  return ok;
}

bool UIStyleSettings::SetAppearance(const weasel::UIStyle& s) {
  bool ok = true;
  RimeConfig config = {};
  api_->settings_get_config(settings_, &config);
  auto str = [&](const std::string& key, const std::string& value) {
    ok = api_->customize_string(settings_, key.c_str(), value.c_str()) && ok;
    rime_get_api()->config_set_string(&config, key.c_str(), value.c_str());
  };
  auto number = [&](const char* key, int value) {
    ok = api_->customize_int(settings_, key, value) && ok;
    rime_get_api()->config_set_int(&config, key, value);
  };
  str("style/font_face", wtou8(s.font_face));
  str("style/label_font_face", wtou8(s.label_font_face));
  str("style/comment_font_face", wtou8(s.comment_font_face));
  str("style/label_format", wtou8(s.label_text_format));
  number("style/font_point", s.font_point);
  number("style/label_font_point", s.label_font_point);
  number("style/comment_font_point", s.comment_font_point);
  str("style/color_scheme", "custom_appearance");
  str("style/color_scheme_dark", "custom_appearance");
  const std::string prefix = "preset_color_schemes/custom_appearance/";
  str(prefix + "name", "Custom appearance");
  str(prefix + "author", "User");
  str(prefix + "color_format", "abgr");
  auto color = [&](const char* key, int value) {
    char buffer[16];
    sprintf_s(buffer, "0x%08X", static_cast<unsigned int>(value));
    str(prefix + key, buffer);
  };
#define SAVE_COLOR(key, field) color(key, s.field)
  SAVE_COLOR("back_color", back_color);
  SAVE_COLOR("text_color", text_color);
  SAVE_COLOR("candidate_text_color", candidate_text_color);
  SAVE_COLOR("candidate_back_color", candidate_back_color);
  SAVE_COLOR("candidate_shadow_color", candidate_shadow_color);
  SAVE_COLOR("candidate_border_color", candidate_border_color);
  SAVE_COLOR("label_color", label_text_color);
  SAVE_COLOR("comment_text_color", comment_text_color);
  SAVE_COLOR("border_color", border_color);
  SAVE_COLOR("shadow_color", shadow_color);
  SAVE_COLOR("hilited_text_color", hilited_text_color);
  SAVE_COLOR("hilited_back_color", hilited_back_color);
  SAVE_COLOR("preedit_area_back_color", preedit_area_back_color);
  SAVE_COLOR("hilited_shadow_color", hilited_shadow_color);
  SAVE_COLOR("hilited_candidate_text_color", hilited_candidate_text_color);
  SAVE_COLOR("hilited_candidate_back_color", hilited_candidate_back_color);
  SAVE_COLOR("hilited_candidate_shadow_color", hilited_candidate_shadow_color);
  SAVE_COLOR("hilited_candidate_border_color", hilited_candidate_border_color);
  SAVE_COLOR("hilited_label_color", hilited_label_text_color);
  SAVE_COLOR("hilited_comment_text_color", hilited_comment_text_color);
  SAVE_COLOR("hilited_mark_color", hilited_mark_color);
  SAVE_COLOR("prevpage_color", prevpage_color);
  SAVE_COLOR("nextpage_color", nextpage_color);
#undef SAVE_COLOR
  return ok;
}

UIStyleSettings::~UIStyleSettings() {
  if (settings_) api_->custom_settings_destroy(settings_);
}

bool UIStyleSettings::GetPresetColorSchemes(
    std::vector<ColorSchemeInfo>* result) {
  if (!result)
    return false;
  result->clear();
  RimeConfig config = {0};
  api_->settings_get_config(settings_, &config);
  RimeApi* rime = rime_get_api();
  RimeConfigIterator preset = {0};
  if (!rime->config_begin_map(&preset, &config, "preset_color_schemes")) {
    return false;
  }
  while (rime->config_next(&preset)) {
    std::string name_key(preset.path);
    name_key += "/name";
    const char* name = rime->config_get_cstring(&config, name_key.c_str());
    std::string author_key(preset.path);
    author_key += "/author";
    const char* author = rime->config_get_cstring(&config, author_key.c_str());
    if (!name)
      continue;
    ColorSchemeInfo info;
    info.color_scheme_id = preset.key;
    info.name = name;
    if (author)
      info.author = author;
    result->push_back(info);
  }
  return true;
}

// check if a file exists
static inline bool IfFileExist(std::string filename) {
  DWORD dwAttrib = GetFileAttributes(acptow(filename).c_str());
  return (INVALID_FILE_ATTRIBUTES != dwAttrib &&
          0 == (dwAttrib & FILE_ATTRIBUTE_DIRECTORY));
}

// get preview image from user dir first, then shared_dir
std::string UIStyleSettings::GetColorSchemePreview(
    const std::string& color_scheme_id) {
  std::string shared_dir = rime_get_api()->get_shared_data_dir();
  std::string user_dir = rime_get_api()->get_user_data_dir();
  std::string filename =
      user_dir + "\\preview\\color_scheme_" + color_scheme_id + ".png";
  if (IfFileExist(filename))
    return filename;
  else
    return (shared_dir + "\\preview\\color_scheme_" + color_scheme_id + ".png");
}

std::string UIStyleSettings::GetActiveColorScheme() {
  RimeConfig config = {0};
  api_->settings_get_config(settings_, &config);
  const char* value =
      rime_get_api()->config_get_cstring(&config, "style/color_scheme");
  if (!value)
    return std::string();
  return std::string(value);
}

bool UIStyleSettings::SelectColorScheme(const std::string& color_scheme_id) {
  api_->customize_string(settings_, "style/color_scheme",
                         color_scheme_id.c_str());
  return true;
}
