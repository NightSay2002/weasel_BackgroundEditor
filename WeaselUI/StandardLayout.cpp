#include "stdafx.h"
#include "StandardLayout.h"
#include <SkinGeometry.h>

using namespace weasel;

std::wstring StandardLayout::GetLabelText(const std::vector<Text>& labels,
                                          int id,
                                          const wchar_t* format) const {
  wchar_t buffer[128];
  swprintf_s<128>(buffer, format, labels.at(id).str.c_str());
  return std::wstring(buffer);
}

void weasel::StandardLayout::GetTextSizeDW(
    const std::wstring& text,
    size_t nCount,
    ComPtr<IDWriteTextFormat1>& pTextFormat,
    PDWR pDWR,
    LPSIZE lpSize) const {
  D2D1_SIZE_F sz;
  HRESULT hr = S_OK;

  if (pTextFormat == NULL || nCount == 0) {
    lpSize->cx = 0;
    lpSize->cy = 0;
    return;
  }
  // 创建文本布局
  if (_style.layout_type == UIStyle::LAYOUT_VERTICAL_TEXT)
    HR(pDWR->CreateTextLayout(text.c_str(), (int)nCount, pTextFormat.Get(),
                              0.0f, (float)_style.max_height));
  else
    HR(pDWR->CreateTextLayout(text.c_str(), (int)nCount, pTextFormat.Get(),
                              (float)_style.max_width, 0));

  if (_style.layout_type == UIStyle::LAYOUT_VERTICAL_TEXT) {
    DWRITE_FLOW_DIRECTION flow = _style.vertical_text_left_to_right
                                     ? DWRITE_FLOW_DIRECTION_LEFT_TO_RIGHT
                                     : DWRITE_FLOW_DIRECTION_RIGHT_TO_LEFT;
    HR(pDWR->SetLayoutReadingDirection(DWRITE_READING_DIRECTION_TOP_TO_BOTTOM));
    HR(pDWR->SetLayoutFlowDirection(flow));
  }
  // 获取文本尺寸
  DWRITE_TEXT_METRICS textMetrics;
  HR(pDWR->GetLayoutMetrics(&textMetrics));
  sz = D2D1::SizeF(ceil(textMetrics.widthIncludingTrailingWhitespace),
                   ceil(textMetrics.height));

  lpSize->cx = (int)sz.width;
  lpSize->cy = (int)sz.height;

  if (_style.layout_type != UIStyle::LAYOUT_VERTICAL_TEXT) {
    auto max_width = _style.max_width == 0
                         ? textMetrics.widthIncludingTrailingWhitespace
                         : _style.max_width;
    HR(pDWR->CreateTextLayout(text.c_str(), (int)nCount, pTextFormat.Get(),
                              max_width, textMetrics.height));
  } else {
    auto max_height =
        _style.max_height == 0 ? textMetrics.height : _style.max_height;
    HR(pDWR->CreateTextLayout(text.c_str(), (int)nCount, pTextFormat.Get(),
                              textMetrics.widthIncludingTrailingWhitespace,
                              max_height));
  }

  if (_style.layout_type == UIStyle::LAYOUT_VERTICAL_TEXT) {
    HR(pDWR->SetLayoutReadingDirection(DWRITE_READING_DIRECTION_TOP_TO_BOTTOM));
    HR(pDWR->SetLayoutFlowDirection(DWRITE_FLOW_DIRECTION_RIGHT_TO_LEFT));
  }
  DWRITE_OVERHANG_METRICS overhangMetrics;
  HR(pDWR->GetLayoutOverhangMetrics(&overhangMetrics));
  {
    if (overhangMetrics.left > 0)
      lpSize->cx += (LONG)(overhangMetrics.left + 1);
    if (overhangMetrics.right > 0)
      lpSize->cx += (LONG)(overhangMetrics.right + 1);
    if (overhangMetrics.top > 0)
      lpSize->cy += (LONG)(overhangMetrics.top + 1);
    if (overhangMetrics.bottom > 0)
      lpSize->cy += (LONG)(overhangMetrics.bottom + 1);
  }
}

