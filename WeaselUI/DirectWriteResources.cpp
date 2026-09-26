#include "stdafx.h"
#include <string>
#include <algorithm>
#include <map>
#include <WeaselUI.h>
#include <CustomFontCollection.h>
#include <SkinGeometry.h>

using namespace weasel;
#define STYLEORWEIGHT (L":[^:]*[^a-f0-9:]+[^:]*")

vector<wstring> ws_split(const wstring& in, const wstring& delim) {
  std::wregex re{delim};
  return vector<wstring>{
      std::wsregex_token_iterator(in.begin(), in.end(), re, -1),
      std::wsregex_token_iterator()};
}

DirectWriteResources::DirectWriteResources(weasel::UIStyle& style,
                                           UINT dpi = 96)
    : _style(style),
      dpiScaleFontPoint(0),
      dpiScaleLayout(0),
      pD2d1Factory(NULL),
      pDWFactory(NULL),
      pRenderTarget(NULL),
      pBrush(NULL),
      pTextLayout(NULL),
      pPreeditTextFormat(NULL),
      pTextFormat(NULL),
      pLabelTextFormat(NULL),
      pCommentTextFormat(NULL) {
  D2D1_TEXT_ANTIALIAS_MODE mode =
      _style.antialias_mode <= 3
          ? (D2D1_TEXT_ANTIALIAS_MODE)(_style.antialias_mode)
          : D2D1_TEXT_ANTIALIAS_MODE_FORCE_DWORD;  // prepare d2d1 resources
                                                   // create factory
  HR(::D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED,
                         pD2d1Factory.ReleaseAndGetAddressOf()));
  // create IDWriteFactory
  HR(DWriteCreateFactory(
      DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
      reinterpret_cast<IUnknown**>(pDWFactory.ReleaseAndGetAddressOf())));
  pCustomFonts = fonts::Collection(pDWFactory.Get(),
                                  fonts::Files(fonts::Directory()));
  /* ID2D1HwndRenderTarget */
  const D2D1_PIXEL_FORMAT format = D2D1::PixelFormat(
      DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
  const D2D1_RENDER_TARGET_PROPERTIES properties =
      D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, format);
  HR(pD2d1Factory->CreateDCRenderTarget(&properties, &pRenderTarget));
  pRenderTarget->SetTextAntialiasMode(mode);
  pRenderTarget->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
  HR(pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f),
                                          pBrush.ReleaseAndGetAddressOf()));
  // get the dpi information
  dpiScaleFontPoint = dpiScaleLayout = (float)dpi;
  dpiScaleFontPoint /= 72.0f;
  dpiScaleLayout /= 96.0f;

  InitResources(style, dpi);
}

DirectWriteResources::~DirectWriteResources() {}

