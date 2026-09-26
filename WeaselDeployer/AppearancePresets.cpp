#include "stdafx.h"
#include "AppearancePresets.h"
#include <WeaselUtility.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>

namespace {
namespace fs = std::filesystem;

fs::path Root() { return WeaselUserDataPath() / L"appearance-presets"; }

bool ValidId(const std::wstring& id) {
  if (id.size() != 38 || id.front() != L'{' || id.back() != L'}') return false;
  for (size_t i = 1; i + 1 < id.size(); ++i)
    if (!iswxdigit(id[i]) && id[i] != L'-') return false;
  return true;
}

std::wstring NewId() {
  GUID id;
  if (FAILED(CoCreateGuid(&id))) return {};
  wchar_t text[40];
  StringFromGUID2(id, text, 40);
  return text;
}

void WriteString(std::ostream& out, const std::wstring& value) {
  out << std::quoted(wtou8(value)) << '\n';
}

bool ReadString(std::istream& in, std::wstring& value) {
  std::string utf8;
  if (!(in >> std::quoted(utf8)) || utf8.size() > 8192) return false;
  value = u8tow(utf8);
  return true;
}

#define APPEARANCE_COLORS(X) \
  X(back_color) X(text_color) X(candidate_text_color) X(candidate_back_color) \
  X(candidate_shadow_color) X(candidate_border_color) X(label_text_color) \
  X(comment_text_color) X(border_color) X(shadow_color) X(hilited_text_color) \
  X(hilited_back_color) X(preedit_area_back_color) X(hilited_shadow_color) \
  X(hilited_candidate_text_color) X(hilited_candidate_back_color) \
  X(hilited_candidate_shadow_color) X(hilited_candidate_border_color) \
  X(hilited_label_text_color) X(hilited_comment_text_color) X(hilited_mark_color) \
  X(prevpage_color) X(nextpage_color)

bool Write(const fs::path& path, const AppearancePreset& preset) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out << "WEASEL_APPEARANCE_1\n";
  WriteString(out, preset.name);
  out << preset.direction << ' ' << preset.active_modes[0] << ' '
      << preset.active_modes[1] << '\n';
  const auto& s = preset.style;
  WriteString(out, s.font_face);
  WriteString(out, s.label_font_face);
  WriteString(out, s.comment_font_face);
  WriteString(out, s.label_text_format);
  out << s.font_point << ' ' << s.label_font_point << ' '
      << s.comment_font_point << '\n';
#define WRITE_COLOR(field) out << s.field << ' ';
  APPEARANCE_COLORS(WRITE_COLOR)
#undef WRITE_COLOR
  out << '\n';
  for (const auto& p : preset.backgrounds) {
    WriteString(out, p.image);
    WriteString(out, p.source);
    out << p.opacity << ' ' << p.mode << ' ' << p.fixed << ' '
        << p.preedit_background << ' ' << p.framing.x << ' '
        << p.framing.y << ' ' << p.framing.zoom << ' '
        << p.skin_width << ' ' << p.skin_height << ' ' << p.skin_layout << ' '
        << p.skin_left << ' ' << p.skin_top << ' ' << p.skin_right << ' '
        << p.skin_bottom << ' ' << p.skin_preedit_top << ' '
        << p.skin_preedit_bottom << ' ' << p.skin_preedit_left << ' '
        << p.skin_preedit_right << ' ' << p.skin_candidate_top << ' '
        << p.skin_candidate_bottom << ' ' << p.skin_candidate_left << ' '
        << p.skin_candidate_right << '\n';
  }
  out.flush();
  return out.good();
}

