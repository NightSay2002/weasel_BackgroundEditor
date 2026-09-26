#include "stdafx.h"
#include "BackgroundSettingsDialog.h"
#include "ImageCropDialog.h"
#include "SkinLayoutDialog.h"
#include "ColorPickerDialog.h"
#include <CustomFontCollection.h>
#include <algorithm>
#include <set>
#include <ShellScalingApi.h>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "Shcore.lib")

namespace {
namespace fs = std::filesystem;
const wchar_t* label_formats[] = {L"%s.", L"%s", L"(%s)", L"%s)"};
const wchar_t* color_names[] = {L"底色", L"文字", L"序號", L"選中底色",
                               L"選中文字", L"選中序號", L"邊框",
                               L"字碼小底色", L"字碼文字", L"字碼區底色"};
int ColorIndex(int id) {
  if (id == 639) return 7;
  if (id == 647) return 8;
  if (id == 648) return 9;
  return id - 630;
}
const COLORREF page_color = RGB(246, 245, 241);
const COLORREF ink_color = RGB(31, 57, 60);
void RoundedBox(HDC dc, const RECT& rect, COLORREF fill, COLORREF border, int radius = 10) {
  Gdiplus::Graphics g(dc);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  Gdiplus::GraphicsPath path;
  const int right = rect.right - 1, bottom = rect.bottom - 1;
  path.AddArc(rect.left, rect.top, radius, radius, 180, 90);
  path.AddArc(right - radius, rect.top, radius, radius, 270, 90);
  path.AddArc(right - radius, bottom - radius, radius, radius, 0, 90);
  path.AddArc(rect.left, bottom - radius, radius, radius, 90, 90);
  path.CloseFigure();
  Gdiplus::SolidBrush brush(Gdiplus::Color(255, GetRValue(fill), GetGValue(fill), GetBValue(fill)));
  Gdiplus::Pen pen(Gdiplus::Color(255, GetRValue(border), GetGValue(border), GetBValue(border)));
  g.FillPath(&brush, &path); g.DrawPath(&pen, &path);
}
std::wstring Text(HWND window) {
  const int length = ::GetWindowTextLengthW(window);
  std::wstring result(length + 1, L'\0');
  ::GetWindowTextW(window, result.data(), length + 1);
  result.resize(length);
  return result;
}
std::wstring UniqueName() {
  GUID id; if (FAILED(CoCreateGuid(&id))) return {};
  wchar_t name[40]; StringFromGUID2(id, name, 40); return name;
}
bool WriteImage(const std::wstring& source_path, CRect crop, const fs::path& target) {
  Gdiplus::Image source(source_path.c_str());
  if (source.GetLastStatus() != Gdiplus::Ok || !source.GetWidth() ||
      !source.GetHeight() ||
      static_cast<ULONGLONG>(source.GetWidth()) * source.GetHeight() > 32000000)
    return false;
  if (crop.IsRectEmpty()) crop = CRect(0, 0, source.GetWidth(), source.GetHeight());
  CRect bounds(0, 0, source.GetWidth(), source.GetHeight());
  crop.IntersectRect(crop, bounds);
  if (crop.IsRectEmpty()) return false;
  const double scale = (std::min)(1.0, 2048.0 / (std::max)(crop.Width(), crop.Height()));
  const UINT w = (std::max)(1u, static_cast<UINT>(crop.Width() * scale));
  const UINT h = (std::max)(1u, static_cast<UINT>(crop.Height() * scale));
  Gdiplus::Bitmap bitmap(w, h, PixelFormat32bppARGB);
  {
    Gdiplus::Graphics g(&bitmap);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
    if (g.DrawImage(&source, Gdiplus::Rect(0, 0, w, h), crop.left, crop.top,
                    crop.Width(), crop.Height(), Gdiplus::UnitPixel) != Gdiplus::Ok)
      return false;
  }
  const CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
  return bitmap.Save(target.c_str(), &png) == Gdiplus::Ok;
}

bool ReadImageSize(const fs::path& path, int& width, int& height) {
  Gdiplus::Image image(path.c_str());
  if (image.GetLastStatus() != Gdiplus::Ok || !image.GetWidth() ||
      !image.GetHeight() ||
      static_cast<ULONGLONG>(image.GetWidth()) * image.GetHeight() > 32000000)
    return false;
  width = static_cast<int>(image.GetWidth());
  height = static_cast<int>(image.GetHeight());
  return true;
}

void SetDefaultSkinMetrics(BackgroundProfile& profile) {
  if (profile.image.empty() ||
      !ReadImageSize(profile.image, profile.skin_width, profile.skin_height))
    return;
  skin_editor::Defaults(profile, profile.skin_width, profile.skin_height);
}

}

