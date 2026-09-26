#include "stdafx.h"
#include "HorizontalLayout.h"
#include "VerticalLayout.h"
#include <SkinBitmap.h>
#include <PreviewGeometry.h>
#include <iostream>
#include <stdexcept>

CAppModule _Module;
void Check(bool ok, const char* what) {
  if (!ok) throw std::runtime_error(what);
  std::cout << "PASS " << what << std::endl;
}
bool Inside(CRect outer, CRect inner) {
  return inner.IsRectEmpty() || (outer.left <= inner.left && outer.top <= inner.top &&
                               outer.right >= inner.right && outer.bottom >= inner.bottom);
}
void Pixels() {
  Gdiplus::Bitmap original(8, 6, PixelFormat32bppARGB);
  for (int y = 0; y < 6; ++y) for (int x = 0; x < 8; ++x)
    original.SetPixel(x, y, Gdiplus::Color(x == 0 ? 0 : 128 + y, 20 * x, 30 * y, x + y));
  for (const auto size : {CSize(8, 6), CSize(23, 6), CSize(8, 17), CSize(23, 17)}) {
    auto expanded = weasel::skin::RepeatBitmap(original, size.cx, size.cy, 3, 2);
    if (!expanded) throw std::runtime_error("repeat bitmap allocation");
    for (int y = 0; y < size.cy; ++y) for (int x = 0; x < size.cx; ++x) {
      int sx = x < 3 ? x : x <= 3 + size.cx - 8 ? 3 : x - (size.cx - 8);
      int sy = y < 2 ? y : y <= 2 + size.cy - 6 ? 2 : y - (size.cy - 6);
      Gdiplus::Color a, b; original.GetPixel(sx, sy, &a); expanded->GetPixel(x, y, &b);
      if (a.GetValue() != b.GetValue()) throw std::runtime_error("pixel or alpha changed");
    }
  }
  Check(true, "horizontal/vertical extension copies only seam pixels, including alpha and both end caps");
  auto scaled = weasel::skin::RepeatBitmap(original, 30, 9, 3, 2, 144);
  for (int x = 4; x < 24; ++x) {
    Gdiplus::Color a, b; original.GetPixel(3, 2, &a); scaled->GetPixel(x, 3, &b);
    if (a.GetValue() != b.GetValue()) throw std::runtime_error("DPI changed sampled seam pixel");
  }
  Check(true, "144 DPI still repeats the exact selected source pixel");
}
weasel::UIStyle Style(bool horizontal) {
  weasel::UIStyle s;
  s.font_face = s.label_font_face = s.comment_font_face = L"Microsoft JhengHei UI";
  s.font_point = 16; s.label_font_point = 12; s.comment_font_point = 12;
  s.comment_text_color = s.hilited_comment_text_color = 0xff333333;
  s.layout_type = horizontal ? weasel::UIStyle::LAYOUT_HORIZONTAL : weasel::UIStyle::LAYOUT_VERTICAL;
  s.background_image_mode = weasel::UIStyle::IMAGE_SKIN; s.skin_layout = 1;
  s.skin_width = 640; s.skin_height = 240; s.skin_left = 300; s.skin_top = 165;
  s.skin_right = 339; s.skin_bottom = 74;
  s.skin_preedit_left = 70; s.skin_preedit_top = 80;
  s.skin_preedit_right = 80; s.skin_preedit_bottom = 105;
  s.skin_candidate_left = 60; s.skin_candidate_top = 150;
  s.skin_candidate_right = 85; s.skin_candidate_bottom = 35;
  s.hilite_padding_x = 3; s.hilite_padding_y = 3;
  s.prevpage_color = s.nextpage_color = 0; s.inline_preedit = false;
  s.max_width = 120; // Must not wrap before the authored skin threshold.
  return s;
}
weasel::Context Context(int count, bool long_words) {
  weasel::Context c; c.preedit.str = long_words ? L"竹日竹日竹日" : L"竹日";
  for (int i = 0; i < count; ++i) {
    c.cinfo.candies.emplace_back(long_words ? L"香港輸入法測試" : L"香");
    c.cinfo.labels.emplace_back(std::to_wstring(i + 1)); c.cinfo.comments.emplace_back(L"竹日");
  }
  return c;
}
CSize Layout(bool horizontal, bool extended, UINT dpi) {
  auto s = Style(horizontal); auto c = Context(extended ? 7 : 1, extended);
  weasel::Status status; status.composing = true;
  auto resources = std::make_shared<weasel::DirectWriteResources>(s, dpi);
  std::unique_ptr<weasel::StandardLayout> layout;
  if (horizontal) layout = std::make_unique<weasel::HorizontalLayout>(s, c, status, resources);
  else layout = std::make_unique<weasel::VerticalLayout>(s, c, status, resources);
  HDC dc = GetDC(nullptr); layout->DoLayout(dc, resources); ReleaseDC(nullptr, dc);
  const auto size = layout->GetContentSize(); const CRect bounds(0, 0, size.cx, size.cy);
  const auto pp = layout->GetPreeditPadding(), cp = layout->GetCandidatePadding();
  if (layout->GetPreeditRect().left != 70 * dpi / 96 + pp.cx || layout->GetPreeditRect().top != 80 * dpi / 96 + pp.cy)
    throw std::runtime_error("preedit origin is not inset inside authored box");
  if (layout->GetCandidateRect(0).left != 60 * dpi / 96 + cp.cx || layout->GetCandidateRect(0).top != 150 * dpi / 96 + cp.cy)
    throw std::runtime_error("candidate origin is not inset inside authored box");
  for (int i = 0; i < c.cinfo.candies.size(); ++i) {
    const auto hit = layout->GetCandidateRect(i);
    if (!Inside(bounds, hit) || !Inside(hit, layout->GetCandidateTextRect(i)) ||
        !Inside(hit, layout->GetCandidateLabelRect(i)) || !Inside(hit, layout->GetCandidateCommentRect(i)))
      throw std::runtime_error("candidate text and click region diverge");
  }
  if (layout->GetHighlightRect() != layout->GetCandidateRect(0))
    throw std::runtime_error("selection highlight diverges");
  return size;
}
void PreviewViewport() {
  for (int dpi : {96, 144}) {
    const int padding = MulDiv(18, dpi, 96);
    const RECT card{0, 0, MulDiv(300, dpi, 96), MulDiv(400, dpi, 96)};
    const SIZE image{MulDiv(160, dpi, 96), MulDiv(510, dpi, 96)};
    auto top = weasel::preview::Place(card, image, {}, padding);
    auto end = weasel::preview::Place(card, image, {10000, 10000}, padding);
    Check(top.origin.y == padding && top.overflow.cy == image.cy - card.bottom + 2 * padding,
          "oversized preview keeps real pixel size and starts at the top");
    Check(end.origin.y + image.cy == card.bottom - padding && end.offset.x == 0,
          "scrolling reaches the final pixel without changing scale or shifting a fitting axis");
    const SIZE wide{image.cy, image.cx};
    end = weasel::preview::Place(card, wide, {10000, 10000}, padding);
    Check(end.origin.x + wide.cx == card.right - padding && end.offset.y == 0,
          "horizontal preview can reach its right edge at real size");
    const auto fitted = weasel::preview::Place(card, {80, 100}, end.offset, padding);
    Check(fitted.offset.x == 0 && fitted.offset.y == 0 && fitted.origin.x == (card.right - 80) / 2,
          "smaller preview resets obsolete scroll offset and remains centered");
  }
}