HRESULT DirectWriteResources::InitResources(const wstring& label_font_face,
                                            const int& label_font_point,
                                            const wstring& font_face,
                                            const int& font_point,
                                            const wstring& comment_font_face,
                                            const int& comment_font_point,
                                            const bool& vertical_text) {
  // prepare d2d1 resources
  DWRITE_WORD_WRAPPING wrapping =
      ((_style.max_width == 0 &&
        _style.layout_type != UIStyle::LAYOUT_VERTICAL_TEXT) ||
       (_style.max_height == 0 &&
        _style.layout_type == UIStyle::LAYOUT_VERTICAL_TEXT))
          ? DWRITE_WORD_WRAPPING_NO_WRAP
          : DWRITE_WORD_WRAPPING_WHOLE_WORD;
  DWRITE_WORD_WRAPPING wrapping_preedit =
      ((_style.max_width == 0 &&
        _style.layout_type != UIStyle::LAYOUT_VERTICAL_TEXT) ||
       (_style.max_height == 0 &&
        _style.layout_type == UIStyle::LAYOUT_VERTICAL_TEXT))
          ? DWRITE_WORD_WRAPPING_NO_WRAP
          : DWRITE_WORD_WRAPPING_CHARACTER;
  if (_style.background_image_mode == UIStyle::IMAGE_SKIN && _style.skin_layout == 1)
    wrapping = wrapping_preedit = DWRITE_WORD_WRAPPING_NO_WRAP;
  DWRITE_FLOW_DIRECTION flow = _style.vertical_text_left_to_right
                                   ? DWRITE_FLOW_DIRECTION_LEFT_TO_RIGHT
                                   : DWRITE_FLOW_DIRECTION_RIGHT_TO_LEFT;

  // set main font a invalid font name, to make every font range customizable
  const wstring _mainFontFace = L"_InvalidFontName_";
  DWRITE_FONT_WEIGHT fontWeight = DWRITE_FONT_WEIGHT_NORMAL;
  DWRITE_FONT_STYLE fontStyle = DWRITE_FONT_STYLE_NORMAL;
  // convert percentage to float
  float linespacing = dpiScaleFontPoint * ((float)_style.linespacing / 100.0f);
  float baseline = dpiScaleFontPoint * ((float)_style.baseline / 100.0f);
  if (_style.layout_type == UIStyle::LAYOUT_VERTICAL_TEXT)
    baseline = linespacing / 2;

  auto init_font = [&](const wstring& fontface, float fontpoint,
                       ComPtr<IDWriteTextFormat1>& _pTextFormat,
                       DWRITE_WORD_WRAPPING wrap) {
    vector<wstring> fontFaceStrVector;
    // text font text format set up
    fontFaceStrVector = ws_split(fontface, L",");
    // setup weight and style by the first unit of fontface setting string
    _ParseFontFace(fontface, fontWeight, fontStyle);
    fontFaceStrVector[0] =
        std::regex_replace(fontFaceStrVector[0],
                           std::wregex(STYLEORWEIGHT, std::wregex::icase), L"");
    // create text format with invalid font point will 'FAILED', no HR
    pDWFactory->CreateTextFormat(_mainFontFace.c_str(), NULL, fontWeight,
                                 fontStyle, DWRITE_FONT_STRETCH_NORMAL,
                                 fontpoint * dpiScaleFontPoint, L"",
                                 reinterpret_cast<IDWriteTextFormat**>(
                                     _pTextFormat.ReleaseAndGetAddressOf()));
    if (_pTextFormat != NULL) {
      if (vertical_text) {
        HR(_pTextFormat->SetFlowDirection(flow));
        HR(_pTextFormat->SetReadingDirection(
            DWRITE_READING_DIRECTION_TOP_TO_BOTTOM));
        HR(_pTextFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING));
      } else
        HR(_pTextFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING));

      HR(_pTextFormat->SetParagraphAlignment(
          DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
      HR(_pTextFormat->SetWordWrapping(wrapping));
      _SetFontFallback(_pTextFormat, fontFaceStrVector);
      if (_style.linespacing && _style.baseline)
        _pTextFormat->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM,
                                     fontpoint * linespacing,
                                     fontpoint * baseline);
    }
    decltype(fontFaceStrVector)().swap(fontFaceStrVector);
  };
  init_font(font_face, font_point, pTextFormat, wrapping);
  init_font(font_face, font_point, pPreeditTextFormat, wrapping_preedit);
  init_font(label_font_face, label_font_point, pLabelTextFormat, wrapping);
  init_font(comment_font_face, comment_font_point, pCommentTextFormat,
            wrapping);
  if (_style.background_image_mode == UIStyle::IMAGE_SKIN && _style.skin_layout == 1 &&
      _style.skin_width > 0 && _style.skin_height > 0) {
    // Fit fixed reference text, never the changing composition: typing must
    // extend the skin rather than continually shrink its font.
    auto measure = [&](IDWriteTextFormat1* format, const std::wstring& text, float scale) {
      CSize size(0, 0);
      if (!format || text.empty()) return size;
      ComPtr<IDWriteTextLayout> layout;
      if (FAILED(pDWFactory->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()),
                  format, 100000, 100000, layout.GetAddressOf()))) return size;
      layout->SetFontSize(format->GetFontSize() * scale, {0, static_cast<UINT32>(text.size())});
      DWRITE_LINE_SPACING_METHOD method; FLOAT spacing, baseline;
      if (SUCCEEDED(format->GetLineSpacing(&method, &spacing, &baseline)) && method == DWRITE_LINE_SPACING_METHOD_UNIFORM)
        layout->SetLineSpacing(method, spacing * scale, baseline * scale);
      DWRITE_TEXT_METRICS metrics{};
      if (FAILED(layout->GetMetrics(&metrics))) return size;
      size.cx = static_cast<int>(std::ceil(metrics.widthIncludingTrailingWhitespace));
      size.cy = static_cast<int>(std::ceil(metrics.height));
      layout->SetMaxWidth(metrics.widthIncludingTrailingWhitespace);
      layout->SetMaxHeight(metrics.height);
      DWRITE_OVERHANG_METRICS overhang{};
      if (SUCCEEDED(layout->GetOverhangMetrics(&overhang))) {
        for (float value : {overhang.left, overhang.right}) if (value > 0) size.cx += static_cast<int>(value + 1);
        for (float value : {overhang.top, overhang.bottom}) if (value > 0) size.cy += static_cast<int>(value + 1);
      }
      return size;
    };
    const int gap = static_cast<int>(_style.hilite_spacing * dpiScaleLayout);
    auto fit = [&](bool code, auto measure_group) {
      const auto area = skin::TextRegion(_style, code, dpiScaleLayout);
      const auto pad = skin::TextPadding(area, static_cast<int>(_style.hilite_padding_x * dpiScaleLayout),
                                               static_cast<int>(_style.hilite_padding_y * dpiScaleLayout));
      const int width = area.Width() - 2 * pad.x, height = area.Height() - 2 * pad.y;
      auto base = measure_group(1.0f);
      float scale = (std::min)(static_cast<float>(width) / (std::max)(1L, base.cx),
                               static_cast<float>(height) / (std::max)(1L, base.cy));
      // Rounding and glyph overhang do not scale continuously. Search for the
      // largest fitting size instead of rounding to whole point sizes.
      float low = 0.001f, high = (std::max)(0.002f, scale * 2);
      for (int i = 0; i < 12; ++i) {
        const float middle = (low + high) / 2;
        const auto size = measure_group(middle);
        if (size.cx <= width && size.cy <= height) low = middle;
        else high = middle;
      }
      return low;
    };
    const float code_scale = fit(true, [&](float scale) {
      auto code = measure(pPreeditTextFormat.Get(), L"中中 中中", scale);
      const auto cursor = measure(pPreeditTextFormat.Get(), L"^", scale);
      const auto glyphs = measure(pPreeditTextFormat.Get(), L"竹日中木口香白自首百皆皇", scale);
      code.cx += cursor.cx + gap; code.cy = (std::max)({code.cy, cursor.cy, glyphs.cy});
      return code;
    });
    wchar_t label[128]{};
    swprintf_s(label, _style.label_text_format.c_str(), L"1");
    const float list_scale = fit(false, [&](float scale) {
      const auto label_size = measure(pLabelTextFormat.Get(), label, scale);
      const auto word = measure(pTextFormat.Get(), L"香", scale);
      return CSize(label_size.cx + word.cx + (label_size.cx ? gap : 0),
                   (std::max)(label_size.cy, word.cy));
    });
    init_font(font_face, font_point * code_scale, pPreeditTextFormat, wrapping_preedit);
    init_font(font_face, font_point * list_scale, pTextFormat, wrapping);
    init_font(label_font_face, label_font_point * list_scale, pLabelTextFormat, wrapping);
    init_font(comment_font_face, comment_font_point * list_scale, pCommentTextFormat, wrapping);
  }
  return S_OK;
}

