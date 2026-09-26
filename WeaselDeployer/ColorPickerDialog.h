#pragma once
#include <gdiplus.h>
#include <dwmapi.h>
#include <wtl/atlgdi.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

#pragma comment(lib, "dwmapi.lib")

namespace weasel_color {
constexpr COLORREF background = RGB(246, 245, 241);
constexpr COLORREF foreground = RGB(31, 57, 60);
constexpr COLORREF field = RGB(232, 236, 227);
constexpr UINT changed = WM_APP + 70;
constexpr UINT sampled = WM_APP + 71;
constexpr UINT sample_preview = WM_APP + 72;

struct Hsv {
  double h = 0, s = 0, v = 0;
  COLORREF Rgb() const {
    const double sector = std::fmod(h, 360.0) / 60.0;
    const double c = v * s, x = c * (1 - std::abs(std::fmod(sector, 2.0) - 1));
    double r = 0, g = 0, b = 0;
    if (sector < 1) { r = c; g = x; }
    else if (sector < 2) { r = x; g = c; }
    else if (sector < 3) { g = c; b = x; }
    else if (sector < 4) { g = x; b = c; }
    else if (sector < 5) { r = x; b = c; }
    else { r = c; b = x; }
    const double m = v - c;
    return RGB(static_cast<int>(std::round((r + m) * 255)),
               static_cast<int>(std::round((g + m) * 255)),
               static_cast<int>(std::round((b + m) * 255)));
  }
  void Set(COLORREF rgb) {
    const double r = GetRValue(rgb) / 255.0, g = GetGValue(rgb) / 255.0;
    const double b = GetBValue(rgb) / 255.0;
    const double hi = (std::max)({r, g, b}), lo = (std::min)({r, g, b});
    const double delta = hi - lo;
    v = hi; s = hi == 0 ? 0 : delta / hi;
    // Keep the hue when editing grey/black so dragging saturation is useful.
    if (delta == 0) return;
    if (hi == r) h = 60 * std::fmod((g - b) / delta, 6.0);
    else if (hi == g) h = 60 * ((b - r) / delta + 2);
    else h = 60 * ((r - g) / delta + 4);
    if (h < 0) h += 360;
  }
};

inline Gdiplus::Color PaintColor(COLORREF color) {
  return Gdiplus::Color(255, GetRValue(color), GetGValue(color), GetBValue(color));
}

inline void Checker(Gdiplus::Graphics& g, const CRect& r) {
  for (int y = r.top; y < r.bottom; y += 6)
    for (int x = r.left; x < r.right; x += 6) {
      Gdiplus::SolidBrush brush(((x - r.left) / 6 + (y - r.top) / 6) % 2 ?
          Gdiplus::Color(255, 195, 201, 198) : Gdiplus::Color(255, 245, 247, 244));
      g.FillRectangle(&brush, x, y, (std::min)(6, static_cast<int>(r.right - x)),
                       (std::min)(6, static_cast<int>(r.bottom - y)));
    }
}

inline void Rounded(Gdiplus::GraphicsPath& path, Gdiplus::RectF r, float radius) {
  const float d = radius * 2;
  path.AddArc(r.X, r.Y, d, d, 180, 90);
  path.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
  path.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
  path.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
  path.CloseFigure();
}

class Gradient : public CWindowImpl<Gradient> {
 public:
  DECLARE_WND_CLASS_EX(L"WeaselColorGradient", CS_HREDRAW | CS_VREDRAW, 0)
  Hsv* hsv = nullptr;
  bool hue = false;
  bool opacity = false;
  double* alpha = nullptr;
  BEGIN_MSG_MAP(Gradient)
    MESSAGE_HANDLER(WM_PAINT, OnPaint)
    MESSAGE_HANDLER(WM_ERASEBKGND, OnErase)
    MESSAGE_HANDLER(WM_LBUTTONDOWN, OnDown)
    MESSAGE_HANDLER(WM_MOUSEMOVE, OnMove)
    MESSAGE_HANDLER(WM_LBUTTONUP, OnUp)
    MESSAGE_HANDLER(WM_CAPTURECHANGED, OnCapture)
    MESSAGE_HANDLER(WM_CANCELMODE, OnCancelDrag)
    MESSAGE_HANDLER(WM_TIMER, OnDragTimer)
    MESSAGE_HANDLER(WM_KEYDOWN, OnKey)
    MESSAGE_HANDLER(WM_GETDLGCODE, OnCode)
    MESSAGE_HANDLER(WM_SETFOCUS, OnFocus)
    MESSAGE_HANDLER(WM_KILLFOCUS, OnFocus)
  END_MSG_MAP()
 private:
  bool dragging_ = false;
  bool change_pending_ = false;
  std::unique_ptr<Gdiplus::Bitmap> gradient_, frame_;
  COLORREF gradient_color_ = CLR_INVALID;
  double painted_x_ = -1, painted_y_ = -1;
  COLORREF GradientColor() const {
    return hue ? 0 : opacity ? hsv->Rgb() : Hsv{hsv->h, 1, 1}.Rgb();
  }
  double MarkerX() const { return opacity ? *alpha : hue ? hsv->h / 360 : hsv->s; }
  double MarkerY() const { return hue || opacity ? 0 : 1 - hsv->v; }
  CRect Area() {
    CRect r; GetClientRect(&r); r.DeflateRect(5, 5); return r;
  }
  void Changed() {
    Invalidate(FALSE);
    // Do not run edit-control/preview notifications inside a captured mouse event.
    if (!change_pending_) {
      change_pending_ = true;
      ::PostMessage(GetParent(), changed, reinterpret_cast<WPARAM>(m_hWnd), 0);
    }
  }
 public:
  void AcknowledgeChange() { change_pending_ = false; }
  bool HasPendingChange() const { return change_pending_; }
  void UpdateFeedback() {
    if (frame_ && gradient_color_ == GradientColor() &&
        painted_x_ == MarkerX() && painted_y_ == MarkerY()) return;
    Invalidate(FALSE); UpdateWindow();
  }
 private:
  void Pick(LPARAM lp) {
    const CRect r = Area();
    const double x = std::clamp((static_cast<short>(LOWORD(lp)) - r.left) /
                                static_cast<double>((std::max)(1, r.Width() - 1)), 0.0, 1.0);
    const double y = std::clamp((static_cast<short>(HIWORD(lp)) - r.top) /
                                static_cast<double>((std::max)(1, r.Height() - 1)), 0.0, 1.0);
    if (opacity) {
      if (*alpha == x) return;
      *alpha = x;
    } else if (hue) {
      if (hsv->h == x * 360) return;
      hsv->h = x * 360;
    } else {
      if (hsv->s == x && hsv->v == 1 - y) return;
      hsv->s = x; hsv->v = 1 - y;
    }
    Changed();
  }
  LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&) {
    CPaintDC dc(m_hWnd); CRect client; GetClientRect(&client);
    if (client.IsRectEmpty()) return 0;
    if (!frame_ || frame_->GetWidth() != static_cast<UINT>(client.Width()) ||
        frame_->GetHeight() != static_cast<UINT>(client.Height())) {
      frame_ = std::make_unique<Gdiplus::Bitmap>(client.Width(), client.Height(), PixelFormat32bppPARGB);
      gradient_ = std::make_unique<Gdiplus::Bitmap>(client.Width(), client.Height(), PixelFormat32bppPARGB);
      gradient_color_ = CLR_INVALID;
    }
    const CRect r = Area();
    const COLORREF base = GradientColor();
    // Moving a marker reuses the gradient and both pixel buffers.
    if (gradient_color_ != base) {
      Gdiplus::Graphics g(gradient_.get()); g.Clear(PaintColor(background));
      Gdiplus::GraphicsPath shape;
      Rounded(shape, Gdiplus::RectF(static_cast<float>(r.left), static_cast<float>(r.top),
              static_cast<float>(r.Width()), static_cast<float>(r.Height())), hue || opacity ? r.Height() / 2.0f : 3.0f);
      g.SetClip(&shape);
      if (opacity) {
        Checker(g, r);
        const auto rgb = hsv->Rgb();
        Gdiplus::LinearGradientBrush fade(Gdiplus::Point(r.left, r.top),
            Gdiplus::Point(r.right - 1, r.top),
            Gdiplus::Color(0, GetRValue(rgb), GetGValue(rgb), GetBValue(rgb)), PaintColor(rgb));
        g.FillRectangle(&fade, r.left, r.top, r.Width(), r.Height());
      } else if (hue) {
        for (int x = 0; x < r.Width(); ++x) {
          const Hsv color = {360.0 * x / (std::max)(1, r.Width() - 1), 1, 1};
          Gdiplus::SolidBrush brush(PaintColor(color.Rgb()));
          g.FillRectangle(&brush, r.left + x, r.top, 1, r.Height());
        }
      } else {
        const Hsv color = {hsv->h, 1, 1};
        Gdiplus::LinearGradientBrush white(
            Gdiplus::Point(r.left, r.top), Gdiplus::Point(r.right - 1, r.top),
            Gdiplus::Color::White, PaintColor(color.Rgb()));
        g.FillRectangle(&white, r.left, r.top, r.Width(), r.Height());
        Gdiplus::LinearGradientBrush black(
            Gdiplus::Point(r.left, r.top), Gdiplus::Point(r.left, r.bottom - 1),
            Gdiplus::Color(0, 0, 0, 0), Gdiplus::Color::Black);
        g.FillRectangle(&black, r.left, r.top, r.Width(), r.Height());
      }
      gradient_color_ = base;
    }
    {
      Gdiplus::Graphics g(frame_.get());
      g.DrawImage(gradient_.get(), 0, 0);
      g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
      const float x = static_cast<float>(r.left + MarkerX() * (r.Width() - 1));
      const float y = static_cast<float>(r.top + MarkerY() * (r.Height() - 1));
      Gdiplus::Pen dark(Gdiplus::Color(210, 10, 10, 20), 4);
      Gdiplus::Pen light(Gdiplus::Color::White, 2);
      if (hue || opacity) {
        Gdiplus::SolidBrush handle(Gdiplus::Color::White);
        Gdiplus::GraphicsPath thumb;
        Rounded(thumb, Gdiplus::RectF(x - 3, static_cast<float>(r.top - 3),
                6.0f, static_cast<float>(r.Height() + 6)), 3);
        g.FillPath(&handle, &thumb);
        g.DrawPath(&dark, &thumb);
        g.DrawPath(&light, &thumb);
      } else {
        g.DrawEllipse(&dark, x - 4, y - 4, 8.0f, 8.0f);
        g.DrawEllipse(&light, x - 4, y - 4, 8.0f, 8.0f);
      }
    }
    painted_x_ = MarkerX(); painted_y_ = MarkerY();
    Gdiplus::Graphics screen(dc); screen.DrawImage(frame_.get(), 0, 0);
    return 0;
  }
  LRESULT OnErase(UINT, WPARAM, LPARAM, BOOL&) { return 1; }
  LRESULT OnDown(UINT, WPARAM, LPARAM lp, BOOL&) {
    SetFocus(); dragging_ = true; SetCapture();
    if (::GetCapture() == m_hWnd) { SetTimer(1, 16); Pick(lp); }
    else dragging_ = false;
    return 0;
  }
  LRESULT OnMove(UINT, WPARAM wp, LPARAM lp, BOOL&) {
    if (dragging_ && (wp & MK_LBUTTON) && ::GetCapture() == m_hWnd) Pick(lp);
    return 0;
  }
  LRESULT OnUp(UINT, WPARAM, LPARAM lp, BOOL&) {
    if (dragging_) Pick(lp);
    StopDragging(); return 0;
  }
  void StopDragging() {
    dragging_ = false; KillTimer(1);
    if (::GetCapture() == m_hWnd) ::ReleaseCapture();
  }
  LRESULT OnCapture(UINT, WPARAM, LPARAM next, BOOL&) {
    if (reinterpret_cast<HWND>(next) != m_hWnd) { dragging_ = false; KillTimer(1); }
    return 0;
  }
  LRESULT OnCancelDrag(UINT, WPARAM, LPARAM, BOOL&) { StopDragging(); return 0; }
  LRESULT OnDragTimer(UINT, WPARAM id, LPARAM, BOOL&) {
    if (id != 1 || !dragging_) return 0;
    if (::GetCapture() != m_hWnd || !(::GetAsyncKeyState(VK_LBUTTON) & 0x8000)) {
      StopDragging(); return 0;
    }
    POINT point;
    if (::GetCursorPos(&point)) {
      ScreenToClient(&point); Pick(MAKELPARAM(point.x, point.y));
    }
    return 0;
  }
  LRESULT OnCode(UINT, WPARAM, LPARAM, BOOL&) { return DLGC_WANTARROWS; }
  LRESULT OnFocus(UINT, WPARAM, LPARAM, BOOL& handled) {
    Invalidate(FALSE); handled = FALSE; return 0;
  }
  LRESULT OnKey(UINT, WPARAM key, LPARAM, BOOL& handled) {
    const double step = (::GetKeyState(VK_SHIFT) & 0x8000) ? 0.1 : 0.01;
    if (key != VK_LEFT && key != VK_RIGHT && key != VK_UP && key != VK_DOWN) {
      handled = FALSE; return 0;
    }
    const int sign = key == VK_RIGHT || key == VK_UP ? 1 : -1;
    if (opacity) *alpha = std::clamp(*alpha + sign * step, 0.0, 1.0);
    else if (hue) hsv->h = std::clamp(hsv->h + sign * step * 360, 0.0, 360.0);
    else if (key == VK_LEFT || key == VK_RIGHT) hsv->s = std::clamp(hsv->s + sign * step, 0.0, 1.0);
    else hsv->v = std::clamp(hsv->v + sign * step, 0.0, 1.0);
    Changed(); return 0;
  }
};