CSize StandardLayout::GetPreeditSize(CDCHandle dc,
                                     const weasel::Text& text,
                                     ComPtr<IDWriteTextFormat1> pTextFormat,
                                     PDWR pDWR,
                                     bool reserve_code_width) {
  const std::wstring& preedit = text.str;
  const std::vector<weasel::TextAttribute>& attrs = text.attributes;
  CSize size(0, 0);
  if (!preedit.empty()) {
    weasel::TextRange range;
    for (size_t j = 0; j < attrs.size(); ++j)
      if (attrs[j].type == weasel::HIGHLIGHTED)
        _range = attrs[j].range;
    if (_range.start < _range.end) {
      std::wstring before_str = preedit.substr(0, _range.start);
      std::wstring hilited_str = preedit.substr(_range.start, _range.end);
      std::wstring after_str = preedit.substr(_range.end);
      GetTextSizeDW(before_str, before_str.length(), pTextFormat, pDWR,
                    &_beforesz);
      GetTextSizeDW(hilited_str, hilited_str.length(), pTextFormat, pDWR,
                    &_hilitedsz);
      GetTextSizeDW(after_str, after_str.length(), pTextFormat, pDWR,
                    &_aftersz);
      auto width_max = 0, height_max = 0;
      if (_style.layout_type == UIStyle::LAYOUT_VERTICAL_TEXT) {
        width_max = max(width_max, _beforesz.cx);
        width_max = max(width_max, _hilitedsz.cx);
        width_max = max(width_max, _aftersz.cx);
        height_max += _beforesz.cy + (_beforesz.cy > 0) * _style.hilite_spacing;
        height_max +=
            _hilitedsz.cy + (_hilitedsz.cy > 0) * _style.hilite_spacing;
        height_max += _aftersz.cy;
      } else {
        height_max = max(height_max, _beforesz.cy);
        height_max = max(height_max, _hilitedsz.cy);
        height_max = max(height_max, _aftersz.cy);
        width_max += _beforesz.cx + (_beforesz.cx > 0) * _style.hilite_spacing;
        width_max +=
            _hilitedsz.cx + (_hilitedsz.cx > 0) * _style.hilite_spacing;
        width_max += _aftersz.cx;
      }
      size.cx = width_max;
      size.cy = height_max;
    } else
      GetTextSizeDW(preedit, preedit.length(), pTextFormat, pDWR, &size);
  }
  if (reserve_code_width && !preedit.empty() && pTextFormat && pDWR) {
    // Rime's code row includes a segment separator and an unhighlighted soft
    // cursor. Reserve their widths too, without changing the actual text range.
    const auto width = [&](const std::wstring& value) -> LONG {
      ComPtr<IDWriteTextLayout> layout;
      if (FAILED(pDWR->pDWFactory->CreateTextLayout(value.c_str(), static_cast<UINT32>(value.size()),
                   pTextFormat.Get(), 100000.0f, 100000.0f, layout.GetAddressOf()))) return 0;
      DWRITE_TEXT_METRICS metrics{};
      if (FAILED(layout->GetMetrics(&metrics))) return 0;
      LONG result = static_cast<LONG>(std::ceil(metrics.widthIncludingTrailingWhitespace));
      layout->SetMaxWidth(metrics.widthIncludingTrailingWhitespace);
      layout->SetMaxHeight(metrics.height);
      DWRITE_OVERHANG_METRICS overhang{};
      if (SUCCEEDED(layout->GetOverhangMetrics(&overhang))) {
        if (overhang.left > 0) result += static_cast<LONG>(overhang.left + 1);
        if (overhang.right > 0) result += static_cast<LONG>(overhang.right + 1);
      }
      return result;
    };
    size.cx = (std::max)(size.cx, width(L"\u4e2d\u4e2d \u4e2d\u4e2d") + width(L"^")
                                  + _style.hilite_spacing);
  }
  return size;
}