LRESULT BackgroundSettingsDialog::OnInit(UINT, WPARAM, LPARAM, BOOL&) {
  Gdiplus::GdiplusStartupInput input;
  Gdiplus::GdiplusStartup(&gdiplus_, &input, nullptr);
  background_ = CreateSolidBrush(page_color);
  surface_ = CreateSolidBrush(RGB(255, 255, 253));
  settings_->ReadStyle(preview_);
  appearance_ = preview_.style();
  backgrounds_ = settings_->ReadBackgrounds(appearance_, active_modes_);
  for (int direction = 0; direction < 2; ++direction)
    initial_images_[direction] = backgrounds_[direction * 2 + active_modes_[direction]].image;
  active_background_ = appearance_.layout_type == weasel::UIStyle::LAYOUT_HORIZONTAL ? 1 : 0;
  CComboBox mode(GetDlgItem(612));
  for (auto label : {L"填滿（置中裁切）", L"完整顯示", L"拉伸", L"原尺寸置中"})
    mode.AddString(label);
  mode.SetCurSel(0);
  CTrackBarCtrl opacity(GetDlgItem(613));
  opacity.SetRange(0, 255); opacity.SetPos(appearance_.background_image_opacity);
  CComboBox layout(GetDlgItem(614));
  for (auto label : {L"橫無字碼底色", L"橫有字碼底色", L"直無字碼底色", L"直有字碼底色"})
    layout.AddString(label);
  CComboBox profile(GetDlgItem(621));
  profile.AddString(L"直向背景"); profile.AddString(L"橫向背景");
  LoadBackgroundDraft(active_background_);
  CComboBox sample(GetDlgItem(615));
  sample.AddString(L"打字候選"); sample.AddString(L"下一字聯想"); sample.SetCurSel(0);
  CComboBox labels(GetDlgItem(638));
  for (auto label : {L"1.  2.  3.", L"1  2  3", L"(1)  (2)  (3)", L"1)  2)  3)"})
    labels.AddString(label);
  labels.SetCurSel(-1);
  for (int i = 0; i < 4; ++i)
    if (appearance_.label_text_format == label_formats[i]) labels.SetCurSel(i);
  if (labels.GetCurSel() < 0) {
    labels.AddString(L"保留目前自訂樣式"); labels.SetCurSel(4);
  }
  SetDlgItemInt(641, appearance_.font_point);
  SetDlgItemInt(642, appearance_.label_font_point);
  appearance_.comment_font_point = 0;
  RefreshFonts(); RefreshThumbnail();
  preview_.InServer() = true; preview_.CreatePreview(GetDlgItem(618));
  preview_viewport_.Attach(GetDlgItem(618), preview_);
  CenterWindow(); loaded_ = true; ShowPage();
  Preview();
  RefreshPresets();
  if (presets_.empty()) {
    auto original = CurrentPreset(L"目前外觀", {});
    if (AppearancePresetStore::Save(original)) RefreshPresets(original.id);
  }
  return TRUE;
}

void BackgroundSettingsDialog::ShowPage() {
  const int page = active_page_;
  const std::vector<std::vector<int>> groups = {
    {610,611,612,613,616,617,619,620,621,622,623,624,660,661},
    {630,631,632,633,634,635,636,638,639,647,648,662,663},
    {640,641,642,644,645,646,664,665,666,668,669}
  };
  for (size_t i = 0; i < groups.size(); ++i)
    for (int id : groups[i]) ::ShowWindow(GetDlgItem(id), page == i ? SW_SHOW : SW_HIDE);
  RefreshBackgroundControls();
  Invalidate(); PostMessage(WM_APP + 61);
}

void BackgroundSettingsDialog::RefreshThumbnail() {
  thumbnail_.reset();
  if (!path_.empty()) {
    Gdiplus::Image source(path_.c_str());
    if (source.GetLastStatus() == Gdiplus::Ok && source.GetWidth() && source.GetHeight()) {
      const double scale = (std::min)(512.0 / source.GetWidth(), 256.0 / source.GetHeight());
      const int w = (std::max)(1, static_cast<int>(source.GetWidth() * scale));
      const int h = (std::max)(1, static_cast<int>(source.GetHeight() * scale));
      thumbnail_ = std::make_unique<Gdiplus::Bitmap>(w, h, PixelFormat32bppPARGB);
      Gdiplus::Graphics g(thumbnail_.get());
      g.Clear(Gdiplus::Color(0, 0, 0, 0));
      g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
      g.DrawImage(&source, 0, 0, w, h);
    }
  }
  RefreshBackgroundControls();
  ::InvalidateRect(GetDlgItem(620), nullptr, TRUE);
}

void BackgroundSettingsDialog::RefreshBackgroundControls() {
  const bool skin = Draft().mode == weasel::UIStyle::IMAGE_SKIN;
  SetDlgItemText(610, skin ? L"上傳圖片..." : L"選圖並構圖...");
  SetDlgItemText(619, skin ? L"位置與延伸" : L"調整構圖");
  for (int id : {612, 661})
    ::ShowWindow(GetDlgItem(id), active_page_ == 0 && !skin ? SW_SHOW : SW_HIDE);
  ::ShowWindow(GetDlgItem(624), active_page_ == 0 && skin ? SW_SHOW : SW_HIDE);
  CRect browse(28, 120, 106, 144);
  CRect remove(202, 120, 280, 144);
  MapDialogRect(&browse); MapDialogRect(&remove);
  ::MoveWindow(GetDlgItem(610), browse.left, browse.top, browse.Width(), browse.Height(), TRUE);
  ::MoveWindow(GetDlgItem(611), remove.left, remove.top, remove.Width(), remove.Height(), TRUE);
  ::EnableWindow(GetDlgItem(619), thumbnail_ != nullptr);
  ::EnableWindow(GetDlgItem(611), !path_.empty());
  for (int id : {622, 623}) ::InvalidateRect(GetDlgItem(id), nullptr, FALSE);
}

void BackgroundSettingsDialog::SaveBackgroundDraft() {
  auto& draft = Draft();
  draft.image = path_; draft.source = crop_source_; draft.image_dirty = imported_;
  draft.opacity = CTrackBarCtrl(GetDlgItem(613)).GetPos();
  if (draft.mode != weasel::UIStyle::IMAGE_SKIN) {
    draft.mode = (std::max)(0, CComboBox(GetDlgItem(612)).GetCurSel());
  }
}

void BackgroundSettingsDialog::LoadBackgroundDraft(int index) {
  active_background_ = index;
  const auto& draft = Draft();
  path_ = draft.image; crop_source_ = draft.source; imported_ = draft.image_dirty;
  CComboBox(GetDlgItem(614)).SetCurSel((index == 1 ? 0 : 2) + (draft.preedit_background ? 1 : 0));
  CComboBox(GetDlgItem(621)).SetCurSel(index);
  CComboBox(GetDlgItem(612)).SetCurSel(backgrounds_[index * 2].mode);
  CTrackBarCtrl(GetDlgItem(613)).SetPos(draft.opacity);
  ::EnableWindow(GetDlgItem(612), TRUE);
  RefreshThumbnail();
}