HRESULT DirectWriteResources::InitResources(const UIStyle& style,
                                            const UINT& dpi = 96) {
  _style = style;
  if (dpi) {
    dpiScaleFontPoint = dpi / 72.0f;
    dpiScaleLayout = dpi / 96.0f;
  }
  return InitResources(style.label_font_face, style.label_font_point,
                       style.font_face, style.font_point,
                       style.comment_font_face, style.comment_font_point,
                       style.layout_type == UIStyle::LAYOUT_VERTICAL_TEXT);
}

void weasel::DirectWriteResources::SetDpi(const UINT& dpi) {
  dpiScaleFontPoint = dpi / 72.0f;
  dpiScaleLayout = dpi / 96.0f;

  InitResources(_style);
}

static wstring _MatchWordsOutLowerCaseTrim1st(const wstring& wstr,
                                              const wstring& pat) {
  wstring mat = L"";
  std::wsmatch mc;
  std::wregex pattern(pat, std::wregex::icase);
  wstring::const_iterator iter = wstr.cbegin();
  wstring::const_iterator end = wstr.cend();
  while (regex_search(iter, end, mc, pattern)) {
    for (const auto& m : mc) {
      mat = m;
      mat = mat.substr(1);
      break;
    }
    iter = mc.suffix().first;
  }
  wstring res;
  std::transform(mat.begin(), mat.end(), std::back_inserter(res), ::tolower);
  return res;
}

