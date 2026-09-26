#pragma once
#include <WeaselUI.h>
#include <ShellScalingApi.h>
#include <algorithm>
#include <PreviewGeometry.h>

class AppearancePreviewViewport : public CWindowImpl<AppearancePreviewViewport> {
 public:
  BEGIN_MSG_MAP(AppearancePreviewViewport)
    MESSAGE_HANDLER(WM_LBUTTONDOWN, OnDown)
    MESSAGE_HANDLER(WM_LBUTTONUP, OnUp)
    MESSAGE_HANDLER(WM_CAPTURECHANGED, OnCaptureChanged)
    MESSAGE_HANDLER(WM_MOUSEMOVE, OnMove)
    MESSAGE_HANDLER(WM_MOUSEWHEEL, OnWheel)
    MESSAGE_HANDLER(WM_MOUSEHWHEEL, OnWheel)
    MESSAGE_HANDLER(WM_KEYDOWN, OnKey)
    MESSAGE_HANDLER(WM_GETDLGCODE, OnDialogCode)
    MESSAGE_HANDLER(WM_SETCURSOR, OnCursor)
  END_MSG_MAP()

  void Attach(HWND host, weasel::UI& ui) {
    ui_ = &ui;
    SubclassWindow(host);
    ModifyStyle(0, SS_NOTIFY | WS_TABSTOP);
  }
  void Draw(HDC dc, const RECT& bounds) {
    if (!ui_) return;
    const auto placement = Placement(bounds);
    ui_->DrawPreview(dc, bounds, placement.origin);
  }

 private:
  UINT Dpi() const {
    UINT x = 96, y = 96;
    GetDpiForMonitor(MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST),
                    MDT_EFFECTIVE_DPI, &x, &y);
    return x;
  }
  weasel::preview::Placement Placement(const RECT& bounds) {
    auto result = weasel::preview::Place(bounds, ui_->GetPreviewSize(), offset_,
                                         MulDiv(18, Dpi(), 96));
    offset_ = result.offset;
    return result;
  }
  SIZE Overflow() {
    CRect bounds; GetClientRect(&bounds);
    return Placement(bounds).overflow;
  }
  void Scroll(int x, int y) {
    offset_.x += x; offset_.y += y;
    Overflow(); Invalidate(FALSE);
  }
  LRESULT OnDown(UINT, WPARAM, LPARAM lp, BOOL&) {
    SetFocus();
    const auto overflow = Overflow();
    if (overflow.cx || overflow.cy) {
      dragging_ = true; anchor_ = CPoint(lp); SetCapture();
    }
    return 0;
  }
  LRESULT OnUp(UINT, WPARAM, LPARAM, BOOL&) {
    if (GetCapture() == m_hWnd) ReleaseCapture();
    dragging_ = false; return 0;
  }
  LRESULT OnCaptureChanged(UINT, WPARAM, LPARAM, BOOL&) { dragging_ = false; return 0; }
  LRESULT OnMove(UINT, WPARAM, LPARAM lp, BOOL&) {
    if (dragging_) {
      const CPoint point(lp);
      Scroll(anchor_.x - point.x, anchor_.y - point.y); anchor_ = point;
    }
    return 0;
  }
  LRESULT OnWheel(UINT msg, WPARAM wp, LPARAM, BOOL&) {
    const auto overflow = Overflow();
    const int delta = MulDiv(GET_WHEEL_DELTA_WPARAM(wp),
                            MulDiv(48, Dpi(), 96), WHEEL_DELTA);
    if (msg == WM_MOUSEHWHEEL) Scroll(delta, 0);
    else if ((GET_KEYSTATE_WPARAM(wp) & MK_SHIFT) || !overflow.cy) Scroll(-delta, 0);
    else Scroll(0, -delta);
    return 0;
  }
  LRESULT OnKey(UINT, WPARAM wp, LPARAM, BOOL& handled) {
    const int step = MulDiv(32, Dpi(), 96);
    switch (wp) {
      case VK_LEFT: Scroll(-step, 0); break;
      case VK_RIGHT: Scroll(step, 0); break;
      case VK_UP: Scroll(0, -step); break;
      case VK_DOWN: Scroll(0, step); break;
      default: handled = FALSE;
    }
    return 0;
  }
  LRESULT OnDialogCode(UINT, WPARAM, LPARAM, BOOL&) { return DLGC_WANTARROWS; }
  LRESULT OnCursor(UINT, WPARAM, LPARAM, BOOL& handled) {
    const auto overflow = Overflow();
    if (overflow.cx || overflow.cy) { ::SetCursor(::LoadCursor(nullptr, IDC_HAND)); return TRUE; }
    handled = FALSE; return 0;
  }
  weasel::UI* ui_ = nullptr;
  POINT offset_{};
  CPoint anchor_;
  bool dragging_ = false;
};

inline weasel::Context AppearanceSample(bool prediction) {
  weasel::Context context;
  if (!prediction) {
    context.preedit.str = L"竹日";
    context.preedit.attributes.emplace_back(0, static_cast<int>(context.preedit.str.size()), weasel::HIGHLIGHTED);
  }
  const auto words = prediction ? std::vector<std::wstring>{L"港",L"味",L"蕉",L"水",L"氣",L"草",L"料"}
                               : std::vector<std::wstring>{L"香",L"白",L"自",L"首",L"百",L"皆",L"皇"};
  for (size_t i = 0; i < words.size(); ++i) {
    context.cinfo.candies.emplace_back(words[i]);
    context.cinfo.labels.emplace_back(std::to_wstring(i + 1));
    context.cinfo.comments.emplace_back(L"");
  }
  context.cinfo.is_last_page = true;
  return context;
}

// Both editors use the real candidate renderer, not an approximation of its text.
inline void RenderAppearancePreview(weasel::UI& ui, const weasel::UIStyle& appearance,
                                    HWND owner, HWND card, const weasel::Context& context) {
  auto& style = ui.style(); style = appearance;
  style.inline_preedit = false; style.display_tray_icon = false;
  style.vertical_auto_reverse = false;
  weasel::Status status; status.composing = true; status.schema_id = L"appearance_preview";
  if (ui.ctx() == context && ui.status() == status) ui.Refresh();
  else ui.Update(context, status);
  // The viewport copies the DPI-aware candidate frame at its real size.
  ::InvalidateRect(card, nullptr, FALSE);
}