void BackgroundSettingsDialog::RefreshFonts() {
  const bool was_loaded = loaded_; loaded_ = false;
  CComboBox combo(GetDlgItem(640));
  std::wstring selected = Text(combo);
  if (selected.empty()) selected = appearance_.font_face;
  combo.ResetContent();
  std::set<std::wstring> families;
  weasel::fonts::ComPtr<IDWriteFactory> factory;
  DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                      reinterpret_cast<IUnknown**>(factory.GetAddressOf()));
  if (factory) {
    weasel::fonts::ComPtr<IDWriteFontCollection> system;
    factory->GetSystemFontCollection(&system);
    for (auto& name : weasel::fonts::Families(system.Get())) families.insert(name);
  }
  CListBox list(GetDlgItem(644)); list.ResetContent();
  font_files_ = weasel::fonts::Files(WeaselUserDataPath() / L"fonts");
  font_families_.clear();
  for (const auto& file : font_files_) {
    auto collection = weasel::fonts::Collection(factory.Get(), {file});
    auto names = weasel::fonts::Families(collection.Get());
    for (const auto& name : names) families.insert(name);
    std::wstring title = names.empty() ? file.filename().wstring() : names.front();
    list.AddString(title.c_str()); font_families_.push_back(std::move(names));
  }
  for (const auto& name : families) combo.AddString(name.c_str());
  combo.SetWindowText(selected.c_str());
  ::EnableWindow(GetDlgItem(646), FALSE);
  loaded_ = was_loaded;
}

weasel::UIStyle BackgroundSettingsDialog::PreviewStyle() const {
  auto style = appearance_;
  const auto& draft = Draft();
  style.separate_preedit_background = draft.preedit_background;
  style.skin_layout = draft.skin_layout;
  style.skin_width = draft.skin_width; style.skin_height = draft.skin_height;
  style.skin_left = draft.skin_left; style.skin_top = draft.skin_top;
  style.skin_right = draft.skin_right; style.skin_bottom = draft.skin_bottom;
  style.skin_preedit_top = draft.skin_preedit_top;
  style.skin_preedit_bottom = draft.skin_preedit_bottom;
  style.skin_preedit_left = draft.skin_preedit_left;
  style.skin_preedit_right = draft.skin_preedit_right;
  style.skin_candidate_top = draft.skin_candidate_top;
  style.skin_candidate_bottom = draft.skin_candidate_bottom;
  style.skin_candidate_left = draft.skin_candidate_left;
  style.skin_candidate_right = draft.skin_candidate_right;
  return style;
}

void BackgroundSettingsDialog::Preview() {
  if (!loaded_) return;
  SetDlgItemText(616, path_.empty() ?
                 (Draft().mode == weasel::UIStyle::IMAGE_SKIN
                    ? L"未匯入皮膚" : L"未選圖片 · 使用自訂底色") :
                 fs::path(crop_source_).filename().c_str());
  appearance_.background_image = path_;
  appearance_.background_image_mode = static_cast<weasel::UIStyle::BackgroundImageMode>(
      Draft().mode);
  appearance_.background_image_opacity = CTrackBarCtrl(GetDlgItem(613)).GetPos();
  appearance_.layout_type = active_background_ == 1
      ? weasel::UIStyle::LAYOUT_HORIZONTAL : weasel::UIStyle::LAYOUT_VERTICAL;
  std::wstring family = Text(GetDlgItem(640));
  if (!family.empty() && family != appearance_.font_face) {
    appearance_.font_face = appearance_.label_font_face = appearance_.comment_font_face = family;
  }
  for (auto entry : {std::pair<int,int*>(641, &appearance_.font_point),
                     {642, &appearance_.label_font_point}}) {
    BOOL valid = FALSE; int value = GetDlgItemInt(entry.first, &valid, FALSE);
    if (valid && value >= (entry.first == 641 ? 8 : 0) && value <= 72) *entry.second = value;
  }
  const int format = CComboBox(GetDlgItem(638)).GetCurSel();
  if (format >= 0 && format < 4) appearance_.label_text_format = label_formats[format];
  const std::wstring opacity = L"不透明度 " +
      std::to_wstring((appearance_.background_image_opacity * 100 + 127) / 255) + L"%";
  SetDlgItemText(617, opacity.c_str());
  RenderAppearancePreview(preview_, PreviewStyle(), m_hWnd, GetDlgItem(618),
                           AppearanceSample(CComboBox(GetDlgItem(615)).GetCurSel() == 1));
}
LRESULT BackgroundSettingsDialog::OnVisibilityChange(UINT, WPARAM, LPARAM, BOOL& handled) {
  if (loaded_) PostMessage(WM_APP + 61);
  handled = FALSE; return 0;
}
LRESULT BackgroundSettingsDialog::OnDeferredPreview(UINT msg, WPARAM wp, LPARAM, BOOL& handled) {
  if (msg == WM_APP + 62) {
    color_preview_pending_ = false;
    if (loaded_) {
      RenderAppearancePreview(preview_, PreviewStyle(), m_hWnd, GetDlgItem(618),
                              AppearanceSample(CComboBox(GetDlgItem(615)).GetCurSel() == 1));
    }
    return 0;
  }
  if (msg == WM_TIMER && wp != 1) { handled = FALSE; return 0; }
  if (msg == WM_TIMER) KillTimer(1);
  Preview(); return 0;
}
LRESULT BackgroundSettingsDialog::OnBrowse(WORD, WORD, HWND, BOOL&) {
  preview_.Hide();
  const bool skin = Draft().mode == weasel::UIStyle::IMAGE_SKIN;
  CFileDialog picker(TRUE, L"png", nullptr,
                     OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR,
                     skin ? L"透明皮膚圖片 (*.png)\0*.png\0\0"
                          : L"圖片 (*.png;*.jpg;*.jpeg)\0*.png;*.jpg;*.jpeg\0\0",
                     m_hWnd);
  if (picker.DoModal() == IDOK) {
    if (skin) {
      if (!ImportSkin(picker.m_szFileName))
        MessageBox(L"PNG 無法讀取，或超過 3200 萬像素。",
                   L"外觀設定", MB_OK | MB_ICONWARNING);
    } else {
      Gdiplus::Image image(picker.m_szFileName);
      if (image.GetLastStatus() != Gdiplus::Ok || !image.GetWidth() || !image.GetHeight() ||
          static_cast<ULONGLONG>(image.GetWidth()) * image.GetHeight() > 32000000)
        MessageBox(L"圖片無法讀取，或超過 3200 萬像素。", L"外觀設定", MB_OK | MB_ICONWARNING);
      else EditFraming(picker.m_szFileName, true);
    }
  }
  PostMessage(WM_APP + 61); return 0;
}