void SmallSkin(bool horizontal, UINT dpi) {
  auto style = Style(horizontal);
  style.font_face = style.label_font_face = style.comment_font_face = L"cjkFonts 全瀨體";
  style.font_point = 30; style.label_font_point = 25; style.comment_font_point = 20;
  style.hilite_padding_x = style.hilite_padding_y = 6;
  style.skin_width = style.skin_height = 150;
  style.skin_preedit_left = style.skin_candidate_left = 18;
  style.skin_preedit_top = 92; style.skin_preedit_right = 82; style.skin_preedit_bottom = 44;
  style.skin_candidate_top = 116; style.skin_candidate_right = 82; style.skin_candidate_bottom = 26;
  // The sample can be just before the text origin. It is not a text anchor.
  style.skin_left = 17; style.skin_top = 115;
  auto resources = std::make_shared<weasel::DirectWriteResources>(style, dpi);
  weasel::Status status; status.composing = true;
  CClientDC dc(nullptr);
  CSize short_size;
  for (int count : {1, 7, 1}) {
    auto context = Context(count, count > 1);
    context.preedit.attributes.emplace_back(0, static_cast<int>(context.preedit.str.size()), weasel::HIGHLIGHTED);
    std::unique_ptr<weasel::StandardLayout> layout;
    if (horizontal) layout = std::make_unique<weasel::HorizontalLayout>(style, context, status, resources);
    else layout = std::make_unique<weasel::VerticalLayout>(style, context, status, resources);
    layout->DoLayout(dc.m_hDC, resources);
    const auto size = layout->GetContentSize();
    const int extra_x = size.cx - 150 * dpi / 96, extra_y = size.cy - 150 * dpi / 96;
    const CRect band(18 * dpi / 96, 116 * dpi / 96, 68 * dpi / 96 + extra_x, 124 * dpi / 96 + extra_y);
    const auto cp = layout->GetCandidatePadding(), pp = layout->GetPreeditPadding();
    auto code = layout->GetPreeditRect(); code.InflateRect(pp);
    if (!Inside(CRect(18 * dpi / 96, 92 * dpi / 96, 68 * dpi / 96 + extra_x, 106 * dpi / 96), code)) {
      std::cerr << "code rect " << code.left << ',' << code.top << ',' << code.right << ',' << code.bottom
                << " dpi=" << dpi << " count=" << count << " size=" << resources->pPreeditTextFormat->GetFontSize() << '\n';
      throw std::runtime_error("scaled code or its background escapes the code box");
    }
    for (int i = 0; i < count; ++i) {
      auto painted = layout->GetCandidateRect(i);
      painted.InflateRect(cp);
      if (!Inside(band, painted))
        throw std::runtime_error("small skin highlight escapes its extended band");
      if (!Inside(layout->GetCandidateRect(i), layout->GetCandidateTextRect(i)) ||
          !Inside(layout->GetCandidateRect(i), layout->GetCandidateCommentRect(i)))
        throw std::runtime_error("small skin text and hit targets disagree");
    }
    const auto first = layout->GetCandidateRect(0);
    if (first.left != 18 * dpi / 96 + cp.cx || first.top != 116 * dpi / 96 + cp.cy ||
        layout->GetPreeditRect().left != 18 * dpi / 96 + pp.cx || layout->GetPreeditRect().top != 92 * dpi / 96 + pp.cy)
      throw std::runtime_error("extension moves authored text origins");
    if (!short_size.cx) short_size = size;
    else if (count == 1 && size != short_size) throw std::runtime_error("small skin does not retract");
  }
  Check(true, "14px code/8px list boxes auto-fit 30pt text and padding; fixed origins and contraction");
}