// Read only the pixel under the pointer; no screen image is stored.
// The final click is sampled again without the transparent input window.
class ScreenSampler : public CWindowImpl<ScreenSampler> {
 public:
  DECLARE_WND_CLASS_EX(L"WeaselScreenColorSampler", 0, COLOR_WINDOW)
  POINT point = {};
  HWND receiver = nullptr;
  bool finishing = false;
  void BeginPreview() {
    have_point_ = ::GetCursorPos(&last_point_) != FALSE;
    SetTimer(1, 33);
  }
  BEGIN_MSG_MAP(ScreenSampler)
    MESSAGE_HANDLER(WM_SETCURSOR, OnCursor)
    MESSAGE_HANDLER(WM_LBUTTONDOWN, OnPick)
    MESSAGE_HANDLER(WM_RBUTTONDOWN, OnCancel)
    MESSAGE_HANDLER(WM_KEYDOWN, OnKey)
    MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
    MESSAGE_HANDLER(WM_CLOSE, OnCancel)
    MESSAGE_HANDLER(WM_TIMER, OnPreview)
    MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
  END_MSG_MAP()
 private:
  POINT last_point_ = {};
  bool have_point_ = false;
  void Finish(bool commit) {
    if (finishing) return;
    finishing = true; KillTimer(1); ::GetCursorPos(&point);
    ::PostMessage(receiver, sampled, commit, 0);
  }
  LRESULT OnPreview(UINT, WPARAM id, LPARAM, BOOL&) {
    if (id != 1 || finishing || ::GetForegroundWindow() != m_hWnd) return 0;
    POINT cursor;
    if (!::GetCursorPos(&cursor) ||
        (have_point_ && cursor.x == last_point_.x && cursor.y == last_point_.y)) return 0;
    last_point_ = cursor; have_point_ = true;
    HDC screen = ::GetDC(nullptr);
    if (screen) {
      const COLORREF color = ::GetPixel(screen, cursor.x, cursor.y);
      ::ReleaseDC(nullptr, screen);
      if (color != CLR_INVALID) ::PostMessage(receiver, sample_preview, color, 0);
    }
    return 0;
  }
  LRESULT OnDestroy(UINT, WPARAM, LPARAM, BOOL&) { KillTimer(1); return 0; }
  LRESULT OnCursor(UINT, WPARAM, LPARAM, BOOL&) { ::SetCursor(::LoadCursor(nullptr, IDC_CROSS)); return TRUE; }
  LRESULT OnPick(UINT, WPARAM, LPARAM, BOOL&) { Finish(true); return 0; }
  LRESULT OnCancel(UINT, WPARAM, LPARAM, BOOL&) { Finish(false); return 0; }
  LRESULT OnKey(UINT, WPARAM key, LPARAM, BOOL&) { if (key == VK_ESCAPE) Finish(false); return 0; }
  LRESULT OnActivate(UINT, WPARAM wp, LPARAM, BOOL& handled) {
    if (LOWORD(wp) == WA_INACTIVE) Finish(false);
    handled = FALSE; return 0;
  }
};
}

