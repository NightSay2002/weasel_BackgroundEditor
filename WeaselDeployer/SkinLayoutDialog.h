#pragma once
#include "UIStyleSettings.h"
#include "AppearancePreview.h"
#include <SkinGeometry.h>
#include <gdiplus.h>
#include <wtl/atlgdi.h>
#include <memory>
#include <cmath>

namespace skin_editor {
inline void Apply(const BackgroundProfile& p, weasel::UIStyle& s) {
  s.background_image = p.image; s.background_image_mode = weasel::UIStyle::IMAGE_SKIN;
  s.background_image_opacity = p.opacity; s.skin_layout = p.skin_layout;
  s.skin_width = p.skin_width; s.skin_height = p.skin_height;
  s.skin_left = p.skin_left; s.skin_right = p.skin_right;
  s.skin_top = p.skin_top; s.skin_bottom = p.skin_bottom;
  s.skin_preedit_left = p.skin_preedit_left; s.skin_preedit_top = p.skin_preedit_top;
  s.skin_preedit_right = p.skin_preedit_right; s.skin_preedit_bottom = p.skin_preedit_bottom;
  s.skin_candidate_left = p.skin_candidate_left; s.skin_candidate_top = p.skin_candidate_top;
  s.skin_candidate_right = p.skin_candidate_right; s.skin_candidate_bottom = p.skin_candidate_bottom;
}
inline void Defaults(BackgroundProfile& p, int width, int height) {
  p.skin_layout = 1; p.skin_width = width; p.skin_height = height;
  p.skin_left = width / 2; p.skin_right = width - p.skin_left - 1;
  p.skin_top = height * 3 / 4; p.skin_bottom = height - p.skin_top - 1;
  p.skin_preedit_left = p.skin_candidate_left = width / 10;
  p.skin_preedit_right = p.skin_candidate_right = width / 10;
  p.skin_preedit_top = height / 10; p.skin_preedit_bottom = height * 55 / 100;
  p.skin_candidate_top = height * 55 / 100; p.skin_candidate_bottom = height / 10;
}
inline void Checker(Gdiplus::Graphics& g, const CRect& rc) {
  Gdiplus::SolidBrush light(Gdiplus::Color(255, 247, 247, 243)), dark(Gdiplus::Color(255, 225, 229, 222));
  g.FillRectangle(&light, rc.left, rc.top, rc.Width(), rc.Height());
  const auto state = g.Save();
  g.SetClip(Gdiplus::Rect(rc.left, rc.top, rc.Width(), rc.Height()));
  for (int y = rc.top; y < rc.bottom; y += 10)
    for (int x = rc.left; x < rc.right; x += 10)
      if (((x - rc.left) / 10 + (y - rc.top) / 10) % 2) g.FillRectangle(&dark, x, y, 10, 10);
  g.Restore(state);
}
}