void SkinPlacement() {
  using namespace weasel::skin;
  const Region code{18, 67, 68, 106}, list{18, 116, 68, 124};
  Check(CheckPlacement(code, list, 55, 115) == PlacementIssue::none,
        "small boxes and a sample before list origin are valid with automatic fitting");
  Check(CheckPlacement(code, list, 68, 115) == PlacementIssue::horizontal_sample &&
        CheckPlacement(code, list, 55, 124) == PlacementIssue::vertical_sample,
        "samples beyond the overflow boundary are rejected before applying");
}

void DirectHandles() {
  using namespace weasel::skin;
  for (int dpi : {96, 144}) {
    const auto scaled = [=](int x) { return x * dpi / 96; };
    const Region code{scaled(20), scaled(30), scaled(120), scaled(60)};
    const Region list{scaled(20), scaled(80), scaled(120), scaled(95)};
    const int sx = scaled(70), sy = scaled(90), radius = scaled(10);
    Check(HitHandle(code, list, sx, sy, code.left, code.top, radius, 3) == 0 &&
          HitHandle(code, list, sx, sy, list.left, list.top, radius, 0) == 1 &&
          HitHandle(code, list, sx, sy, code.right, code.bottom, radius, 1) == 2 &&
          HitHandle(code, list, sx, sy, list.right, list.bottom, radius, 2) == 3,
          "each visible control point directly selects itself regardless of previous selection");
    Check(HitHandle(code, list, sx, sy, sx, scaled(40), radius, 0) == 4 &&
          HitHandle(code, list, sx, sy, scaled(90), sy, radius, 0) == 5 &&
          HitHandle(code, list, sx, sy, scaled(40), scaled(50), radius, 0) == -1,
          "sampling lines can be grabbed directly; blank canvas does not move a control point");
  }
}