bool BackgroundSettingsDialog::ImportSkin(const std::wstring& source) {
  SaveBackgroundDraft();
  BackgroundProfile imported = Draft();
  if (!ReadImageSize(source, imported.skin_width, imported.skin_height)) return false;
  imported.image = source;
  imported.source = source;
  imported.mode = weasel::UIStyle::IMAGE_SKIN;
  imported.fixed = false;
  imported.image_dirty = true;
  imported.source_dirty = false;
  SetDefaultSkinMetrics(imported);
  if (!imported.skin_width || !imported.skin_height) return false;
  SkinLayoutDialog dialog(imported, active_background_ == 1, PreviewStyle());
  if (dialog.DoModal(m_hWnd) == IDOK) {
    Draft() = dialog.result;
    LoadBackgroundDraft(active_background_);
  }
  return true;
}
LRESULT BackgroundSettingsDialog::OnCrop(WORD, WORD, HWND, BOOL&) {
  if (Draft().mode == weasel::UIStyle::IMAGE_SKIN) {
    SaveBackgroundDraft();
    SkinLayoutDialog dialog(Draft(), active_background_ == 1, PreviewStyle());
    if (dialog.DoModal(m_hWnd) == IDOK) {
      Draft() = dialog.result;
      LoadBackgroundDraft(active_background_);
    }
    PostMessage(WM_APP + 61); return 0;
  }
  if (crop_source_.empty()) return 0;
  // An imported skin keeps its INI as the source; crop its resolved PNG instead.
  const bool skin_source = _wcsicmp(fs::path(crop_source_).extension().c_str(), L".ini") == 0;
  EditFraming(skin_source ? path_ : crop_source_, false);
  PostMessage(WM_APP + 61); return 0;
}
bool BackgroundSettingsDialog::EditFraming(const std::wstring& source, bool new_source) {
  Preview(); preview_.Hide();
  auto& draft = Draft();
  const int display_mode = CComboBox(GetDlgItem(614)).GetCurSel();
  const bool separate_preedit_background =
      display_mode >= 0 && display_mode < 4 && (display_mode % 2) != 0;
  draft.preedit_background = separate_preedit_background;
  auto preview_style = PreviewStyle();
  preview_style.separate_preedit_background = separate_preedit_background;
  ImageCropDialog dialog(source, active_background_ == 1,
                         new_source ? BackgroundFraming() : draft.framing,
                         separate_preedit_background, preview_style);
  if (dialog.DoModal(m_hWnd) != IDOK) return false;
  crop_source_ = source; path_ = dialog.result; imported_ = true;
  temporary_files_.push_back(path_);
  draft.framing = dialog.framing; draft.fixed = true;
  draft.source_dirty = draft.source_dirty || new_source;
  CComboBox(GetDlgItem(612)).SetCurSel(weasel::UIStyle::IMAGE_FILL);
  ::EnableWindow(GetDlgItem(612), TRUE);
  SaveBackgroundDraft(); RefreshThumbnail(); return true;
}
bool BackgroundSettingsDialog::ImportBackgrounds(std::array<BackgroundProfile, 4>& profiles) {
  std::error_code error;
  fs::create_directories(WeaselUserDataPath() / L"backgrounds", error);
  if (error) return false;
  for (auto& draft : profiles) {
    if (draft.image_dirty && !draft.image.empty()) {
      const auto name = UniqueName(); if (name.empty()) return false;
      const auto relative = L"backgrounds/" + name + L".png";
      if (draft.mode == weasel::UIStyle::IMAGE_SKIN ||
          fs::path(draft.image).parent_path().parent_path() ==
              WeaselUserDataPath() / L"appearance-presets") {
        // Preserve skin coordinates and the pixels saved with an appearance preset.
        fs::copy_file(draft.image, WeaselUserDataPath() / relative, error);
        if (error) return false;
      } else if (!WriteImage(draft.image, CRect(), WeaselUserDataPath() / relative)) return false;
      draft.image = relative; draft.image_dirty = false;
    }
    if (draft.source_dirty && !draft.source.empty()) {
      const auto name = UniqueName(); if (name.empty()) return false;
      const auto relative = L"backgrounds/source-" + name + fs::path(draft.source).extension().wstring();
      fs::copy_file(draft.source, WeaselUserDataPath() / relative, error);
      if (error) return false;
      draft.source = relative; draft.source_dirty = false;
    }
  }
  return true;
}
LRESULT BackgroundSettingsDialog::OnOK(WORD, WORD, HWND, BOOL&) {
  for (int id : {641,642}) {
    BOOL valid = FALSE; int value = GetDlgItemInt(id, &valid, FALSE);
    if (!valid || value < (id == 641 ? 8 : 0) || value > 72) {
      MessageBox(L"文字字號請填 8–72；序號字號可填 0–72（0 為隱藏）。",
                 L"字號範圍", MB_OK | MB_ICONWARNING); return 0;
    }
  }
  if (Text(GetDlgItem(640)).empty()) {
    MessageBox(L"請先選擇字體。", L"外觀設定", MB_OK | MB_ICONWARNING); return 0;
  }
  Preview(); SaveBackgroundDraft(); auto saved = backgrounds_;
  const int direction = appearance_.layout_type == weasel::UIStyle::LAYOUT_HORIZONTAL ? 1 : 0;
  const auto& active = saved[direction * 2 + active_modes_[direction]];
  const auto notice = weasel::AppearanceNotice(
      !active.image.empty(), !initial_images_[direction].empty(),
      active.mode == weasel::UIStyle::IMAGE_SKIN,
      active.image_dirty || active.image != initial_images_[direction]);
  if (!ImportBackgrounds(saved)) {
    MessageBox(L"未能匯入圖片，設定尚未套用。", L"外觀設定", MB_OK | MB_ICONERROR); return 0;
  }
  static const char* modes[] = {"fill","fit","stretch","center","skin"};
  if (!settings_->SetBackground(wtou8(saved[active_background_ * 2 + active_modes_[active_background_]].image), appearance_.background_image_opacity,
          modes[appearance_.background_image_mode],
          appearance_.layout_type == weasel::UIStyle::LAYOUT_HORIZONTAL) ||
      !settings_->SetBackgrounds(saved, active_modes_) || !settings_->SetAppearance(appearance_)) {
    MessageBox(L"未能儲存設定。", L"外觀設定", MB_OK | MB_ICONERROR); return 0;
  }
  applied_notice_ = notice;
  EndDialog(IDOK); return 0;
}