class SkinCanvas : public CWindowImpl<SkinCanvas> {
 public:
  DECLARE_WND_CLASS_EX(L"WeaselSkinPointCanvas", CS_HREDRAW | CS_VREDRAW, 0)
  BEGIN_MSG_MAP(SkinCanvas)
    MESSAGE_HANDLER(WM_PAINT, OnPaint)
    MESSAGE_HANDLER(WM_ERASEBKGND, OnErase)
    MESSAGE_HANDLER(WM_LBUTTONDOWN, OnDown)
    MESSAGE_HANDLER(WM_MOUSEMOVE, OnMove)
    MESSAGE_HANDLER(WM_LBUTTONUP, OnUp)
    MESSAGE_HANDLER(WM_CAPTURECHANGED, OnCapture)
    MESSAGE_HANDLER(WM_KEYDOWN, OnKey)
    MESSAGE_HANDLER(WM_GETDLGCODE, OnCode)
    MESSAGE_HANDLER(WM_SETCURSOR, OnCursor)
  END_MSG_MAP()
  BackgroundProfile profile;
  int selection = 0;
  bool Load(const BackgroundProfile& value) {
    image_.reset(Gdiplus::Bitmap::FromFile(value.image.c_str()));
    if (!image_ || image_->GetLastStatus() != Gdiplus::Ok || !image_->GetWidth() || !image_->GetHeight() ||
        static_cast<ULONGLONG>(image_->GetWidth()) * image_->GetHeight() > 32000000) return false;
    profile = value;
    if (profile.skin_layout != 1 || profile.skin_width != image_->GetWidth() || profile.skin_height != image_->GetHeight())
      skin_editor::Defaults(profile, image_->GetWidth(), image_->GetHeight());
    return true;
  }
  CPoint Selected() const {
    const auto& p = profile;
    switch (selection) {
      case 0: return {p.skin_preedit_left, p.skin_preedit_top};
      case 1: return {p.skin_candidate_left, p.skin_candidate_top};
      case 2: return {p.skin_width - p.skin_preedit_right, p.skin_height - p.skin_preedit_bottom};
      case 3: return {p.skin_width - p.skin_candidate_right, p.skin_height - p.skin_candidate_bottom};
      default: return {p.skin_left, p.skin_top};
    }
  }
  void SetPoint(CPoint pt) {
    auto& p = profile;
    int x = std::clamp(static_cast<int>(pt.x), 0, p.skin_width - 1);
    int y = std::clamp(static_cast<int>(pt.y), 0, p.skin_height - 1);
    if (selection == 0) {
      p.skin_preedit_left = (std::min)(x, p.skin_width - p.skin_preedit_right - 1);
      p.skin_preedit_top = (std::min)(y, p.skin_height - p.skin_preedit_bottom - 1);
    } else if (selection == 1) {
      p.skin_candidate_left = (std::min)(x, p.skin_width - p.skin_candidate_right - 1);
      p.skin_candidate_top = (std::min)(y, p.skin_height - p.skin_candidate_bottom - 1);
    } else if (selection == 2) {
      p.skin_preedit_right = p.skin_width - std::clamp(static_cast<int>(pt.x), p.skin_preedit_left + 1, p.skin_width);
      p.skin_preedit_bottom = p.skin_height - std::clamp(static_cast<int>(pt.y), p.skin_preedit_top + 1, p.skin_height);
    } else if (selection == 3) {
      p.skin_candidate_right = p.skin_width - std::clamp(static_cast<int>(pt.x), p.skin_candidate_left + 1, p.skin_width);
      p.skin_candidate_bottom = p.skin_height - std::clamp(static_cast<int>(pt.y), p.skin_candidate_top + 1, p.skin_height);
    } else if (selection == 4) {
      p.skin_left = x; p.skin_right = p.skin_width - x - 1;
    } else {
      p.skin_top = y; p.skin_bottom = p.skin_height - y - 1;
    }
    Invalidate(FALSE); ::PostMessage(GetParent(), WM_APP + 73, 0, 0);
  }
 private:
  CRect Frame() {
    CRect rc; GetClientRect(&rc);
    const double scale = (std::min)((rc.Width() - 28.0) / profile.skin_width, (rc.Height() - 28.0) / profile.skin_height);
    const int w = (std::max)(1, static_cast<int>(profile.skin_width * scale));
    const int h = (std::max)(1, static_cast<int>(profile.skin_height * scale));
    return {(rc.Width() - w) / 2, (rc.Height() - h) / 2, (rc.Width() + w) / 2, (rc.Height() + h) / 2};
  }
  CPoint ToImage(LPARAM lp) {
    const auto rc = Frame();
    return {MulDiv(static_cast<short>(LOWORD(lp)) - rc.left, profile.skin_width, rc.Width()),
            MulDiv(static_cast<short>(HIWORD(lp)) - rc.top, profile.skin_height, rc.Height())};
  }
  int HitTest(CPoint pt) {
    const auto f = Frame();
    UINT dpi = 96, unused = 96;
    GetDpiForMonitor(MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST), MDT_EFFECTIVE_DPI, &dpi, &unused);
    const int radius = MulDiv(10, dpi, 96);
    CRect hit_bounds = f; hit_bounds.InflateRect(radius, radius);
    if (!hit_bounds.PtInRect(pt)) return -1;
    const auto map = [&](bool code) {
      const auto r = weasel::skin::TextRegion(profile, code);
      return weasel::skin::Region{f.left + MulDiv(r.left, f.Width(), profile.skin_width),
          f.top + MulDiv(r.top, f.Height(), profile.skin_height),
          f.left + MulDiv(r.right, f.Width(), profile.skin_width),
          f.top + MulDiv(r.bottom, f.Height(), profile.skin_height)};
    };
    return weasel::skin::HitHandle(map(true), map(false),
        f.left + MulDiv(profile.skin_left, f.Width(), profile.skin_width),
        f.top + MulDiv(profile.skin_top, f.Height(), profile.skin_height), pt.x, pt.y, radius, selection);
  }
  void DragPoint(LPARAM lp) {
    const auto point = ToImage(lp);
    SetPoint({drag_value_.x + point.x - drag_start_.x, drag_value_.y + point.y - drag_start_.y});
  }
  LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&) {
    CPaintDC dc(m_hWnd); CRect rc; GetClientRect(&rc);
    if (rc.IsRectEmpty() || !image_) return 0;
    Gdiplus::Bitmap buffer(rc.Width(), rc.Height(), PixelFormat32bppPARGB);
    Gdiplus::Graphics g(&buffer); g.Clear(Gdiplus::Color(255, 31, 46, 47));
    const auto f = Frame(); skin_editor::Checker(g, f);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.DrawImage(image_.get(), f.left, f.top, f.Width(), f.Height());
    auto point = [&](int x, int y) { return CPoint(f.left + MulDiv(x, f.Width(), profile.skin_width), f.top + MulDiv(y, f.Height(), profile.skin_height)); };
    const auto seam = point(profile.skin_left, profile.skin_top);
    Gdiplus::Pen line(Gdiplus::Color(255, 30, 214, 220), selection == 4 ? 2.5f : 1.0f);
    g.DrawLine(&line, seam.x, f.top, seam.x, f.bottom);
    line.SetWidth(selection == 5 ? 2.5f : 1.0f);
    g.DrawLine(&line, f.left, seam.y, f.right, seam.y);
    for (int i = 0; i < 2; ++i) {
      const auto start = i ? point(profile.skin_candidate_left, profile.skin_candidate_top) : point(profile.skin_preedit_left, profile.skin_preedit_top);
      const auto end = i ? point(profile.skin_width - profile.skin_candidate_right, profile.skin_height - profile.skin_candidate_bottom) : point(profile.skin_width - profile.skin_preedit_right, profile.skin_height - profile.skin_preedit_bottom);
      const Gdiplus::Color color = i ? Gdiplus::Color(255, 246, 169, 57) : Gdiplus::Color(255, 73, 168, 250);
      Gdiplus::Pen edge(color, selection == i || selection == i + 2 ? 2.0f : 1.0f);
      edge.SetDashStyle(Gdiplus::DashStyleDash);
      g.DrawRectangle(&edge, start.x, start.y, end.x - start.x, end.y - start.y);
      Gdiplus::SolidBrush dot(color);
      const int start_radius = selection == i ? 7 : 5;
      const int end_radius = selection == i + 2 ? 6 : 4;
      g.FillEllipse(&dot, start.x - start_radius, start.y - start_radius, 2 * start_radius, 2 * start_radius);
      g.FillRectangle(&dot, end.x - end_radius, end.y - end_radius, 2 * end_radius, 2 * end_radius);
    }
    Gdiplus::Graphics screen(dc); screen.DrawImage(&buffer, 0, 0); return 0;
  }
  LRESULT OnErase(UINT, WPARAM, LPARAM, BOOL&) { return 1; }
  LRESULT OnDown(UINT, WPARAM, LPARAM lp, BOOL&) {
    CPoint pt(static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp)));
    const int hit = HitTest(pt);
    if (hit < 0) return 0;
    selection = hit; SetFocus();
    // Preserve the grab offset so a near-edge click selects without jumping.
    drag_start_ = ToImage(lp); drag_value_ = Selected();
    dragging_ = true; SetCapture(); Invalidate(FALSE);
    ::PostMessage(GetParent(), WM_APP + 74, 0, 0); return 0;
  }
  LRESULT OnMove(UINT, WPARAM, LPARAM lp, BOOL&) { if (dragging_) DragPoint(lp); return 0; }
  LRESULT OnUp(UINT, WPARAM, LPARAM lp, BOOL&) { if (dragging_) { DragPoint(lp); dragging_ = false; ReleaseCapture(); } return 0; }
  LRESULT OnCapture(UINT, WPARAM, LPARAM, BOOL&) { dragging_ = false; return 0; }
  LRESULT OnCursor(UINT, WPARAM, LPARAM, BOOL&) {
    CPoint point; ::GetCursorPos(&point); ScreenToClient(&point);
    const int hit = dragging_ ? selection : HitTest(point);
    ::SetCursor(::LoadCursor(nullptr, hit == 4 ? IDC_SIZEWE : hit == 5 ? IDC_SIZENS : hit >= 0 ? IDC_SIZEALL : IDC_ARROW));
    return TRUE;
  }
  LRESULT OnCode(UINT, WPARAM, LPARAM, BOOL&) { return DLGC_WANTARROWS; }
  LRESULT OnKey(UINT, WPARAM key, LPARAM, BOOL& handled) {
    CPoint p = Selected(); const int step = (::GetKeyState(VK_SHIFT) & 0x8000) ? 10 : 1;
    if (key == VK_LEFT) p.x -= step; else if (key == VK_RIGHT) p.x += step;
    else if (key == VK_UP) p.y -= step; else if (key == VK_DOWN) p.y += step;
    else { handled = FALSE; return 0; }
    SetPoint(p); return 0;
  }
  std::unique_ptr<Gdiplus::Bitmap> image_;
  bool dragging_ = false;
  CPoint drag_start_, drag_value_;
};