void FontBoxResize(UINT dpi) {
  auto s = Style(false); s.skin_preedit_top = 105; s.skin_preedit_bottom = 115;
  s.skin_candidate_top = 160; s.skin_candidate_bottom = 68;
  auto r = std::make_shared<weasel::DirectWriteResources>(s, dpi);
  const float small_code = r->pPreeditTextFormat->GetFontSize(), small_list = r->pTextFormat->GetFontSize();
  s.skin_preedit_top = 75; r->InitResources(s, dpi);
  Check(r->pPreeditTextFormat->GetFontSize() > small_code && r->pTextFormat->GetFontSize() == small_list,
        "enlarging the code box grows its font without changing the candidate font");
  const float code = r->pPreeditTextFormat->GetFontSize();
  s.skin_candidate_bottom = 28; r->InitResources(s, dpi);
  Check(r->pTextFormat->GetFontSize() > small_list && r->pPreeditTextFormat->GetFontSize() == code,
        "enlarging the candidate box grows only its own font group");
  s.skin_preedit_right = 540; r->InitResources(s, dpi);
  Check(r->pPreeditTextFormat->GetFontSize() < code, "narrow code boxes also constrain the four-code reference width");
}

void PreviewPixels() {
  HWND host = CreateWindowExW(0, L"STATIC", L"preview test", WS_POPUP,
                              0, 0, 800, 800, nullptr, nullptr, GetModuleHandle(nullptr), nullptr);
  if (!host) throw std::runtime_error("preview test host");
  weasel::UI ui;
  ui.InServer() = true;
  ui.style() = Style(false);
  ui.style().background_image_mode = weasel::UIStyle::IMAGE_FILL;
  ui.style().max_width = 0;
  ui.style().back_color = 0xff345678;
  weasel::Status status; status.composing = true;
  if (!ui.CreatePreview(host)) throw std::runtime_error("preview creation");
  ui.Update(Context(7, false), status);
  const auto size = ui.GetPreviewSize();
  Check(size.cx > 0 && size.cy > 0, "real renderer produces preview on first update");
  Check(ui.GetPreviewPreeditSize().cy > 0, "editor can read actual rendered code height including glyph overhang");
  BITMAPINFO info{}; info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  const int width = size.cx + 20, height = size.cy + 20;
  info.bmiHeader.biWidth = width; info.bmiHeader.biHeight = -height;
  info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
  HDC dc[2]; HBITMAP bitmap[2]; HGDIOBJ old[2]; DWORD* pixels[2];
  const RECT full{0, 0, width, height}, clipped{0, 0, width / 2, height / 2};
  for (int i = 0; i < 2; ++i) {
    dc[i] = CreateCompatibleDC(nullptr);
    bitmap[i] = CreateDIBSection(dc[i], &info, DIB_RGB_COLORS, reinterpret_cast<void**>(&pixels[i]), nullptr, 0);
    if (!bitmap[i]) throw std::runtime_error("preview test bitmap");
    old[i] = SelectObject(dc[i], bitmap[i]);
    std::fill(pixels[i], pixels[i] + width * height, 0x00eeeeee);
    ui.DrawPreview(dc[i], i ? clipped : full, {0, 0});
  }
  GdiFlush();
  bool identical = true, contained = true, drawn = false;
  for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
    const int index = y * width + x;
    const DWORD actual = pixels[1][index] & 0x00ffffff;
    if (x < clipped.right && y < clipped.bottom) {
      identical &= actual == (pixels[0][index] & 0x00ffffff);
      drawn |= actual != 0x00eeeeee;
    } else contained &= actual == 0x00eeeeee;
  }
  for (int i = 0; i < 2; ++i) {
    SelectObject(dc[i], old[i]); DeleteObject(bitmap[i]); DeleteDC(dc[i]);
  }
  ui.Destroy(true); DestroyWindow(host);
  Check(drawn && identical && contained, "smaller viewport copies identical renderer pixels without rescaling or drawing outside bounds");
}