class ColorPickerDialog : public CDialogImpl<ColorPickerDialog> {
 public:
  enum { IDD = 602 };
  ColorPickerDialog(unsigned initial, const wchar_t* title)
      : title_(title), color_(initial & 0xffffff), alpha_((initial >> 24) / 255.0) { hsv_.Set(color_); }
  std::function<void(unsigned)> on_change;
  std::function<void(HWND)> on_window;
  BEGIN_MSG_MAP(ColorPickerDialog)
    MESSAGE_HANDLER(WM_INITDIALOG, OnInit)
    MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
    MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
    MESSAGE_HANDLER(WM_SHOWWINDOW, OnShow)
    MESSAGE_HANDLER(WM_TIMER, OnReady)
    MESSAGE_HANDLER(WM_PAINT, OnPaint)
    MESSAGE_HANDLER(WM_CTLCOLORDLG, OnControlColor)
    MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnControlColor)
    MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnControlColor)
    MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
    MESSAGE_HANDLER(WM_CLOSE, OnClose)
    MESSAGE_HANDLER(weasel_color::changed, OnChange)
    MESSAGE_HANDLER(weasel_color::sampled, OnSampled)
    MESSAGE_HANDLER(weasel_color::sample_preview, OnSamplePreview)
    COMMAND_HANDLER(712, EN_CHANGE, OnHex)
    COMMAND_HANDLER(719, EN_CHANGE, OnOpacity)
    COMMAND_ID_HANDLER(713, OnEyedropper)
    COMMAND_ID_HANDLER(IDOK, OnOK)
    COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
  END_MSG_MAP()
 private:
  weasel_color::Hsv hsv_;
  weasel_color::Gradient square_, hue_, opacity_;
  weasel_color::ScreenSampler sampler_;
  std::wstring title_;
  COLORREF color_;
  COLORREF before_sample_color_ = 0;
  weasel_color::Hsv before_sample_hsv_;
  double alpha_;
  HBRUSH brush_ = nullptr;
  HBRUSH field_brush_ = nullptr;
  HFONT mono_ = nullptr;
  bool editing_ = false, valid_ = true, alpha_valid_ = true;
  bool frame_pending_ = false, border_valid_ = true;
  bool swatch_initialized_ = false, color_notified_ = false;
  unsigned swatch_color_ = 0, notified_color_ = 0;

  void SetTextIfChanged(int id, const wchar_t* text) {
    wchar_t current[128]; GetDlgItemText(id, current, 128);
    if (wcscmp(current, text) != 0) SetDlgItemText(id, text);
  }
  void CancelPendingFrame() {
    KillTimer(2); frame_pending_ = false;
    for (auto* gradient : {&square_, &hue_, &opacity_}) gradient->AcknowledgeChange();
  }
  void FlushFrame() {
    CancelPendingFrame();
    alpha_valid_ = true; color_ = hsv_.Rgb(); Refresh();
  }

  void Refresh(bool text = true) {
    for (auto* gradient : {&square_, &hue_, &opacity_}) gradient->UpdateFeedback();
    if (text) {
      wchar_t hex[8]; swprintf_s(hex, L"#%02X%02X%02X", GetRValue(color_), GetGValue(color_), GetBValue(color_));
      editing_ = true; SetTextIfChanged(712, hex); editing_ = false; valid_ = true;
    }
    if (!editing_) {
      wchar_t percent[8]; swprintf_s(percent, L"%d", static_cast<int>(std::round(alpha_ * 100)));
      editing_ = true; SetTextIfChanged(719, percent); editing_ = false;
    }
    const bool enable = valid_ && alpha_valid_;
    if ((::IsWindowEnabled(GetDlgItem(IDOK)) != FALSE) != enable)
      ::EnableWindow(GetDlgItem(IDOK), enable);
    SetTextIfChanged(715, sampler_.IsWindow() && !sampler_.finishing ? L"移動預覽；點擊取色；Esc／右鍵取消" :
        !alpha_valid_ ? L"不透明度請輸入 0 至 100" :
        valid_ ? L"0% 全透明；100% 不透明。即時預覽。" : L"請輸入 6 位色碼，例如 #4C7CEE");
    const unsigned rgba = color_ | (static_cast<unsigned>(std::round(alpha_ * 255)) << 24);
    if (!swatch_initialized_ || swatch_color_ != rgba) {
      swatch_initialized_ = true; swatch_color_ = rgba;
      ::InvalidateRect(GetDlgItem(716), nullptr, FALSE);
    }
    if (border_valid_ != valid_) {
      border_valid_ = valid_;
      CRect input, button;
      ::GetWindowRect(GetDlgItem(712), &input); ScreenToClient(&input);
      ::GetWindowRect(GetDlgItem(713), &button); ScreenToClient(&button);
      input.InflateRect(7, 7); input.right = button.right + 5;
      InvalidateRect(input, FALSE);
    }
    if (on_change && valid_ && alpha_valid_ && (!color_notified_ || notified_color_ != rgba)) {
      color_notified_ = true; notified_color_ = rgba; on_change(rgba);
    }
  }
  LRESULT OnInit(UINT, WPARAM, LPARAM, BOOL&) {
    brush_ = ::CreateSolidBrush(weasel_color::background);
    field_brush_ = ::CreateSolidBrush(weasel_color::field);
    SetDlgItemText(714, title_.c_str());
    for (auto pair : {std::make_pair(710, &square_), std::make_pair(711, &hue_), std::make_pair(717, &opacity_)}) {
      CRect rc; ::GetWindowRect(GetDlgItem(pair.first), &rc); ScreenToClient(&rc);
      ::DestroyWindow(GetDlgItem(pair.first));
      pair.second->hsv = &hsv_; pair.second->hue = pair.first == 711;
      pair.second->opacity = pair.first == 717; pair.second->alpha = &alpha_;
      pair.second->Create(m_hWnd, rc, pair.first == 710 ? L"飽和度及明度" : pair.first == 711 ? L"色相" : L"不透明度",
                           WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, pair.first);
      pair.second->SetWindowPos(GetDlgItem(pair.first == 710 ? 714 : pair.first == 711 ? 710 : 711),
                                0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    LOGFONT font = {}; ::GetObject(GetFont(), sizeof(font), &font);
    wcscpy_s(font.lfFaceName, L"Consolas"); mono_ = ::CreateFontIndirect(&font);
    ::SendMessage(GetDlgItem(712), WM_SETFONT, reinterpret_cast<WPARAM>(mono_), TRUE);
    ::SendMessage(GetDlgItem(712), EM_SETLIMITTEXT, 7, 0);
    ::SendMessage(GetDlgItem(712), EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(3, 3));
    CRect owner, window; ::GetWindowRect(GetParent(), &owner); GetWindowRect(&window);
    MONITORINFO monitor = {sizeof(monitor)};
    ::GetMonitorInfo(::MonitorFromWindow(GetParent(), MONITOR_DEFAULTTONEAREST), &monitor);
    const int x = std::clamp(static_cast<int>(owner.left + 24), static_cast<int>(monitor.rcWork.left),
        static_cast<int>((std::max)(monitor.rcWork.left, monitor.rcWork.right - window.Width())));
    const int y = std::clamp(static_cast<int>(owner.top + 28), static_cast<int>(monitor.rcWork.top),
        static_cast<int>((std::max)(monitor.rcWork.top, monitor.rcWork.bottom - window.Height())));
    SetWindowPos(nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    if (on_window) on_window(m_hWnd);
    Refresh(); square_.SetFocus(); return FALSE;
  }
  LRESULT OnActivate(UINT, WPARAM, LPARAM, BOOL& handled) {
    if (on_window) on_window(m_hWnd);
    SetTimer(1, 60);
    handled = FALSE; return 0;
  }
  LRESULT OnShow(UINT, WPARAM visible, LPARAM, BOOL& handled) {
    if (visible) SetTimer(1, 60);
    handled = FALSE; return 0;
  }
  LRESULT OnReady(UINT, WPARAM id, LPARAM, BOOL&) {
    if (id == 2) { FlushFrame(); return 0; }
    if (id == 1) {
      KillTimer(1);
      if (on_window) on_window(m_hWnd);
    }
    return 0;
  }
  LRESULT OnDestroy(UINT, WPARAM, LPARAM, BOOL&) {
    KillTimer(1); KillTimer(2);
    if (sampler_.IsWindow()) sampler_.DestroyWindow();
    if (on_window) on_window(nullptr);
    if (mono_) ::DeleteObject(mono_);
    if (brush_) ::DeleteObject(brush_);
    if (field_brush_) ::DeleteObject(field_brush_);
    return 0;
  }
  LRESULT OnControlColor(UINT, WPARAM wp, LPARAM lp, BOOL&) {
    HDC dc = reinterpret_cast<HDC>(wp);
    const int id = ::GetDlgCtrlID(reinterpret_cast<HWND>(lp));
    const bool input = id == 712 || id == 719;
    const bool invalid = (id == 712 && !valid_) || (id == 719 && !alpha_valid_);
    ::SetTextColor(dc, invalid ? RGB(185,65,65) : weasel_color::foreground);
    ::SetBkColor(dc, input ? weasel_color::field : weasel_color::background);
    return reinterpret_cast<LRESULT>(input ? field_brush_ : brush_);
  }
  LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&) {
    CPaintDC dc(m_hWnd); CRect client; GetClientRect(&client);
    dc.FillRect(&client, brush_);
    Gdiplus::Graphics g(dc); g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::SolidBrush fill(weasel_color::PaintColor(weasel_color::field));
    for (int id : {712, 719}) {
      CRect input; ::GetWindowRect(GetDlgItem(id), &input); ScreenToClient(&input);
      input.InflateRect(5, 5);
      Gdiplus::GraphicsPath frame;
      weasel_color::Rounded(frame, Gdiplus::RectF(static_cast<float>(input.left), static_cast<float>(input.top),
          static_cast<float>(input.Width()), static_cast<float>(input.Height())), 6);
      g.FillPath(&fill, &frame);
    }
    return 0;
  }
  LRESULT OnDrawItem(UINT, WPARAM, LPARAM lp, BOOL&) {
    const auto* item = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
    const bool primary = item->CtlID == IDOK;
    const bool disabled = (item->itemState & ODS_DISABLED) != 0;
    const bool pressed = (item->itemState & ODS_SELECTED) != 0;
    CRect rc(item->rcItem);
    // Owner-draw DCs can cover the dialog. Never Clear() the whole surface.
    Gdiplus::Graphics g(item->hDC);
    g.SetClip(Gdiplus::Rect(rc.left, rc.top, rc.Width(), rc.Height()));
    Gdiplus::SolidBrush background(weasel_color::PaintColor(weasel_color::background));
    g.FillRectangle(&background, rc.left, rc.top, rc.Width(), rc.Height());
    if (item->CtlID == 716) {
      g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
      Gdiplus::Bitmap tile(rc.Width(), rc.Height(), PixelFormat32bppPARGB);
      Gdiplus::Graphics tile_graphics(&tile);
      weasel_color::Checker(tile_graphics, CRect(0, 0, rc.Width(), rc.Height()));
      Gdiplus::SolidBrush swatch(Gdiplus::Color(static_cast<BYTE>(std::round(alpha_ * 255)),
          GetRValue(color_), GetGValue(color_), GetBValue(color_)));
      tile_graphics.FillRectangle(&swatch, 0, 0, rc.Width(), rc.Height());
      Gdiplus::TextureBrush circle(&tile);
      circle.TranslateTransform(static_cast<float>(rc.left), static_cast<float>(rc.top));
      g.FillEllipse(&circle, rc.left + 1, rc.top + 1, rc.Width() - 2, rc.Height() - 2);
    } else if (item->CtlID == 713) {
      g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
      const float unit = static_cast<float>((std::min)(rc.Width(), rc.Height())) / 24;
      const float x = rc.left + (rc.Width() - 24 * unit) / 2, y = rc.top + (rc.Height() - 24 * unit) / 2;
      Gdiplus::Pen pen(weasel_color::PaintColor(weasel_color::foreground), 1.7f * unit);
      g.DrawLine(&pen, x + 6 * unit, y + 19 * unit, x + 17 * unit, y + 8 * unit);
      g.DrawLine(&pen, x + 4 * unit, y + 17 * unit, x + 15 * unit, y + 6 * unit);
      g.DrawLine(&pen, x + 4 * unit, y + 17 * unit, x + 4 * unit, y + 20 * unit);
      g.DrawLine(&pen, x + 4 * unit, y + 20 * unit, x + 6 * unit, y + 19 * unit);
      g.DrawLine(&pen, x + 13 * unit, y + 4 * unit, x + 19 * unit, y + 10 * unit);
      Gdiplus::SolidBrush head(weasel_color::PaintColor(weasel_color::foreground));
      g.FillEllipse(&head, x + 16 * unit, y + 2 * unit, 6 * unit, 6 * unit);
    } else {
      const COLORREF fill = disabled ? RGB(218, 219, 213) : primary ?
          (pressed ? RGB(24, 69, 65) : RGB(39, 92, 85)) : RGB(230, 231, 224);
      g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
      Gdiplus::SolidBrush brush(weasel_color::PaintColor(fill));
      Gdiplus::GraphicsPath shape;
      weasel_color::Rounded(shape, Gdiplus::RectF(static_cast<float>(rc.left), static_cast<float>(rc.top),
          static_cast<float>(rc.Width()), static_cast<float>(rc.Height())), 5);
      g.FillPath(&brush, &shape);
      wchar_t label[40]; ::GetWindowText(item->hwndItem, label, 40);
      ::SetBkMode(item->hDC, TRANSPARENT);
      ::SetTextColor(item->hDC, disabled ? RGB(120, 125, 120) : primary ? RGB(255,255,255) : weasel_color::foreground);
      HGDIOBJ old = ::SelectObject(item->hDC, GetFont());
      ::DrawText(item->hDC, label, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
      ::SelectObject(item->hDC, old);
    }
    return TRUE;
  }
  LRESULT OnChange(UINT, WPARAM source, LPARAM, BOOL&) {
    bool pending = false;
    for (auto* gradient : {&square_, &hue_, &opacity_})
      if (gradient->m_hWnd == reinterpret_cast<HWND>(source)) pending = gradient->HasPendingChange();
    if (!pending) return 0;
    // Keep only the newest pointer state, rather than rendering every mouse event.
    if (!frame_pending_) {
      frame_pending_ = SetTimer(2, 16) != 0;
      if (!frame_pending_) FlushFrame();
    }
    return 0;
  }
  LRESULT OnOpacity(WORD, WORD, HWND, BOOL&) {
    if (editing_) return 0;
    CancelPendingFrame();
    BOOL ok = FALSE; const UINT percent = GetDlgItemInt(719, &ok, FALSE);
    alpha_valid_ = ok && percent <= 100;
    if (alpha_valid_) alpha_ = percent / 100.0;
    editing_ = true; Refresh(false); editing_ = false; return 0;
  }
  LRESULT OnHex(WORD, WORD, HWND, BOOL&) {
    if (editing_) return 0;
    CancelPendingFrame();
    wchar_t text[16]; GetDlgItemText(712, text, 16);
    const wchar_t* digits = text[0] == L'#' ? text + 1 : text;
    valid_ = wcslen(digits) == 6;
    unsigned value = 0;
    for (const wchar_t* p = digits; valid_ && *p; ++p) {
      unsigned n = *p >= L'0' && *p <= L'9' ? *p - L'0' :
          *p >= L'a' && *p <= L'f' ? *p - L'a' + 10 :
          *p >= L'A' && *p <= L'F' ? *p - L'A' + 10 : 16;
      if (n == 16) valid_ = false; else value = value * 16 + n;
    }
    if (valid_) { color_ = RGB(value >> 16, (value >> 8) & 255, value & 255); hsv_.Set(color_); }
    Refresh(false); return 0;
  }
  LRESULT OnEyedropper(WORD, WORD, HWND, BOOL&) {
    if (sampler_.IsWindow()) return 0;
    if (frame_pending_) FlushFrame();
    before_sample_color_ = color_; before_sample_hsv_ = hsv_;
    SetDlgItemText(715, L"移動預覽；點擊取色；Esc／右鍵取消");
    CRect screen(::GetSystemMetrics(SM_XVIRTUALSCREEN), ::GetSystemMetrics(SM_YVIRTUALSCREEN), 0, 0);
    screen.right = screen.left + ::GetSystemMetrics(SM_CXVIRTUALSCREEN);
    screen.bottom = screen.top + ::GetSystemMetrics(SM_CYVIRTUALSCREEN);
    sampler_.receiver = m_hWnd; sampler_.finishing = false;
    if (!sampler_.Create(m_hWnd, screen, L"點擊取色，Esc 取消", WS_POPUP,
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW)) {
      SetDlgItemText(715, L"無法啟動螢幕取色，請使用 HEX"); return 0;
    }
    ::SetLayeredWindowAttributes(sampler_, 0, 1, LWA_ALPHA);
    sampler_.ShowWindow(SW_SHOW); sampler_.SetFocus(); sampler_.BeginPreview();
    if (on_window) on_window(m_hWnd);
    return 0;
  }
  LRESULT OnSamplePreview(UINT, WPARAM color, LPARAM, BOOL&) {
    if (!sampler_.IsWindow() || sampler_.finishing || color_ == static_cast<COLORREF>(color)) return 0;
    color_ = static_cast<COLORREF>(color); hsv_.Set(color_); Refresh(); return 0;
  }
  LRESULT OnSampled(UINT, WPARAM commit, LPARAM, BOOL&) {
    if (!sampler_.IsWindow()) return 0;
    const POINT point = sampler_.point;
    const bool restore_focus = ::GetForegroundWindow() == sampler_.m_hWnd;
    sampler_.ShowWindow(SW_HIDE); ::DwmFlush();
    COLORREF picked = CLR_INVALID;
    if (commit) {
      HDC screen = ::GetDC(nullptr);
      if (screen) { picked = ::GetPixel(screen, point.x, point.y); ::ReleaseDC(nullptr, screen); }
    }
    sampler_.DestroyWindow();
    if (restore_focus) { ::SetForegroundWindow(m_hWnd); ::SetFocus(GetDlgItem(713)); }
    if (picked != CLR_INVALID) { color_ = picked; hsv_.Set(color_); }
    else { color_ = before_sample_color_; hsv_ = before_sample_hsv_; }
    Refresh();
    if (picked == CLR_INVALID)
      SetDlgItemText(715, commit ? L"無法讀取此處顏色，請重試" : L"已取消螢幕取色");
    if (on_window) on_window(m_hWnd);
    return 0;
  }
  LRESULT OnOK(WORD, WORD, HWND, BOOL&) {
    if (frame_pending_) FlushFrame();
    if (valid_ && alpha_valid_) { color_ = hsv_.Rgb(); Refresh(); EndDialog(IDOK); }
    return 0;
  }
  LRESULT OnCancel(WORD, WORD, HWND, BOOL&) {
    if (sampler_.IsWindow()) sampler_.SendMessage(WM_CLOSE);
    else EndDialog(IDCANCEL);
    return 0;
  }
  LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL&) { EndDialog(IDCANCEL); return 0; }
};