class SkinLayoutDialog : public CDialogImpl<SkinLayoutDialog> {
 public:
  enum { IDD = 603 };
  SkinLayoutDialog(const BackgroundProfile& profile, bool horizontal, const weasel::UIStyle& style)
      : result(profile), style_(style), horizontal_(horizontal) {}
  BackgroundProfile result;
  BEGIN_MSG_MAP(SkinLayoutDialog)
    MESSAGE_HANDLER(WM_INITDIALOG, OnInit)
    MESSAGE_HANDLER(WM_APP + 73, OnChanged)
    MESSAGE_HANDLER(WM_APP + 74, OnPicked)
    MESSAGE_HANDLER(WM_TIMER, OnTimer)
    MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
    MESSAGE_HANDLER(WM_CLOSE, OnClose)
    MESSAGE_HANDLER(WM_DRAWITEM, OnDraw)
    MESSAGE_HANDLER(WM_CTLCOLORDLG, OnColor)
    MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColor)
    MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColor)
    COMMAND_HANDLER(741, CBN_SELCHANGE, OnSample)
    COMMAND_ID_HANDLER(745, OnCoordinate)
    COMMAND_ID_HANDLER(IDOK, OnOK)
    COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
  END_MSG_MAP()
 private:
  void Coordinates() {
    static const wchar_t* names[] = {L"字碼框起點", L"候選框起點", L"字碼框邊界", L"候選框邊界", L"橫向取樣線", L"直向取樣線"};
    SetDlgItemText(740, (std::wstring(L"目前選取：") + names[canvas_.selection]).c_str());
    const auto pt = canvas_.Selected(); SetDlgItemInt(742, pt.x); SetDlgItemInt(743, pt.y);
    ::EnableWindow(GetDlgItem(742), canvas_.selection != 5);
    ::EnableWindow(GetDlgItem(743), canvas_.selection != 4);
    static const wchar_t* hints[] = {
      L"直接拖曳藍色圓點，調整字碼框起點。\n方向鍵微調 1 px；Shift + 方向鍵 10 px。",
      L"直接拖曳橙色圓點，調整候選框起點。\n字碼與候選各自縮放，文字與底色留在框內。",
      L"直接拖曳藍色方點，調整字碼框大小。\n字號跟著框縮放；輸入變長時延伸背景。",
      L"直接拖曳橙色方點，調整候選框大小。\n以一列文字定字號；增加候選時延伸背景。",
      L"直的青線：橫向加長時重複這一列像素。\n選平坦底色，左右圖案不會被拉闊。",
      L"橫的青線：直向加長時重複這一行像素。\n選列表內的平坦底色，上下圖案保留大小。"
    };
    SetDlgItemText(733, hints[canvas_.selection]);
  }
  void Preview() {
    auto style = style_; skin_editor::Apply(canvas_.profile, style);
    style.layout_type = horizontal_ ? weasel::UIStyle::LAYOUT_HORIZONTAL : weasel::UIStyle::LAYOUT_VERTICAL;
    auto context = AppearanceSample(false);
    const int sample = CComboBox(GetDlgItem(741)).GetCurSel();
    if (sample == 0) {
      context.cinfo.candies.resize(1); context.cinfo.labels.resize(1); context.cinfo.comments.resize(1);
    } else if (sample == 1) {
      context.preedit.str = L"竹日竹日竹日竹日";
      context.cinfo.candies.resize(3); context.cinfo.labels.resize(3); context.cinfo.comments.resize(3);
      for (auto& word : context.cinfo.candies) word.str += L"港輸入";
      context.preedit.attributes.clear();
      context.preedit.attributes.emplace_back(0, static_cast<int>(context.preedit.str.size()), weasel::HIGHLIGHTED);
    }
    RenderAppearancePreview(preview_, style, m_hWnd, GetDlgItem(731), context);
    Validate();
  }
  void Validate() {
    const auto& p = canvas_.profile;
    const auto a = weasel::skin::FromInsets(p.skin_width, p.skin_height, p.skin_preedit_left, p.skin_preedit_top, p.skin_preedit_right, p.skin_preedit_bottom);
    const auto b = weasel::skin::FromInsets(p.skin_width, p.skin_height, p.skin_candidate_left, p.skin_candidate_top, p.skin_candidate_right, p.skin_candidate_bottom);
    using Issue = weasel::skin::PlacementIssue;
    const auto issue = weasel::skin::CheckPlacement(a, b, p.skin_left, p.skin_top);
    warning_.clear();
    if (issue == Issue::overlap)
      warning_ = L"字碼區與列表區重疊。請將字碼下邊界放在列表出字點上方。";
    else if (issue == Issue::horizontal_sample)
      warning_ = L"橫向取樣線超過文字邊界。請移到字碼與列表的右邊界之前。";
    else if (issue == Issue::vertical_sample)
      warning_ = L"直向取樣線需在字碼區下方、列表下邊界之前，避免延伸字碼或底框。";
    ::EnableWindow(GetDlgItem(IDOK), warning_.empty());
    SetDlgItemText(746, warning_.empty()
        ? L"字碼與候選依各自框的大小自動縮放。\n輸入變長只延伸背景，字號不會越打越小。\n預覽 100%；可拖曳或捲動，Shift + 滾輪橫移。"
        : warning_.c_str());
    ::InvalidateRect(GetDlgItem(746), nullptr, TRUE);
  }
  LRESULT OnInit(UINT, WPARAM, LPARAM, BOOL&) {
    background_ = ::CreateSolidBrush(RGB(246, 245, 241));
    CRect rc; ::GetWindowRect(GetDlgItem(730), &rc); ScreenToClient(&rc); ::DestroyWindow(GetDlgItem(730));
    canvas_.Create(m_hWnd, rc, L"皮膚位置與延伸編輯區", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 730);
    if (!canvas_.Load(result)) { EndDialog(IDCANCEL); return TRUE; }
    CComboBox sample(GetDlgItem(741));
    for (auto label : {L"短輸入 · 1 個候選", L"長輸入 · 3 個長候選", L"一般輸入 · 7 個候選"}) sample.AddString(label);
    sample.SetCurSel(0);
    SetWindowText(horizontal_ ? L"橫向皮膚 · 位置與延伸" : L"直向皮膚 · 位置與延伸");
    preview_.InServer() = true; preview_.CreatePreview(GetDlgItem(731));
    preview_viewport_.Attach(GetDlgItem(731), preview_);
    CenterWindow(GetParent()); SendMessage(WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
    ready_ = true; Coordinates(); Preview(); return TRUE;
  }
  LRESULT OnChanged(UINT, WPARAM, LPARAM, BOOL&) {
    if (ready_) { Coordinates(); if (!pending_) { pending_ = true; SetTimer(1, 30); } } return 0;
  }
  LRESULT OnTimer(UINT, WPARAM, LPARAM, BOOL&) { KillTimer(1); pending_ = false; if (ready_) Preview(); return 0; }
  LRESULT OnPicked(UINT, WPARAM, LPARAM, BOOL&) { Coordinates(); return 0; }
  LRESULT OnSample(WORD, WORD, HWND, BOOL&) { Preview(); return 0; }
  LRESULT OnCoordinate(WORD, WORD, HWND, BOOL&) {
    BOOL xok, yok; int x = GetDlgItemInt(742, &xok, FALSE), y = GetDlgItemInt(743, &yok, FALSE);
    if (xok && yok) canvas_.SetPoint({x, y}); return 0;
  }
  LRESULT OnColor(UINT, WPARAM wp, LPARAM lp, BOOL&) {
    const bool warning = reinterpret_cast<HWND>(lp) == GetDlgItem(746) && !warning_.empty();
    ::SetTextColor(reinterpret_cast<HDC>(wp), warning ? RGB(164, 45, 28) : RGB(31, 57, 60));
    ::SetBkColor(reinterpret_cast<HDC>(wp), RGB(246, 245, 241)); return reinterpret_cast<LRESULT>(background_);
  }
  LRESULT OnDraw(UINT, WPARAM, LPARAM lp, BOOL&) {
    const auto* d = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
    if (d->CtlID == 731) {
      Gdiplus::Graphics g(d->hDC); skin_editor::Checker(g, CRect(d->rcItem));
      preview_viewport_.Draw(d->hDC, d->rcItem);
    } else {
      const bool enabled = !(d->itemState & ODS_DISABLED);
      const bool primary = d->CtlID == IDOK && enabled;
      const COLORREF fill = primary ? RGB(31, 57, 60) : RGB(226, 231, 222);
      HBRUSH brush = ::CreateSolidBrush(fill); ::FillRect(d->hDC, &d->rcItem, brush); ::DeleteObject(brush);
      ::SetBkMode(d->hDC, TRANSPARENT); ::SetTextColor(d->hDC, !enabled ? RGB(130, 137, 133) : primary ? RGB(255, 255, 255) : RGB(31, 57, 60));
      wchar_t text[64]; ::GetWindowTextW(d->hwndItem, text, 64); RECT rect = d->rcItem;
      ::DrawTextW(d->hDC, text, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    return TRUE;
  }
  LRESULT OnOK(WORD, WORD, HWND, BOOL&) {
    Preview();
    if (!warning_.empty()) return 0;
    const auto& p = canvas_.profile;
    result = p; result.mode = weasel::UIStyle::IMAGE_SKIN; result.fixed = false;
    result.source = result.image; result.source_dirty = false;
    EndDialog(IDOK); return 0;
  }
  LRESULT OnCancel(WORD, WORD, HWND, BOOL&) { EndDialog(IDCANCEL); return 0; }
  LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL&) { EndDialog(IDCANCEL); return 0; }
  LRESULT OnDestroy(UINT, WPARAM, LPARAM, BOOL&) {
    ready_ = false; KillTimer(1); preview_.Destroy(true); if (background_) ::DeleteObject(background_); return 0;
  }
  SkinCanvas canvas_;
  weasel::UIStyle style_;
  weasel::UI preview_;
  AppearancePreviewViewport preview_viewport_;
  bool horizontal_, ready_ = false, pending_ = false;
  HBRUSH background_ = nullptr;
  std::wstring warning_;
};