int& BackgroundSettingsDialog::ColorValue(int index) {
  switch (index) {
    case 0: return appearance_.back_color;
    case 1: return appearance_.candidate_text_color;
    case 2: return appearance_.label_text_color;
    case 3: return appearance_.hilited_candidate_back_color;
    case 4: return appearance_.hilited_candidate_text_color;
    case 5: return appearance_.hilited_label_text_color;
    case 6: return appearance_.border_color;
    case 7: return appearance_.hilited_back_color;
    case 8: return appearance_.hilited_text_color;
    default: return appearance_.preedit_area_back_color;
  }
}
LRESULT BackgroundSettingsDialog::OnColor(WORD, WORD id, HWND, BOOL&) {
  const auto original = appearance_;
  ColorPickerDialog picker(static_cast<unsigned>(ColorValue(ColorIndex(id))), color_names[ColorIndex(id)]);
  picker.on_window = [this](HWND window) {
    color_picker_ = window; PostMessage(WM_APP + 61);
  };
  picker.on_change = [this, id](unsigned color) {
    ColorValue(ColorIndex(id)) = static_cast<int>(color);
    if (id == 630) appearance_.candidate_back_color = 0;
    if (id == 647) appearance_.text_color = appearance_.hilited_text_color;
    ::InvalidateRect(GetDlgItem(id), nullptr, TRUE);
    // The picker already batches frames; avoid adding a second timer delay.
    if (!color_preview_pending_) {
      color_preview_pending_ = PostMessage(WM_APP + 62) != FALSE;
    }
  };
  if (picker.DoModal(m_hWnd) != IDOK) appearance_ = original;
  color_picker_ = nullptr;
  ::InvalidateRect(GetDlgItem(id), nullptr, TRUE);
  PostMessage(WM_APP + 61); return 0;
}

LRESULT BackgroundSettingsDialog::OnFontImport(WORD, WORD, HWND, BOOL&) {
  preview_.Hide();
  CFileDialog picker(TRUE, nullptr, nullptr, OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR,
      L"字體 (*.ttf;*.otf;*.ttc)\0*.ttf;*.otf;*.ttc\0\0", m_hWnd);
  if (picker.DoModal() != IDOK) { PostMessage(WM_APP + 61); return 0; }
  fs::path source(picker.m_szFileName); std::error_code error;
  auto size = fs::file_size(source, error);
  weasel::fonts::ComPtr<IDWriteFactory> factory;
  DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                      reinterpret_cast<IUnknown**>(factory.GetAddressOf()));
  auto collection = !error && size <= 64 * 1024 * 1024 && weasel::fonts::IsFontFile(source)
      ? weasel::fonts::Collection(factory.Get(), {source}) : nullptr;
  auto names = weasel::fonts::Families(collection.Get());
  if (names.empty()) {
    MessageBox(L"字體無法讀取，或超過 64 MB。請選擇有效的 TTF、OTF 或 TTC。",
               L"匯入字體", MB_OK | MB_ICONWARNING);
  } else {
    const fs::path folder = WeaselUserDataPath() / L"fonts";
    const auto name = UniqueName();
    fs::create_directories(folder, error);
    if (!error && !name.empty())
      fs::copy_file(source, folder / (source.stem().wstring().substr(0, 60) + L"-" + name + source.extension().wstring()), error);
    if (error || name.empty()) MessageBox(L"未能匯入字體副本。", L"匯入字體", MB_OK | MB_ICONERROR);
    else {
      RefreshFonts(); SetDlgItemText(640, names.front().c_str());
      preview_.Destroy(true); preview_.CreatePreview(GetDlgItem(618));
    }
  }
  PostMessage(WM_APP + 61); return 0;
}
LRESULT BackgroundSettingsDialog::OnFontSelect(WORD, WORD, HWND, BOOL&) {
  ::EnableWindow(GetDlgItem(646), CListBox(GetDlgItem(644)).GetCurSel() >= 0); return 0;
}
LRESULT BackgroundSettingsDialog::OnFontUse(WORD, WORD, HWND, BOOL&) {
  int index = CListBox(GetDlgItem(644)).GetCurSel();
  if (index >= 0 && index < font_families_.size() && !font_families_[index].empty())
    SetDlgItemText(640, font_families_[index].front().c_str());
  PostMessage(WM_APP + 61); return 0;
}
LRESULT BackgroundSettingsDialog::OnFontRemove(WORD, WORD, HWND, BOOL&) {
  int index = CListBox(GetDlgItem(644)).GetCurSel();
  if (index < 0 || index >= font_files_.size()) return 0;
  preview_.Hide();
  if (MessageBox(L"從小狼毫字體庫刪除此字體？\n副本會移到 fonts-removed 備份資料夾。\nWindows 字體及原始檔案不受影響。",
                 L"刪除匯入字體", MB_YESNO | MB_ICONQUESTION) != IDYES) {
    PostMessage(WM_APP + 61); return 0;
  }
  const auto source = font_files_[index];
  const auto names = font_families_[index];
  preview_.Destroy(true);
  std::error_code error;
  const auto root = fs::weakly_canonical(WeaselUserDataPath() / L"fonts", error);
  const auto parent = fs::weakly_canonical(source.parent_path(), error);
  const auto trash = WeaselUserDataPath() / L"fonts-removed";
  const auto unique = UniqueName();
  if (!error && parent == root && !fs::is_symlink(source, error) && !unique.empty()) {
    fs::create_directories(trash, error);
    if (!error) fs::rename(source, trash / (unique + source.extension().wstring()), error);
  } else error = std::make_error_code(std::errc::permission_denied);
  if (error) MessageBox(L"字體可能仍被使用，暫時無法移除。請關閉使用它的程式後再試。",
                         L"刪除匯入字體", MB_OK | MB_ICONWARNING);
  else if (std::find(names.begin(), names.end(), Text(GetDlgItem(640))) != names.end())
    SetDlgItemText(640, L"Microsoft JhengHei UI");
  RefreshFonts(); preview_.CreatePreview(GetDlgItem(618)); PostMessage(WM_APP + 61); return 0;
}

