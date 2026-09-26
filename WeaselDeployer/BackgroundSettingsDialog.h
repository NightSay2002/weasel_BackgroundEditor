#pragma once
#include "UIStyleSettings.h"
#include "AppearancePresets.h"
#include "AppearancePreview.h"
#include <WeaselNotifications.h>
#include <gdiplus.h>
#include <filesystem>
#include <memory>

class BackgroundSettingsDialog : public CDialogImpl<BackgroundSettingsDialog> {
 public:
  enum { IDD = 600 };
  explicit BackgroundSettingsDialog(UIStyleSettings* settings) : settings_(settings) {}
  weasel::OperationNotice AppliedNotice() const { return applied_notice_; }
  BEGIN_MSG_MAP(BackgroundSettingsDialog)
    MESSAGE_HANDLER(WM_INITDIALOG, OnInit)
    MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
    MESSAGE_HANDLER(WM_SHOWWINDOW, OnVisibilityChange)
    MESSAGE_HANDLER(WM_SIZE, OnVisibilityChange)
    MESSAGE_HANDLER(WM_ENABLE, OnVisibilityChange)
    MESSAGE_HANDLER(WM_MOVE, OnVisibilityChange)
    MESSAGE_HANDLER(WM_TIMER, OnDeferredPreview)
    MESSAGE_HANDLER(WM_APP + 61, OnDeferredPreview)
    MESSAGE_HANDLER(WM_APP + 62, OnDeferredPreview)
    MESSAGE_HANDLER(WM_HSCROLL, OnChange)
    MESSAGE_HANDLER(WM_CLOSE, OnClose)
    MESSAGE_HANDLER(WM_CTLCOLORDLG, OnControlColor)
    MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnControlColor)
    MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
    MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
    COMMAND_ID_HANDLER(609, OnPage)
    COMMAND_ID_HANDLER(650, OnPage)
    COMMAND_ID_HANDLER(651, OnPage)
    COMMAND_ID_HANDLER(IDOK, OnOK)
    COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
    COMMAND_ID_HANDLER(610, OnBrowse)
    COMMAND_ID_HANDLER(611, OnRemove)
    COMMAND_ID_HANDLER(619, OnCrop)
    COMMAND_ID_HANDLER(622, OnBackgroundMode)
    COMMAND_ID_HANDLER(623, OnBackgroundMode)
    COMMAND_ID_HANDLER(671, OnNewPreset)
    COMMAND_ID_HANDLER(672, OnSavePreset)
    COMMAND_ID_HANDLER(673, OnDeletePreset)
    COMMAND_HANDLER(670, CBN_SELCHANGE, OnPresetChoice)
    COMMAND_HANDLER(670, CBN_EDITCHANGE, OnPresetEdit)
    COMMAND_HANDLER(612, CBN_SELCHANGE, OnChoice)
    COMMAND_HANDLER(614, CBN_SELCHANGE, OnChoice)
    COMMAND_HANDLER(621, CBN_SELCHANGE, OnChoice)
    COMMAND_HANDLER(615, CBN_SELCHANGE, OnChoice)
    COMMAND_HANDLER(638, CBN_SELCHANGE, OnChoice)
    COMMAND_HANDLER(640, CBN_SELCHANGE, OnChoice)
    COMMAND_HANDLER(640, CBN_EDITCHANGE, OnChoice)
    COMMAND_HANDLER(641, EN_CHANGE, OnChoice)
    COMMAND_HANDLER(642, EN_CHANGE, OnChoice)
    COMMAND_HANDLER(644, LBN_SELCHANGE, OnFontSelect)
    COMMAND_HANDLER(644, LBN_DBLCLK, OnFontUse)
    COMMAND_ID_HANDLER(645, OnFontImport)
    COMMAND_ID_HANDLER(646, OnFontRemove)
    COMMAND_RANGE_HANDLER(630, 636, OnColor)
    COMMAND_ID_HANDLER(639, OnColor)
    COMMAND_RANGE_HANDLER(647, 648, OnColor)
  END_MSG_MAP()
 private:
  LRESULT OnInit(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnDestroy(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnVisibilityChange(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnDeferredPreview(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnChange(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnControlColor(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnEraseBackground(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnDrawItem(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnPage(WORD, WORD, HWND, BOOL&);
  LRESULT OnOK(WORD, WORD, HWND, BOOL&);
  LRESULT OnCancel(WORD, WORD, HWND, BOOL&);
  LRESULT OnBrowse(WORD, WORD, HWND, BOOL&);
  LRESULT OnRemove(WORD, WORD, HWND, BOOL&);
  LRESULT OnCrop(WORD, WORD, HWND, BOOL&);
  LRESULT OnBackgroundMode(WORD, WORD, HWND, BOOL&);
  LRESULT OnPresetChoice(WORD, WORD, HWND, BOOL&);
  LRESULT OnPresetEdit(WORD, WORD, HWND, BOOL&);
  LRESULT OnNewPreset(WORD, WORD, HWND, BOOL&);
  LRESULT OnSavePreset(WORD, WORD, HWND, BOOL&);
  LRESULT OnDeletePreset(WORD, WORD, HWND, BOOL&);
  LRESULT OnChoice(WORD, WORD, HWND, BOOL&);
  LRESULT OnColor(WORD, WORD, HWND, BOOL&);
  LRESULT OnFontImport(WORD, WORD, HWND, BOOL&);
  LRESULT OnFontRemove(WORD, WORD, HWND, BOOL&);
  LRESULT OnFontSelect(WORD, WORD, HWND, BOOL&);
  LRESULT OnFontUse(WORD, WORD, HWND, BOOL&);
  void Preview();
  weasel::UIStyle PreviewStyle() const;
  void ShowPage();
  void RefreshThumbnail();
  void RefreshBackgroundControls();
  void RefreshFonts();
  void SaveBackgroundDraft();
  void LoadBackgroundDraft(int index);
  BackgroundProfile& Draft() { return backgrounds_[active_background_ * 2 + active_modes_[active_background_]]; }
  const BackgroundProfile& Draft() const { return backgrounds_[active_background_ * 2 + active_modes_[active_background_]]; }
  AppearancePreset CurrentPreset(const std::wstring& name, const std::wstring& id);
  void LoadPreset(const AppearancePreset& preset);
  void RefreshPresets(const std::wstring& selected_id = {});
  bool EditFraming(const std::wstring& source, bool new_source);
  bool ImportSkin(const std::wstring& source);
  int& ColorValue(int index);
  bool ImportBackgrounds(std::array<BackgroundProfile, 4>& profiles);
  UIStyleSettings* settings_;
  weasel::UI preview_;
  AppearancePreviewViewport preview_viewport_;
  weasel::UIStyle appearance_;
  std::wstring path_, crop_source_;
  std::array<BackgroundProfile, 4> backgrounds_;
  std::array<std::wstring, 2> initial_images_;
  weasel::OperationNotice applied_notice_ = weasel::OperationNotice::AppearanceApplied;
  std::array<int, 2> active_modes_ = {0, 0};
  std::vector<AppearancePreset> presets_;
  std::wstring selected_preset_;
  int active_background_ = 0;
  int active_page_ = 0;
  std::unique_ptr<Gdiplus::Bitmap> thumbnail_;
  std::vector<std::filesystem::path> temporary_files_, font_files_;
  std::vector<std::vector<std::wstring>> font_families_;
  HBRUSH background_ = nullptr;
  HBRUSH surface_ = nullptr;
  HWND color_picker_ = nullptr;
  bool loaded_ = false, imported_ = false;
  bool color_preview_pending_ = false;
  ULONG_PTR gdiplus_ = 0;
};