bool Read(const fs::path& path, AppearancePreset& preset) {
  std::ifstream in(path, std::ios::binary);
  std::string version;
  if (!(in >> version) || version != "WEASEL_APPEARANCE_1" ||
      !ReadString(in, preset.name) || preset.name.empty() || preset.name.size() > 80 ||
      !(in >> preset.direction >> preset.active_modes[0] >> preset.active_modes[1]) ||
      !ReadString(in, preset.style.font_face) ||
      !ReadString(in, preset.style.label_font_face) ||
      !ReadString(in, preset.style.comment_font_face) ||
      !ReadString(in, preset.style.label_text_format) ||
      !(in >> preset.style.font_point >> preset.style.label_font_point >>
            preset.style.comment_font_point)) return false;
#define READ_COLOR(field) if (!(in >> preset.style.field)) return false;
  APPEARANCE_COLORS(READ_COLOR)
#undef READ_COLOR
  for (auto& p : preset.backgrounds) {
    if (!ReadString(in, p.image) || !ReadString(in, p.source) ||
        !(in >> p.opacity >> p.mode >> p.fixed >> p.preedit_background >>
              p.framing.x >> p.framing.y >> p.framing.zoom >>
              p.skin_width >> p.skin_height >> p.skin_layout >>
              p.skin_left >> p.skin_top >> p.skin_right >> p.skin_bottom >>
              p.skin_preedit_top >> p.skin_preedit_bottom >>
              p.skin_preedit_left >> p.skin_preedit_right >>
              p.skin_candidate_top >> p.skin_candidate_bottom >>
              p.skin_candidate_left >> p.skin_candidate_right)) return false;
    if (p.opacity < 0 || p.opacity > 255 || p.mode < 0 || p.mode > 4 ||
        p.skin_width < 0 || p.skin_height < 0) return false;
    p.image_dirty = p.source_dirty = false;
  }
  return preset.direction >= 0 && preset.direction < 2 &&
         preset.active_modes[0] >= 0 && preset.active_modes[0] < 2 &&
         preset.active_modes[1] >= 0 && preset.active_modes[1] < 2 &&
         preset.style.font_point >= 8 && preset.style.font_point <= 72 &&
         preset.style.label_font_point >= 0 && preset.style.label_font_point <= 72 &&
         preset.style.comment_font_point >= 0 && preset.style.comment_font_point <= 72;
}

bool CopyAsset(const fs::path& folder, std::wstring& value) {
  if (value.empty()) return true;
  fs::path source(value);
  if (!source.is_absolute()) source = WeaselUserDataPath() / source;
  std::error_code error;
  if (!fs::is_regular_file(source, error) || error) return false;
  if (source.parent_path() == folder) { value = source.wstring(); return true; }
  const auto name = NewId();
  if (name.empty()) return false;
  const fs::path target = folder / (name + source.extension().wstring());
  fs::copy_file(source, target, fs::copy_options::none, error);
  if (error) return false;
  value = target.wstring();
  return true;
}
}  // namespace

std::vector<AppearancePreset> AppearancePresetStore::List() {
  std::vector<AppearancePreset> result;
  std::error_code error;
  if (!fs::exists(Root(), error)) return result;
  for (const auto& entry : fs::directory_iterator(Root(), error)) {
    if (error) break;
    const auto id = entry.path().filename().wstring();
    if (!ValidId(id) || !entry.is_directory()) continue;
    AppearancePreset preset;
    if (Load(id, preset)) result.push_back(std::move(preset));
  }
  std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
    return a.name < b.name;
  });
  return result;
}

bool AppearancePresetStore::Load(const std::wstring& id, AppearancePreset& preset) {
  if (!ValidId(id)) return false;
  auto current = preset;
  if (!Read(Root() / id / L"appearance.txt", current)) return false;
  current.id = id;
  preset = std::move(current);
  return true;
}

bool AppearancePresetStore::Save(AppearancePreset& preset) {
  if (preset.name.empty() || preset.name.size() > 80) return false;
  if (preset.id.empty()) preset.id = NewId();
  if (!ValidId(preset.id)) return false;
  const auto folder = Root() / preset.id;
  std::error_code error;
  fs::create_directories(folder, error);
  if (error) return false;
  auto saved = preset;
  for (auto& profile : saved.backgrounds)
    if (!CopyAsset(folder, profile.image) || !CopyAsset(folder, profile.source))
      return false;
  const auto temporary = folder / L"appearance.new";
  if (!Write(temporary, saved) ||
      !MoveFileExW(temporary.c_str(), (folder / L"appearance.txt").c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return false;
  preset = std::move(saved);
  return true;
}

bool AppearancePresetStore::Remove(const std::wstring& id) {
  if (!ValidId(id)) return false;
  const auto folder = Root() / id;
  std::error_code error;
  for (const auto& entry : fs::directory_iterator(folder, error)) {
    if (error || entry.is_directory()) return false;
    fs::remove(entry.path(), error);
    if (error) return false;
  }
  fs::remove(folder, error);
  return !error;
}
