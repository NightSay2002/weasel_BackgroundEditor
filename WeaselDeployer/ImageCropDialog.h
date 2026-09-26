#pragma once
#include "UIStyleSettings.h"
#include "AppearancePreview.h"
#include <gdiplus.h>
#include <wtl/atlgdi.h>
#include <memory>
#include <algorithm>
#include <filesystem>
#include <cmath>

class CropCanvas : public CWindowImpl<CropCanvas> {
 public:
  DECLARE_WND_CLASS_EX(L"WeaselImageCropCanvas", CS_HREDRAW | CS_VREDRAW, 0)
  BEGIN_MSG_MAP(CropCanvas)
    MESSAGE_HANDLER(WM_PAINT, OnPaint)
    MESSAGE_HANDLER(WM_ERASEBKGND, OnErase)
    MESSAGE_HANDLER(WM_LBUTTONDOWN, OnDown)
    MESSAGE_HANDLER(WM_MOUSEMOVE, OnMove)
    MESSAGE_HANDLER(WM_LBUTTONUP, OnUp)
    MESSAGE_HANDLER(WM_CAPTURECHANGED, OnCapture)
    MESSAGE_HANDLER(WM_MOUSEWHEEL, OnWheel)
    MESSAGE_HANDLER(WM_KEYDOWN, OnKey)
    MESSAGE_HANDLER(WM_GETDLGCODE, OnCode)
    MESSAGE_HANDLER(WM_SETCURSOR, OnCursor)
  END_MSG_MAP()
  bool Load(const std::wstring& path, bool horizontal, BackgroundFraming framing) {
    image_.reset(Gdiplus::Bitmap::FromFile(path.c_str()));
    if (!image_ || image_->GetLastStatus() != Gdiplus::Ok || !image_->GetWidth() ||
        !image_->GetHeight() ||
        static_cast<ULONGLONG>(image_->GetWidth()) * image_->GetHeight() > 32000000)
      return false;
    horizontal_ = horizontal; framing_ = framing; Clamp(); Changed(); return true;
  }
  BackgroundFraming Framing() const { return framing_; }
  void Reset() { framing_ = {}; Clamp(); Changed(); }
  void Zoom(double zoom) { framing_.zoom = std::clamp(zoom, 1.0, 5.0); Clamp(); Changed(); }
  bool Export(const std::wstring& path) {
    if (!image_) return false;
    const int w = horizontal_ ? 1280 : 480, h = horizontal_ ? 256 : 960;
    Gdiplus::Bitmap output(w, h, PixelFormat32bppARGB);
    const auto crop = Selection();
    {
      Gdiplus::Graphics g(&output);
      g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
      g.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
      Gdiplus::ImageAttributes attributes; attributes.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
      if (g.DrawImage(image_.get(), Gdiplus::Rect(0, 0, w, h),
          crop.X, crop.Y, crop.Width, crop.Height, Gdiplus::UnitPixel, &attributes) != Gdiplus::Ok)
        return false;
    }
    const CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    return output.Save(path.c_str(), &png) == Gdiplus::Ok;
  }
 private:
  double Aspect() const { return horizontal_ ? 5.0 : 0.5; }
  Gdiplus::RectF Selection() const {
    const double w = (std::min)(static_cast<double>(image_->GetWidth()),
                               image_->GetHeight() * Aspect()) / framing_.zoom;
    const double h = w / Aspect();
    return Gdiplus::RectF(static_cast<float>(framing_.x * image_->GetWidth() - w / 2),
                          static_cast<float>(framing_.y * image_->GetHeight() - h / 2),
                          static_cast<float>(w), static_cast<float>(h));
  }
  CRect Frame() {
    CRect client; GetClientRect(&client);
    const double w = (std::min)((client.Width() - 48.0), (client.Height() - 48.0) * Aspect());
    const int width = (std::max)(2, static_cast<int>(w));
    const int height = (std::max)(2, static_cast<int>(w / Aspect()));
    return CRect((client.Width() - width) / 2, (client.Height() - height) / 2,
                 (client.Width() + width) / 2, (client.Height() + height) / 2);
  }
  void Clamp() {
    framing_.zoom = std::clamp(framing_.zoom, 1.0, 5.0);
    const auto crop = Selection();
    const double x = (std::min)(0.5, static_cast<double>(crop.Width) / image_->GetWidth() / 2);
    const double y = (std::min)(0.5, static_cast<double>(crop.Height) / image_->GetHeight() / 2);
    framing_.x = std::clamp(framing_.x, x, 1 - x);
    framing_.y = std::clamp(framing_.y, y, 1 - y);
  }
  void Changed() { Invalidate(FALSE); ::PostMessage(GetParent(), WM_APP + 62, 0, 0); }
  CPoint Point(LPARAM lp) { return CPoint(static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))); }
  LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&) {
    CPaintDC dc(m_hWnd); CRect rc; GetClientRect(&rc);
    if (rc.IsRectEmpty()) return 0;
    Gdiplus::Bitmap buffer(rc.Width(), rc.Height(), PixelFormat32bppPARGB);
    Gdiplus::Graphics g(&buffer); g.Clear(Gdiplus::Color(255, 32, 45, 46));
    if (image_) {
      const auto crop = Selection(); const CRect frame = Frame();
      const float scale = frame.Width() / crop.Width;
      const Gdiplus::RectF destination(frame.left - crop.X * scale, frame.top - crop.Y * scale,
                                       image_->GetWidth() * scale, image_->GetHeight() * scale);
      g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
      g.DrawImage(image_.get(), destination);
      Gdiplus::Region outside(Gdiplus::Rect(0, 0, rc.Width(), rc.Height()));
      outside.Exclude(Gdiplus::Rect(frame.left, frame.top, frame.Width(), frame.Height()));
      Gdiplus::SolidBrush shade(Gdiplus::Color(170, 15, 25, 26)); g.FillRegion(&shade, &outside);
      Gdiplus::Pen line(Gdiplus::Color(255, 255, 249, 224), 2.0f);
      g.DrawRectangle(&line, frame.left, frame.top, frame.Width(), frame.Height());
      Gdiplus::Pen grid(Gdiplus::Color(100, 255, 255, 255), 1.0f);
      for (int i = 1; i < 3; ++i) {
        const int x = frame.left + frame.Width() * i / 3, y = frame.top + frame.Height() * i / 3;
        g.DrawLine(&grid, x, frame.top, x, frame.bottom);
        g.DrawLine(&grid, frame.left, y, frame.right, y);
      }
    }
    Gdiplus::Graphics screen(dc); screen.DrawImage(&buffer, 0, 0); return 0;
  }
  LRESULT OnErase(UINT, WPARAM, LPARAM, BOOL&) { return 1; }
  LRESULT OnDown(UINT, WPARAM, LPARAM lp, BOOL&) {
    if (!image_) return 0;
    SetFocus(); start_ = Point(lp); drag_start_ = framing_; dragging_ = true; SetCapture(); return 0;
  }
  LRESULT OnMove(UINT, WPARAM, LPARAM lp, BOOL&) {
    if (!dragging_) return 0;
    const auto point = Point(lp); const auto crop = Selection(); const auto frame = Frame();
    framing_.x = drag_start_.x - (point.x - start_.x) * crop.Width / frame.Width() / image_->GetWidth();
    framing_.y = drag_start_.y - (point.y - start_.y) * crop.Height / frame.Height() / image_->GetHeight();
    Clamp(); Changed(); return 0;
  }
  LRESULT OnUp(UINT, WPARAM, LPARAM, BOOL&) {
    if (dragging_) { dragging_ = false; ReleaseCapture(); } return 0;
  }
  LRESULT OnCapture(UINT, WPARAM, LPARAM, BOOL&) { dragging_ = false; return 0; }
  LRESULT OnWheel(UINT, WPARAM wp, LPARAM, BOOL&) {
    Zoom(framing_.zoom * std::pow(1.1, static_cast<short>(HIWORD(wp)) / 120.0)); return 0;
  }
  LRESULT OnCode(UINT, WPARAM, LPARAM, BOOL&) { return DLGC_WANTARROWS; }
  LRESULT OnCursor(UINT, WPARAM, LPARAM, BOOL&) { ::SetCursor(::LoadCursor(nullptr, IDC_SIZEALL)); return TRUE; }
  LRESULT OnKey(UINT, WPARAM key, LPARAM, BOOL& handled) {
    const double step = (::GetKeyState(VK_SHIFT) & 0x8000) ? 0.05 : 0.01;
    if (key == VK_LEFT) framing_.x += step;
    else if (key == VK_RIGHT) framing_.x -= step;
    else if (key == VK_UP) framing_.y += step;
    else if (key == VK_DOWN) framing_.y -= step;
    else { handled = FALSE; return 0; }
    Clamp(); Changed(); return 0;
  }
  std::unique_ptr<Gdiplus::Bitmap> image_;
  BackgroundFraming framing_, drag_start_;
  CPoint start_;
  bool dragging_ = false, horizontal_ = false;
};