// check if a candidate back path over _bgRect path
bool weasel::StandardLayout::_IsHighlightOverCandidateWindow(CRect& rc,
                                                             CDCHandle& dc) {
  GraphicsRoundRectPath bgPath(_bgRect, _style.round_corner_ex);
  GraphicsRoundRectPath hlPath(rc, _style.round_corner);

  Gdiplus::Region bgRegion(&bgPath);
  Gdiplus::Region hlRegion(&hlPath);
  Gdiplus::Region* tmpRegion = hlRegion.Clone();

  if (!tmpRegion)
    return false;
  tmpRegion->Xor(&bgRegion);
  tmpRegion->Exclude(&bgRegion);

  Gdiplus::Graphics g(dc);
  bool res = !tmpRegion->IsEmpty(&g);
  delete tmpRegion;
  tmpRegion = NULL;
  return res;
}

// prepare Hemispherical rounding info
void weasel::StandardLayout::_PrepareRoundInfo(CDCHandle& dc) {
  const int tmp[5] = {UIStyle::LAYOUT_VERTICAL, UIStyle::LAYOUT_HORIZONTAL,
                      UIStyle::LAYOUT_VERTICAL_TEXT, UIStyle::LAYOUT_VERTICAL,
                      UIStyle::LAYOUT_HORIZONTAL};
  int layout_type = tmp[_style.layout_type];
  bool textHemispherical = false, cand0Hemispherical = false;
  if (!_style.inline_preedit) {
    CRect textRect(_preeditRect);
    textRect.InflateRect(_style.hilite_padding_x, _style.hilite_padding_y);
    textHemispherical = _IsHighlightOverCandidateWindow(textRect, dc);
    const bool hilite_rd_info[3][2][4] = {
        // vertical
        {{textHemispherical, textHemispherical && (!candidates_count), false,
          false},
         {true, true, true, true}},
        // horizontal
        {{textHemispherical, textHemispherical && (!candidates_count), false,
          false},
         {true, true, true, true}},
        // vertical text
        {{textHemispherical && (!candidates_count), false, textHemispherical,
          false},
         {true, true, true, true}}};

    _textRoundInfo.IsTopLeftNeedToRound =
        hilite_rd_info[layout_type][!textHemispherical][0];
    _textRoundInfo.IsBottomLeftNeedToRound =
        hilite_rd_info[layout_type][!textHemispherical][1];
    _textRoundInfo.IsTopRightNeedToRound =
        hilite_rd_info[layout_type][!textHemispherical][2];
    _textRoundInfo.IsBottomRightNeedToRound =
        hilite_rd_info[layout_type][!textHemispherical][3];
    _textRoundInfo.Hemispherical = textHemispherical;
    if (_style.vertical_text_left_to_right &&
        _style.layout_type == UIStyle::LAYOUT_VERTICAL_TEXT) {
      std::swap(_textRoundInfo.IsTopLeftNeedToRound,
                _textRoundInfo.IsTopRightNeedToRound);
    }
  }

  if (candidates_count) {
    CRect cand0Rect(_candidateRects[0]);
    cand0Rect.InflateRect(_style.hilite_padding_x, _style.hilite_padding_y);
    cand0Hemispherical = _IsHighlightOverCandidateWindow(cand0Rect, dc);
    if (textHemispherical || cand0Hemispherical) {
      // if (current_hemispherical_dome_status) _textRoundInfo.Hemispherical =
      // true;
      //  level 0: m_style.layout_type == UIStyle::LAYOUT_HORIZONTAL
      //  level 1: m_style.inline_preedit
      //  level 2: BackType
      //  level 3: IsTopLeftNeedToRound, IsBottomLeftNeedToRound,
      //  IsTopRightNeedToRound, IsBottomRightNeedToRound
      const static bool is_to_round_corner[3][2][5][4] = {
          // LAYOUT_VERTICAL
          {// not inline_preedit
           {
               {false, false, false, false},  // FIRST_CAND
               {false, false, false, false},  // MID_CAND
               {false, true, false, true},    // LAST_CAND
               {false, true, false, true},    // ONLY_CAND
           },
           // inline_preedit
           {
               {true, false, true, false},    // FIRST_CAND
               {false, false, false, false},  // MID_CAND
               {false, true, false, true},    // LAST_CAND
               {true, true, true, true},      // ONLY_CAND
           }},
          // LAYOUT_HORIZONTAL
          {// not inline_preedit
           {
               {false, true, false, false},   // FIRST_CAND
               {false, false, false, false},  // MID_CAND
               {false, false, false, true},   // LAST_CAND
               {false, true, false, true},    // ONLY_CAND
           },
           // inline_preedit
           {
               {true, true, false, false},    // FIRST_CAND
               {false, false, false, false},  // MID_CAND
               {false, false, true, true},    // LAST_CAND
               {true, true, true, true},      // ONLY_CAND
           }},
          // LAYOUT_VERTICAL_TEXT
          {// not inline_preedit
           {
               {false, false, false, false},  // FIRST_CAND
               {false, false, false, false},  // MID_CAND
               {true, true, false, false},    // LAST_CAND
               {false, false, true, true},    // ONLY_CAND
           },
           // inline_preedit
           {
               {false, false, true, true},    // FIRST_CAND
               {false, false, false, false},  // MID_CAND
               {true, true, false, false},    // LAST_CAND
               {true, true, true, true},      // ONLY_CAND
           }},
      };
      for (auto i = 0; i < candidates_count; i++) {
        CRect hilite_rect(_candidateRects[i]);
        hilite_rect.InflateRect(_style.hilite_padding_x,
                                _style.hilite_padding_y);
        bool current_hemispherical_dome_status =
            _IsHighlightOverCandidateWindow(hilite_rect, dc);
        int type = 0;               // default FIRST_CAND
        if (candidates_count == 1)  // ONLY_CAND
          type = 3;
        else if (i != 0 && i != candidates_count - 1)  // MID_CAND
          type = 1;
        else if (i == candidates_count - 1)  // LAST_CAND
          type = 2;
        _roundInfo[i].IsTopLeftNeedToRound =
            is_to_round_corner[layout_type][_style.inline_preedit][type][0];
        _roundInfo[i].IsBottomLeftNeedToRound =
            is_to_round_corner[layout_type][_style.inline_preedit][type][1];
        _roundInfo[i].IsTopRightNeedToRound =
            is_to_round_corner[layout_type][_style.inline_preedit][type][2];
        _roundInfo[i].IsBottomRightNeedToRound =
            is_to_round_corner[layout_type][_style.inline_preedit][type][3];
        _roundInfo[i].Hemispherical = current_hemispherical_dome_status;
      }
      // fix round info for vetical text layout when vertical_text_left_to_right
      // is set
      if (_style.layout_type == UIStyle::LAYOUT_VERTICAL_TEXT &&
          _style.vertical_text_left_to_right) {
        if (_style.inline_preedit) {
          if (candidates_count > 1) {
            _roundInfo[candidates_count - 1].IsTopLeftNeedToRound =
                !_roundInfo[candidates_count - 1].IsTopLeftNeedToRound;
            _roundInfo[candidates_count - 1].IsTopRightNeedToRound =
                !_roundInfo[candidates_count - 1].IsTopRightNeedToRound;
            _roundInfo[candidates_count - 1].IsBottomLeftNeedToRound =
                !_roundInfo[candidates_count - 1].IsBottomLeftNeedToRound;
            _roundInfo[candidates_count - 1].IsBottomRightNeedToRound =
                !_roundInfo[candidates_count - 1].IsBottomRightNeedToRound;
            _roundInfo[0].IsTopLeftNeedToRound =
                !_roundInfo[0].IsTopLeftNeedToRound;
            _roundInfo[0].IsTopRightNeedToRound =
                !_roundInfo[0].IsTopRightNeedToRound;
            _roundInfo[0].IsBottomLeftNeedToRound =
                !_roundInfo[0].IsBottomLeftNeedToRound;
            _roundInfo[0].IsBottomRightNeedToRound =
                !_roundInfo[0].IsBottomRightNeedToRound;
          }
        } else {
          if (candidates_count > 1) {
            _roundInfo[candidates_count - 1].IsTopLeftNeedToRound =
                !_roundInfo[candidates_count - 1].IsTopLeftNeedToRound;
            _roundInfo[candidates_count - 1].IsTopRightNeedToRound =
                !_roundInfo[candidates_count - 1].IsTopRightNeedToRound;
            _roundInfo[candidates_count - 1].IsBottomLeftNeedToRound =
                !_roundInfo[candidates_count - 1].IsBottomLeftNeedToRound;
            _roundInfo[candidates_count - 1].IsBottomRightNeedToRound =
                !_roundInfo[candidates_count - 1].IsBottomRightNeedToRound;
          }
        }
      }
    }
  }
}