void DirectWriteResources::_ParseFontFace(const wstring& fontFaceStr,
                                          DWRITE_FONT_WEIGHT& fontWeight,
                                          DWRITE_FONT_STYLE& fontStyle) {
  const wstring patWeight(
      L"(:thin|:extra_light|:ultra_light|:light|:semi_light|:medium|:demi_bold|"
      L":semi_bold|:bold|:extra_bold|:ultra_bold|:black|:heavy|:extra_black|:"
      L"ultra_black)");
  const std::map<wstring, DWRITE_FONT_WEIGHT> _mapWeight = {
      {L"thin", DWRITE_FONT_WEIGHT_THIN},
      {L"extra_light", DWRITE_FONT_WEIGHT_EXTRA_LIGHT},
      {L"ultra_light", DWRITE_FONT_WEIGHT_ULTRA_LIGHT},
      {L"light", DWRITE_FONT_WEIGHT_LIGHT},
      {L"semi_light", DWRITE_FONT_WEIGHT_SEMI_LIGHT},
      {L"medium", DWRITE_FONT_WEIGHT_MEDIUM},
      {L"demi_bold", DWRITE_FONT_WEIGHT_DEMI_BOLD},
      {L"semi_bold", DWRITE_FONT_WEIGHT_SEMI_BOLD},
      {L"bold", DWRITE_FONT_WEIGHT_BOLD},
      {L"extra_bold", DWRITE_FONT_WEIGHT_EXTRA_BOLD},
      {L"ultra_bold", DWRITE_FONT_WEIGHT_ULTRA_BOLD},
      {L"black", DWRITE_FONT_WEIGHT_BLACK},
      {L"heavy", DWRITE_FONT_WEIGHT_HEAVY},
      {L"extra_black", DWRITE_FONT_WEIGHT_EXTRA_BLACK},
      {L"normal", DWRITE_FONT_WEIGHT_NORMAL},
      {L"ultra_black", DWRITE_FONT_WEIGHT_ULTRA_BLACK}};
  wstring weight = _MatchWordsOutLowerCaseTrim1st(fontFaceStr, patWeight);
  auto it = _mapWeight.find(weight);
  fontWeight =
      (it != _mapWeight.end()) ? it->second : DWRITE_FONT_WEIGHT_NORMAL;

  const wstring patStyle(L"(:italic|:oblique|:normal)");
  const std::map<wstring, DWRITE_FONT_STYLE> _mapStyle = {
      {L"italic", DWRITE_FONT_STYLE_ITALIC},
      {L"oblique", DWRITE_FONT_STYLE_OBLIQUE},
      {L"normal", DWRITE_FONT_STYLE_NORMAL},
  };
  wstring style = _MatchWordsOutLowerCaseTrim1st(fontFaceStr, patStyle);
  auto it2 = _mapStyle.find(style);
  fontStyle = (it2 != _mapStyle.end()) ? it2->second : DWRITE_FONT_STYLE_NORMAL;
}

static UINT GetValue(const wstring& wstr, const int fallback) {
  try {
    return std::stoul(wstr.c_str(), 0, 16);
  } catch (...) {
    return fallback;
  }
}

void DirectWriteResources::_SetFontFallback(
    ComPtr<IDWriteTextFormat1>& textFormat,
    const vector<wstring>& fontVector) {
  ComPtr<IDWriteFontFallback> pSysFallback;
  HR(pDWFactory->GetSystemFontFallback(pSysFallback.ReleaseAndGetAddressOf()));
  ComPtr<IDWriteFontFallback> pFontFallback = NULL;
  ComPtr<IDWriteFontFallbackBuilder> pFontFallbackBuilder = NULL;
  HR(pDWFactory->CreateFontFallbackBuilder(
      pFontFallbackBuilder.ReleaseAndGetAddressOf()));
  vector<wstring> fallbackFontsVector;
  for (UINT32 i = 0; i < fontVector.size(); i++) {
    fallbackFontsVector = ws_split(fontVector[i], L":");
    wstring _fontFaceWstr, firstWstr, lastWstr;
    if (fallbackFontsVector.size() == 3) {
      _fontFaceWstr = fallbackFontsVector[0];
      firstWstr = fallbackFontsVector[1];
      lastWstr = fallbackFontsVector[2];
      if (lastWstr.empty())
        lastWstr = L"10ffff";
      if (firstWstr.empty())
        firstWstr = L"0";
    } else if (fallbackFontsVector.size() == 2)  // fontName : codepoint
    {
      _fontFaceWstr = fallbackFontsVector[0];
      firstWstr = fallbackFontsVector[1];
      if (firstWstr.empty())
        firstWstr = L"0";
      lastWstr = L"10ffff";
    } else if (fallbackFontsVector.size() ==
               1)  // if only font defined, use all range
    {
      _fontFaceWstr = fallbackFontsVector[0];
      firstWstr = L"0";
      lastWstr = L"10ffff";
    }
    UINT first = GetValue(firstWstr, 0), last = GetValue(lastWstr, 0x10ffff);
    DWRITE_UNICODE_RANGE range = {first, last};
    const WCHAR* familys = {_fontFaceWstr.c_str()};
    UINT32 custom_index = 0;
    BOOL custom_exists = FALSE;
    if (pCustomFonts)
      pCustomFonts->FindFamilyName(familys, &custom_index, &custom_exists);
    HR(pFontFallbackBuilder->AddMapping(
        &range, 1, &familys, 1, custom_exists ? pCustomFonts.Get() : nullptr));
    decltype(fallbackFontsVector)().swap(fallbackFontsVector);
  }
  // add system defalt font fallback
  HR(pFontFallbackBuilder->AddMappings(pSysFallback.Get()));
  HR(pFontFallbackBuilder->CreateFontFallback(
      pFontFallback.ReleaseAndGetAddressOf()));
  HR(textFormat->SetFontFallback(pFontFallback.Get()));
  decltype(fallbackFontsVector)().swap(fallbackFontsVector);
}