class ImageCropDialog : public CDialogImpl<ImageCropDialog> {
 public:
  enum { IDD = 601 };
  ImageCropDialog(const std::wstring& path, bool horizontal, BackgroundFraming framing,
                  bool separate_preedit_background, const weasel::UIStyle& style)
      : path_(path), horizontal_(horizontal), framing(framing), style_(style) {
    style_.separate_preedit_background = separate_preedit_background;
  }
  BackgroundFraming framing;
  std::wstring result;
  BEGIN_MSG_MAP(ImageCropDialog)
    MESSAGE_HANDLER(WM_INITDIALOG, OnInit)
    MESSAGE_HANDLER(WM_APP + 62, OnUpdate)
    MESSAGE_HANDLER(WM_TIMER, OnTimer)
    MESSAGE_HANDLER(WM_HSCROLL, OnZoom)
    MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
    MESSAGE_HANDLER(WM_MOVE, OnMove)
    MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
    MESSAGE_HANDLER(WM_CLOSE, OnClose)
    MESSAGE_HANDLER(WM_CTLCOLORDLG, OnColor)
    MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColor)
    MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
    COMMAND_HANDLER(706, CBN_SELCHANGE, OnSample)
    COMMAND_ID_HANDLER(702, OnReset)
    COMMAND_ID_HANDLER(IDOK, OnOK)
    COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
  END_MSG_MAP()
 private:
  void PositionPreview() {
    if (!ready_) return;
    auto style = style_;
    // Keep crop preview tied to the mode selected when this dialog opened.
    style.separate_preedit_background = style_.separate_preedit_background;
    style.background_image = current_;
    style.background_image_mode = weasel::UIStyle::IMAGE_FILL;
    style.layout_type = horizontal_ ? weasel::UIStyle::LAYOUT_HORIZONTAL : weasel::UIStyle::LAYOUT_VERTICAL;
    RenderAppearancePreview(preview_, style, m_hWnd, GetDlgItem(704),
                             AppearanceSample(CComboBox(GetDlgItem(706)).GetCurSel() == 1));
  }
  bool UpdateImage() {
    const std::wstring target = temporary_[next_];
    if (!canvas_.Export(target)) {
      SetDlgItemText(703, L"無法產生預覽，請重試。"); return false;
    }
    next_ = 1 - next_; current_ = target; dirty_ = false;
    SetDlgItemText(703, horizontal_ ? L"橫排固定 1280 × 256 px" : L"直排固定 480 × 960 px");
    PositionPreview(); return true;
  }
  LRESULT OnInit(UINT, WPARAM, LPARAM, BOOL&) {
    background_ = ::CreateSolidBrush(RGB(246, 245, 241));
    CRect rc; ::GetWindowRect(GetDlgItem(700), &rc); ScreenToClient(&rc);
    ::DestroyWindow(GetDlgItem(700));
    canvas_.Create(m_hWnd, rc, L"拖曳圖片以調整構圖", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 700);
    if (!canvas_.Load(path_, horizontal_, framing)) { EndDialog(IDCANCEL); return TRUE; }
    CTrackBarCtrl zoom(GetDlgItem(701)); zoom.SetRange(100, 500);
    CComboBox sample(GetDlgItem(706)); sample.AddString(L"打字候選"); sample.AddString(L"下一字聯想"); sample.SetCurSel(0);
    wchar_t folder[MAX_PATH], guid[40]; GUID id;
    const DWORD length = ::GetTempPathW(MAX_PATH, folder);
    if (!length || length >= MAX_PATH || FAILED(CoCreateGuid(&id))) { EndDialog(IDCANCEL); return TRUE; }
    StringFromGUID2(id, guid, 40);
    for (int i = 0; i < 2; ++i)
      temporary_[i] = (std::filesystem::path(folder) /
          (L"weasel-frame-" + std::wstring(guid) + L"-" + std::to_wstring(i) + L".png")).wstring();
    preview_.InServer() = true; preview_.style() = style_; preview_.CreatePreview(GetDlgItem(704));
    preview_viewport_.Attach(GetDlgItem(704), preview_);
    CenterWindow(GetParent()); ready_ = true;
    UpdateImage();
    SetTimer(1, 80); return TRUE;
  }
  LRESULT OnUpdate(UINT, WPARAM, LPARAM, BOOL&) {
    if (!ready_) return 0;
    dirty_ = true;
    const int zoom = static_cast<int>(std::round(canvas_.Framing().zoom * 100));
    CTrackBarCtrl(GetDlgItem(701)).SetPos(zoom);
    const auto text = L"縮放 " + std::to_wstring(zoom) + L"%";
    SetDlgItemText(705, text.c_str()); return 0;
  }
  LRESULT OnTimer(UINT, WPARAM wp, LPARAM, BOOL&) {
    if (wp == 1 && ready_) {
      if (dirty_) UpdateImage();
    }
    return 0;
  }
  LRESULT OnZoom(UINT, WPARAM, LPARAM, BOOL&) {
    canvas_.Zoom(CTrackBarCtrl(GetDlgItem(701)).GetPos() / 100.0); return 0;
  }
  LRESULT OnReset(WORD, WORD, HWND, BOOL&) { canvas_.Reset(); return 0; }
  LRESULT OnSample(WORD, WORD, HWND, BOOL&) { PositionPreview(); return 0; }
  LRESULT OnActivate(UINT, WPARAM wp, LPARAM, BOOL& handled) {
    if (LOWORD(wp) != WA_INACTIVE && ready_) PositionPreview();
    handled = FALSE; return 0;
  }
  LRESULT OnMove(UINT, WPARAM, LPARAM, BOOL& handled) { PositionPreview(); handled = FALSE; return 0; }
  LRESULT OnColor(UINT, WPARAM wp, LPARAM, BOOL&) {
    ::SetTextColor(reinterpret_cast<HDC>(wp), RGB(31, 57, 60));
    ::SetBkColor(reinterpret_cast<HDC>(wp), RGB(246, 245, 241));
    return reinterpret_cast<LRESULT>(background_);
  }
  LRESULT OnDrawItem(UINT, WPARAM, LPARAM lp, BOOL&) {
    const auto* item = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
    HBRUSH white = ::CreateSolidBrush(RGB(255, 255, 253));
    ::FillRect(item->hDC, &item->rcItem, white); ::DeleteObject(white);
    preview_viewport_.Draw(item->hDC, item->rcItem); return TRUE;
  }
  LRESULT OnOK(WORD, WORD, HWND, BOOL&) {
    if (!UpdateImage()) return 0;
    result = current_; framing = canvas_.Framing(); EndDialog(IDOK); return 0;
  }
  LRESULT OnCancel(WORD, WORD, HWND, BOOL&) { EndDialog(IDCANCEL); return 0; }
  LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL&) { EndDialog(IDCANCEL); return 0; }
  LRESULT OnDestroy(UINT, WPARAM, LPARAM, BOOL&) {
    ready_ = false; KillTimer(1); preview_.Destroy(true);
    for (const auto& path : temporary_) {
      if (!path.empty() && path != result) { std::error_code error; std::filesystem::remove(path, error); }
    }
    if (background_) ::DeleteObject(background_);
    return 0;
  }
  std::wstring path_, current_, temporary_[2];
  bool horizontal_, ready_ = false, dirty_ = true;
  int next_ = 0;
  HBRUSH background_ = nullptr;
  CropCanvas canvas_;
  weasel::UI preview_;
  AppearancePreviewViewport preview_viewport_;
  weasel::UIStyle style_;
};