LRESULT BackgroundSettingsDialog::OnControlColor(UINT msg, WPARAM wp, LPARAM lp, BOOL&) {
  const int id = ::GetDlgCtrlID(reinterpret_cast<HWND>(lp));
  const bool surface = msg == WM_CTLCOLORSTATIC &&
      ((id >= 660 && id <= 669) || id == 616 || id == 617 || id == 613 || id == 624);
  SetTextColor((HDC)wp, ink_color);
  SetBkColor((HDC)wp, surface ? RGB(255,255,253) : page_color);
  return reinterpret_cast<LRESULT>(surface ? surface_ : background_);
}
LRESULT BackgroundSettingsDialog::OnEraseBackground(UINT, WPARAM wp, LPARAM, BOOL&) {
  HDC dc = reinterpret_cast<HDC>(wp);
  CRect client; GetClientRect(&client); FillRect(dc, &client, background_);
  CRect card(16, 50, 292, 298); MapDialogRect(&card);
  RoundedBox(dc, card, RGB(255,255,253), RGB(225,228,219), 14);
  return TRUE;
}
LRESULT BackgroundSettingsDialog::OnDrawItem(UINT, WPARAM, LPARAM lp, BOOL& handled) {
  auto* draw = reinterpret_cast<DRAWITEMSTRUCT*>(lp); CRect r(draw->rcItem);
  HDC dc = draw->hDC;
  if (draw->CtlID == 609 || draw->CtlID == 650 || draw->CtlID == 651 ||
      draw->CtlID == 622 || draw->CtlID == 623) {
    const bool background_mode = draw->CtlID == 622 || draw->CtlID == 623;
    FillRect(dc, &r, background_mode ? surface_ : background_);
    const bool selected = background_mode
        ? ((Draft().mode == weasel::UIStyle::IMAGE_SKIN) == (draw->CtlID == 623))
        : active_page_ == (draw->CtlID == 609 ? 0 : draw->CtlID - 649);
    RoundedBox(dc, r, selected ? ink_color : RGB(235,237,229),
                     selected ? ink_color : RGB(235,237,229));
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, selected ? RGB(255,255,253) : ink_color);
    HGDIOBJ font = SelectObject(dc, GetFont());
    DrawTextW(dc, Text(draw->hwndItem).c_str(), -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, font); return TRUE;
  }
  if (draw->CtlID == 618 || draw->CtlID == 620) {
    const HDC target = dc;
    dc = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, r.Width(), r.Height());
    HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
    HBRUSH brush = CreateSolidBrush(RGB(244,245,240));
    FillRect(dc, &r, brush); DeleteObject(brush);
    HBRUSH tile = CreateSolidBrush(RGB(238,240,233));
    const int size = (std::max)(8, r.Width() / 32);
    for (int y = r.top; y < r.bottom; y += size)
      for (int x = r.left; x < r.right; x += size)
        if (((x / size) + (y / size)) % 2 == 0) {
          RECT cell = {x, y, (std::min<LONG>)(x + size, r.right), (std::min<LONG>)(y + size, r.bottom)};
          FillRect(dc, &cell, tile);
        }
    DeleteObject(tile);
    if (draw->CtlID == 618) preview_viewport_.Draw(dc, r);
    if (draw->CtlID == 620 && thumbnail_) {
      Gdiplus::Graphics g(dc);
      const double scale = (std::min)((r.Width()-12.0)/thumbnail_->GetWidth(),
                                      (r.Height()-12.0)/thumbnail_->GetHeight());
      const int w = static_cast<int>(thumbnail_->GetWidth()*scale), h = static_cast<int>(thumbnail_->GetHeight()*scale);
      g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
      g.DrawImage(thumbnail_.get(), (r.Width()-w)/2, (r.Height()-h)/2, w, h);
    } else if (draw->CtlID == 620) {
      SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(111,121,116));
      DrawTextW(dc, L"加入一張圖片，或用純色開始。", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    HBRUSH edge = CreateSolidBrush(RGB(225,228,219)); FrameRect(dc, &r, edge); DeleteObject(edge);
    BitBlt(target, r.left, r.top, r.Width(), r.Height(), dc, r.left, r.top, SRCCOPY);
    SelectObject(dc, old_bitmap); DeleteObject(bitmap); DeleteDC(dc);
    return TRUE;
  }
  if (draw->CtlType == ODT_BUTTON) {
    bool primary = draw->CtlID == IDOK;
    const bool color_button = (draw->CtlID >= 630 && draw->CtlID <= 636) ||
        draw->CtlID == 639 || draw->CtlID == 647 || draw->CtlID == 648;
    const bool disabled = draw->itemState & ODS_DISABLED;
    const bool pressed = draw->itemState & ODS_SELECTED;
    FillRect(dc, &r, primary || draw->CtlID == IDCANCEL ? background_ : surface_);
    COLORREF fill = primary ? ink_color : pressed ? RGB(229,236,229) : RGB(255,255,253);
    if (disabled) fill = RGB(246,247,243);
    RoundedBox(dc, r, fill, primary ? ink_color : RGB(205,214,202));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, disabled ? RGB(157,163,155) : primary ? RGB(255,255,255) : ink_color);
    HGDIOBJ old_font = SelectObject(dc, GetFont());
    if (!color_button) DrawTextW(dc, Text(draw->hwndItem).c_str(), -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    else {
      const int index = ColorIndex(draw->CtlID);
      const COLORREF color = ColorValue(index) & 0xffffff;
      CRect swatch(r.left+10, r.top+10, r.left+30, r.bottom-10);
      const unsigned alpha = static_cast<unsigned>(ColorValue(index)) >> 24;
      {
        Gdiplus::Graphics g(dc); weasel_color::Checker(g, swatch);
        Gdiplus::SolidBrush fill(Gdiplus::Color(static_cast<BYTE>(alpha),
            GetRValue(color), GetGValue(color), GetBValue(color)));
        g.FillRectangle(&fill, swatch.left, swatch.top, swatch.Width(), swatch.Height());
      }
      wchar_t text[64]; swprintf_s(text, L"#%02X%02X%02X · %u%%",
          GetRValue(color), GetGValue(color), GetBValue(color), (alpha * 100 + 127) / 255);
      r.left += 40; r.right -= 8;
      CRect label(r); label.top += 4; label.bottom = r.CenterPoint().y;
      DrawTextW(dc, color_names[index], -1, &label, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
      r.top = label.bottom; r.bottom -= 4;
      SetTextColor(dc, RGB(105,122,117));
      DrawTextW(dc, text, -1, &r, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    SelectObject(dc, old_font);
    return TRUE;
  }
  handled = FALSE; return FALSE;
}
LRESULT BackgroundSettingsDialog::OnPage(WORD, WORD id, HWND, BOOL&) {
  active_page_ = id == 609 ? 0 : id - 649;
  for (int button : {609,650,651}) ::InvalidateRect(GetDlgItem(button), nullptr, FALSE);
  ShowPage(); return 0;
}
AppearancePreset BackgroundSettingsDialog::CurrentPreset(
    const std::wstring& name, const std::wstring& id) {
  Preview();
  SaveBackgroundDraft();
  AppearancePreset preset;
  preset.id = id;
  preset.name = name;
  preset.style = appearance_;
  preset.backgrounds = backgrounds_;
  preset.active_modes = active_modes_;
  preset.direction = active_background_;
  return preset;
}

void BackgroundSettingsDialog::RefreshPresets(const std::wstring& selected_id) {
  const bool was_loaded = loaded_;
  loaded_ = false;
  presets_ = AppearancePresetStore::List();
  CComboBox combo(GetDlgItem(670));
  combo.ResetContent();
  int selected = -1;
  for (size_t i = 0; i < presets_.size(); ++i) {
    combo.AddString(presets_[i].name.c_str());
    if (presets_[i].id == selected_id) selected = static_cast<int>(i);
  }
  selected_preset_ = selected < 0 ? L"" : selected_id;
  if (selected >= 0) combo.SetCurSel(selected);
  else combo.SetWindowText(L"輸入新配置名稱");
  ::EnableWindow(GetDlgItem(672), selected >= 0);
  ::EnableWindow(GetDlgItem(673), selected >= 0);
  loaded_ = was_loaded;
}

void BackgroundSettingsDialog::LoadPreset(const AppearancePreset& preset) {
  const bool was_loaded = loaded_;
  loaded_ = false;
  appearance_ = preset.style;
  backgrounds_ = preset.backgrounds;
  for (auto& background : backgrounds_) {
    background.image_dirty = !background.image.empty();
    background.source_dirty = !background.source.empty();
  }
  active_modes_ = preset.active_modes;
  active_background_ = preset.direction;
  SetDlgItemText(640, appearance_.font_face.c_str());
  SetDlgItemInt(641, appearance_.font_point);
  SetDlgItemInt(642, appearance_.label_font_point);
  appearance_.comment_font_point = 0;
  CComboBox labels(GetDlgItem(638));
  labels.SetCurSel(4);
  for (int i = 0; i < 4; ++i)
    if (appearance_.label_text_format == label_formats[i]) labels.SetCurSel(i);
  LoadBackgroundDraft(active_background_);
  loaded_ = was_loaded;
  for (int id : {630,631,632,633,634,635,636,639,647,648})
    ::InvalidateRect(GetDlgItem(id), nullptr, FALSE);
  Invalidate();
  Preview();
}

LRESULT BackgroundSettingsDialog::OnPresetChoice(WORD, WORD, HWND, BOOL&) {
  if (!loaded_) return 0;
  const int index = CComboBox(GetDlgItem(670)).GetCurSel();
  if (index < 0 || index >= static_cast<int>(presets_.size())) return 0;
  AppearancePreset preset;
  preset.style = appearance_;
  if (!AppearancePresetStore::Load(presets_[index].id, preset)) {
    MessageBox(L"無法讀取此配置。", L"外觀配置", MB_OK | MB_ICONERROR);
    return 0;
  }
  selected_preset_ = preset.id;
  LoadPreset(preset);
  ::EnableWindow(GetDlgItem(672), TRUE);
  ::EnableWindow(GetDlgItem(673), TRUE);
  return 0;
}

LRESULT BackgroundSettingsDialog::OnPresetEdit(WORD, WORD, HWND, BOOL&) {
  if (!loaded_) return 0;
  selected_preset_.clear();
  ::EnableWindow(GetDlgItem(672), FALSE);
  ::EnableWindow(GetDlgItem(673), FALSE);
  return 0;
}

LRESULT BackgroundSettingsDialog::OnNewPreset(WORD, WORD, HWND, BOOL&) {
  std::wstring name = Text(GetDlgItem(670));
  const auto first = name.find_first_not_of(L" \t\r\n");
  const auto last = name.find_last_not_of(L" \t\r\n");
  if (first == std::wstring::npos) name.clear();
  else name = name.substr(first, last - first + 1);
  if (name.empty() || name == L"輸入新配置名稱" || name.size() > 40) {
    MessageBox(L"請輸入 1 至 40 字的配置名稱。", L"建立新配置", MB_OK | MB_ICONWARNING);
    return 0;
  }
  for (const auto& existing : presets_)
    if (!_wcsicmp(existing.name.c_str(), name.c_str())) {
      MessageBox(L"已有同名配置。請改用另一名稱，或選取後按「儲存配置」。",
                 L"建立新配置", MB_OK | MB_ICONWARNING);
      return 0;
    }
  auto preset = CurrentPreset(name, {});
  if (!AppearancePresetStore::Save(preset))
    MessageBox(L"未能儲存配置或圖片副本。", L"建立新配置", MB_OK | MB_ICONERROR);
  else RefreshPresets(preset.id);
  return 0;
}

LRESULT BackgroundSettingsDialog::OnSavePreset(WORD, WORD, HWND, BOOL&) {
  if (selected_preset_.empty()) return 0;
  std::wstring name;
  for (const auto& existing : presets_)
    if (existing.id == selected_preset_) { name = existing.name; break; }
  if (name.empty() || Text(GetDlgItem(670)) != name) return 0;
  auto preset = CurrentPreset(name, selected_preset_);
  if (!AppearancePresetStore::Save(preset))
    MessageBox(L"未能更新配置或圖片副本。", L"儲存配置", MB_OK | MB_ICONERROR);
  else RefreshPresets(preset.id);
  return 0;
}

LRESULT BackgroundSettingsDialog::OnDeletePreset(WORD, WORD, HWND, BOOL&) {
  if (selected_preset_.empty()) return 0;
  if (MessageBox(L"刪除選中的外觀配置？目前預覽和已套用的外觀不會變動。",
                 L"刪除配置", MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
  if (!AppearancePresetStore::Remove(selected_preset_))
    MessageBox(L"無法刪除配置。", L"刪除配置", MB_OK | MB_ICONERROR);
  else RefreshPresets();
  return 0;
}
LRESULT BackgroundSettingsDialog::OnBackgroundMode(WORD, WORD id, HWND, BOOL&) {
  if (!loaded_) return 0;
  SaveBackgroundDraft();
  active_modes_[active_background_] = id == 623 ? 1 : 0;
  auto& draft = Draft();
  if (draft.mode == weasel::UIStyle::IMAGE_SKIN && (!draft.skin_width || !draft.skin_height))
    SetDefaultSkinMetrics(draft);
  LoadBackgroundDraft(active_background_);
  RefreshBackgroundControls();
  Invalidate(); Preview(); return 0;
}
LRESULT BackgroundSettingsDialog::OnRemove(WORD, WORD, HWND, BOOL&) {
  path_.clear(); crop_source_.clear(); imported_ = false;
  auto& draft = Draft();
  draft.fixed = false; draft.source_dirty = false;
  draft.skin_width = draft.skin_height = 0;
  draft.skin_layout = 0;
  draft.skin_left = draft.skin_top = draft.skin_right = draft.skin_bottom = 0;
  draft.skin_preedit_top = draft.skin_preedit_bottom = 0;
  draft.skin_preedit_left = draft.skin_preedit_right = 0;
  draft.skin_candidate_top = draft.skin_candidate_bottom = 0;
  draft.skin_candidate_left = draft.skin_candidate_right = 0;
  ::EnableWindow(GetDlgItem(612), TRUE);
  SaveBackgroundDraft(); RefreshThumbnail(); Preview(); return 0;
}
LRESULT BackgroundSettingsDialog::OnChoice(WORD, WORD id, HWND, BOOL&) {
  if (loaded_) {
    if (id == 614) {
      const int mode = CComboBox(GetDlgItem(614)).GetCurSel();
      if (mode >= 0 && mode < 4) {
        SaveBackgroundDraft();
        const int index = mode < 2 ? 1 : 0;
        backgrounds_[index * 2 + active_modes_[index]].preedit_background = (mode % 2) != 0;
        LoadBackgroundDraft(index);
      }
    } else if (id == 621) {
      const int index = CComboBox(GetDlgItem(id)).GetCurSel();
      if (index >= 0 && index < 2 && index != active_background_) {
        SaveBackgroundDraft(); LoadBackgroundDraft(index);
      }
    } else if (id == 612) {
      auto& draft = Draft();
      draft.mode = (std::max)(0, CComboBox(GetDlgItem(612)).GetCurSel());
      RefreshBackgroundControls();
    }
    PostMessage(WM_APP + 61);
  }
  return 0;
}
LRESULT BackgroundSettingsDialog::OnChange(UINT, WPARAM, LPARAM, BOOL&) { Preview(); return 0; }
LRESULT BackgroundSettingsDialog::OnClose(UINT, WPARAM, LPARAM, BOOL&) { EndDialog(IDCANCEL); return 0; }
LRESULT BackgroundSettingsDialog::OnCancel(WORD, WORD, HWND, BOOL&) { EndDialog(IDCANCEL); return 0; }
LRESULT BackgroundSettingsDialog::OnDestroy(UINT, WPARAM, LPARAM, BOOL&) {
  loaded_ = false; KillTimer(1); preview_.Destroy(true); thumbnail_.reset();
  for (const auto& path : temporary_files_) { std::error_code error; fs::remove(path, error); }
  if (background_) DeleteObject(background_);
  if (surface_) DeleteObject(surface_);
  if (gdiplus_) Gdiplus::GdiplusShutdown(gdiplus_);
  gdiplus_ = 0; return 0;
}