void PreeditWidth(bool horizontal, UINT dpi) {
  auto style = Style(horizontal);
  style.background_image_mode = weasel::UIStyle::IMAGE_FILL;
  style.max_width = 0;
  auto resources = std::make_shared<weasel::DirectWriteResources>(style, dpi);
  weasel::Status status; status.composing = true;
  CClientDC dc(nullptr);
  int baseline = 0, window_width = 0;
  for (int length : {4, 1, 2, 3, 5, 1}) {
    weasel::Context context;
    context.preedit.str.assign(length, L'\u4e2d');
    if (length >= 4) context.preedit.str.insert(2, 1, L' ');
    context.preedit.attributes.emplace_back(0, static_cast<int>(context.preedit.str.size()), weasel::HIGHLIGHTED);
    context.preedit.str += L'^';
    context.cinfo.candies.emplace_back(L"\u9999");
    context.cinfo.labels.emplace_back(L"1"); context.cinfo.comments.emplace_back(L"");
    std::unique_ptr<weasel::StandardLayout> layout;
    if (horizontal) layout = std::make_unique<weasel::HorizontalLayout>(style, context, status, resources);
    else layout = std::make_unique<weasel::VerticalLayout>(style, context, status, resources);
    layout->DoLayout(dc.m_hDC, resources);
    const int width = layout->GetPreeditRect().Width();
    if (!baseline) { baseline = width; window_width = layout->GetContentSize().cx; }
    if (length <= 4 && (width != baseline || layout->GetContentSize().cx != window_width))
      throw std::runtime_error("first four code lengths change panel width");
    if (length == 5 && width <= baseline) throw std::runtime_error("fifth code does not extend");
    if (length == 1 && layout->GetHilitedSize().cx >= width)
      throw std::runtime_error("reserved width changed actual highlighted text metrics");
  }
  Check(true, "1-4 codes reserve four-code width; fifth grows; deleting returns to baseline");
}

void NoAnnotations() {
  for (bool horizontal : {false, true}) for (auto mode : {weasel::UIStyle::IMAGE_FILL, weasel::UIStyle::IMAGE_SKIN}) {
    auto style = Style(horizontal); style.background_image_mode = mode;
    style.comment_font_point = 72;
    auto context = Context(7, false);
    weasel::Status status; status.composing = true;
    weasel::UI ui; ui.Update(context, status);
    for (const auto& comment : ui.ctx().cinfo.comments)
      Check(comment.str.empty(), "renderer discards legacy candidate annotations");
    auto resources = std::make_shared<weasel::DirectWriteResources>(style, 96);
    CSize sizes[2];
    for (int pass = 0; pass < 2; ++pass) {
      if (pass) for (auto& comment : context.cinfo.comments) comment.clear();
      std::unique_ptr<weasel::StandardLayout> layout;
      if (horizontal) layout = std::make_unique<weasel::HorizontalLayout>(style, context, status, resources);
      else layout = std::make_unique<weasel::VerticalLayout>(style, context, status, resources);
      CClientDC dc(nullptr); layout->DoLayout(dc.m_hDC, resources);
      sizes[pass] = layout->GetContentSize();
      for (int i = 0; i < 7; ++i)
        if (!layout->GetCandidateCommentRect(i).IsRectEmpty()) throw std::runtime_error("comment reserves layout space");
    }
    Check(sizes[0] == sizes[1], "image/skin horizontal/vertical annotations reserve no space");
  }
}

int main() {
  Gdiplus::GdiplusStartupInput input; ULONG_PTR token = 0;
  Gdiplus::GdiplusStartup(&token, &input, nullptr); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  _Module.Init(nullptr, GetModuleHandle(nullptr)); int result = 0;
  try {
    Pixels(); PreviewViewport(); PreviewPixels(); SkinPlacement(); DirectHandles(); NoAnnotations();
    for (UINT dpi : {96u, 144u}) {
      SmallSkin(false, dpi); SmallSkin(true, dpi);
      FontBoxResize(dpi);
      PreeditWidth(false, dpi); PreeditWidth(true, dpi);
      const auto hs = Layout(true, false, dpi), hl = Layout(true, true, dpi);
      const auto vs = Layout(false, false, dpi), vl = Layout(false, true, dpi);
      Check(hs == CSize(640 * dpi / 96, 240 * dpi / 96) && vs == hs, "short input stays at original size until its text boundary");
      Check(hl.cx > hs.cx && hl.cy == hs.cy, "horizontal long input extends width without wrapping or changing artwork height");
      Check(vl.cy > vs.cy, "vertical candidate list extends height");
      Check(Layout(true, false, dpi) == hs, "shortening content retracts extension");
    }
    Check(true, "96/144 DPI text origins, candidate comments, highlight and click rectangles agree");
  } catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; result = 1; }
  _Module.Term(); CoUninitialize(); Gdiplus::GdiplusShutdown(token); return result;
}