void StandardLayout::UpdateStatusIconLayout(int* width, int* height) {
  // rule 1. status icon is middle-aligned with preedit text or auxiliary text,
  // whichever comes first rule 2. there is a spacing between preedit/aux text
  // and the status icon rule 3. status icon is right aligned in WeaselPanel,
  // when [margin_x + width(preedit/aux) + spacing + width(icon) + margin_x] <
  // style.min_width
  if (ShouldDisplayStatusIcon()) {
    if (_style.layout_type == UIStyle::LAYOUT_VERTICAL_TEXT) {
      int top = 0, middle = 0;
      if (!_preeditRect.IsRectNull()) {
        top = _preeditRect.bottom + _style.spacing;
        middle = (_preeditRect.left + _preeditRect.right) / 2;
      } else if (!_auxiliaryRect.IsRectNull()) {
        top = _auxiliaryRect.bottom + _style.spacing;
        middle = (_auxiliaryRect.left + _auxiliaryRect.right) / 2;
      }
      if (top && middle) {
        int bottom_alignment = *height - real_margin_y - STATUS_ICON_SIZE;
        if (top > bottom_alignment) {
          *height = top + STATUS_ICON_SIZE + real_margin_y;
        } else {
          top = bottom_alignment;
        }
        _statusIconRect.SetRect(middle - STATUS_ICON_SIZE / 2 + 1, top,
                                middle + STATUS_ICON_SIZE,
                                top + STATUS_ICON_SIZE / 2 + 1);
      } else {
        _statusIconRect.SetRect(0, 0, STATUS_ICON_SIZE, STATUS_ICON_SIZE);
        _statusIconRect.OffsetRect(offsetX, offsetY);
        *width = STATUS_ICON_SIZE;
        *height =
            (_style.vertical_text_with_wrap ? offsetY : 0) + STATUS_ICON_SIZE;
      }
    } else {
      int left = 0, middle = 0;
      if (!_preeditRect.IsRectNull()) {
        left = _preeditRect.right + _style.spacing;
        middle = (_preeditRect.top + _preeditRect.bottom) / 2;
      } else if (!_auxiliaryRect.IsRectNull()) {
        left = _auxiliaryRect.right + _style.spacing;
        middle = (_auxiliaryRect.top + _auxiliaryRect.bottom) / 2;
      }
      if (left && middle) {
        int right_alignment = *width - real_margin_x - STATUS_ICON_SIZE;
        if (left > right_alignment) {
          *width = left + STATUS_ICON_SIZE + real_margin_x;
        } else {
          left = right_alignment;
        }
        _statusIconRect.SetRect(left, middle - STATUS_ICON_SIZE / 2 + 1,
                                left + STATUS_ICON_SIZE,
                                middle + STATUS_ICON_SIZE / 2 + 1);
      } else {
        _statusIconRect.SetRect(0, 0, STATUS_ICON_SIZE, STATUS_ICON_SIZE);
        _statusIconRect.OffsetRect(offsetX, offsetY);
        *width = *height = STATUS_ICON_SIZE;
      }
    }
  }
  if (IS_FULLSCREENLAYOUT(_style))
    _statusIconRect.OffsetRect(-_style.border, -_style.border);
}

void StandardLayout::ApplySkinLayout() {
  if (_style.background_image_mode != UIStyle::IMAGE_SKIN ||
      _style.skin_width <= 0 || _style.skin_height <= 0)
    return;

  auto include = [](CRect& bounds, const CRect& rect) {
    if (rect.IsRectEmpty()) return;
    if (bounds.IsRectEmpty())
      bounds = rect;
    else
      bounds.UnionRect(bounds, rect);
  };
  auto shift_if_present = [](CRect& rect, int x, int y) {
    if (!rect.IsRectEmpty()) rect.OffsetRect(x, y);
  };

  CRect preedit_bounds;
  preedit_bounds.SetRectEmpty();
  include(preedit_bounds, _preeditRect);
  include(preedit_bounds, _auxiliaryRect);

  CRect candidate_bounds;
  candidate_bounds.SetRectEmpty();
  for (int i = 0; i < candidates_count && i < MAX_CANDIDATES_COUNT; ++i)
    include(candidate_bounds, _candidateRects[i]);

  if (_style.skin_layout == 1) {
    // Regions are independent text origins and overflow thresholds in source pixels.
    // The geometry here also drives mouse hit testing, not only painted text.
    const auto preedit = skin::FromInsets(_style.skin_width, _style.skin_height,
        _style.skin_preedit_left, _style.skin_preedit_top,
        _style.skin_preedit_right, _style.skin_preedit_bottom);
    const auto candidate = skin::FromInsets(_style.skin_width, _style.skin_height,
        _style.skin_candidate_left, _style.skin_candidate_top,
        _style.skin_candidate_right, _style.skin_candidate_bottom);
    include(preedit_bounds, _prePageRect);
    include(preedit_bounds, _nextPageRect);
    include(preedit_bounds, _statusIconRect);
    const auto pp = GetPreeditPadding(), cp = GetCandidatePadding();
    skin::Growth growth;
    if (!preedit_bounds.IsRectEmpty())
      skin::Include(growth, preedit, preedit_bounds.Width() + 2 * pp.cx, preedit_bounds.Height() + 2 * pp.cy);
    if (!candidate_bounds.IsRectEmpty())
      skin::Include(growth, candidate, candidate_bounds.Width() + 2 * cp.cx, candidate_bounds.Height() + 2 * cp.cy);
    auto origin = [&](const skin::Region& region, const CRect& bounds, CSize padding) {
      // These are text origins, not pixels attached to the moving end cap.
      // Moving an origin by its own overflow cancels all newly available room.
      return CPoint(region.left + padding.cx - bounds.left, region.top + padding.cy - bounds.top);
    };
    const auto p = origin(preedit, preedit_bounds, pp), c = origin(candidate, candidate_bounds, cp);
    for (auto* rect : {&_preeditRect, &_auxiliaryRect, &_prePageRect, &_nextPageRect, &_statusIconRect})
      shift_if_present(*rect, p.x, p.y);
    for (int i = 0; i < candidates_count && i < MAX_CANDIDATES_COUNT; ++i) {
      _candidateRects[i].OffsetRect(c);
      _candidateLabelRects[i].OffsetRect(c);
      _candidateTextRects[i].OffsetRect(c);
      _candidateCommentRects[i].OffsetRect(c);
    }
    if (candidates_count > 0 && id >= 0 && id < candidates_count) _highlightRect = _candidateRects[id];
    _contentSize.SetSize(_style.skin_width + growth.x, _style.skin_height + growth.y);
    _contentRect.SetRect(0, 0, _contentSize.cx, _contentSize.cy);
    _bgRect = _contentRect;
    return;
  }

  int preedit_height = preedit_bounds.Height();
  if (!preedit_height && !candidate_bounds.IsRectEmpty())
    preedit_height = candidate_bounds.Height() /
                     (std::max)(1, candidates_count);

  const int preedit_dx = preedit_bounds.IsRectEmpty()
                             ? 0
                             : _style.skin_preedit_left - preedit_bounds.left;
  const int preedit_dy = preedit_bounds.IsRectEmpty()
                             ? 0
                             : _style.skin_preedit_top - preedit_bounds.top;
  shift_if_present(_preeditRect, preedit_dx, preedit_dy);
  shift_if_present(_auxiliaryRect, preedit_dx, preedit_dy);
  shift_if_present(_statusIconRect, preedit_dx, preedit_dy);
  shift_if_present(_prePageRect, preedit_dx, preedit_dy);
  shift_if_present(_nextPageRect, preedit_dx, preedit_dy);

  const int candidate_y = _style.skin_preedit_top + preedit_height +
                          _style.skin_preedit_bottom +
                          _style.skin_candidate_top;
  const int candidate_dx = candidate_bounds.IsRectEmpty()
                               ? 0
                               : _style.skin_candidate_left - candidate_bounds.left;
  const int candidate_dy = candidate_bounds.IsRectEmpty()
                               ? 0
                               : candidate_y - candidate_bounds.top;
  for (int i = 0; i < candidates_count && i < MAX_CANDIDATES_COUNT; ++i) {
    _candidateRects[i].OffsetRect(candidate_dx, candidate_dy);
    _candidateLabelRects[i].OffsetRect(candidate_dx, candidate_dy);
    _candidateTextRects[i].OffsetRect(candidate_dx, candidate_dy);
    _candidateCommentRects[i].OffsetRect(candidate_dx, candidate_dy);
  }
  if (candidates_count > 0 && id >= 0 && id < candidates_count)
    _highlightRect = _candidateRects[id];

  int width = _style.skin_width;
  int height = _style.skin_height;
  if (!preedit_bounds.IsRectEmpty())
    width = (std::max)(width, _style.skin_preedit_left +
                                 preedit_bounds.Width() +
                                 _style.skin_preedit_right);
  if (!candidate_bounds.IsRectEmpty()) {
    width = (std::max)(width, _style.skin_candidate_left +
                                 candidate_bounds.Width() +
                                 _style.skin_candidate_right);
    height = (std::max)(height, candidate_y + candidate_bounds.Height() +
                                   _style.skin_candidate_bottom);
  } else if (!preedit_bounds.IsRectEmpty()) {
    height = (std::max)(height, _style.skin_preedit_top +
                                   preedit_bounds.Height() +
                                   _style.skin_preedit_bottom);
  }
  if (!_statusIconRect.IsRectEmpty()) {
    width = (std::max)(width, static_cast<int>(_statusIconRect.right) +
                                 _style.skin_preedit_right);
    height = (std::max)(height, static_cast<int>(_statusIconRect.bottom) +
                                  _style.skin_preedit_bottom);
  }

  _contentSize.SetSize(width, height);
  _contentRect.SetRect(0, 0, width, height);
  _bgRect = _contentRect;
}

bool StandardLayout::IsInlinePreedit() const {
  return _style.inline_preedit &&
         (_style.client_caps & weasel::INLINE_PREEDIT_CAPABLE) != 0 &&
         _style.layout_type != UIStyle::LAYOUT_VERTICAL_FULLSCREEN &&
         _style.layout_type != UIStyle::LAYOUT_HORIZONTAL_FULLSCREEN;
}

bool StandardLayout::ShouldDisplayStatusIcon() const {
  // rule 1. emphasis ascii mode
  // rule 2. show status icon when switching mode
  // rule 3. always show status icon with tips
  // rule 4. rule 3 excluding tips FullScreenLayout with strings
  return ((_status.ascii_mode && !_style.inline_preedit) ||
          !_status.composing || !_context.aux.empty()) &&
         !((_style.layout_type == UIStyle::LAYOUT_HORIZONTAL_FULLSCREEN ||
            _style.layout_type == UIStyle::LAYOUT_VERTICAL_FULLSCREEN) &&
           !_context.aux.empty());
}
