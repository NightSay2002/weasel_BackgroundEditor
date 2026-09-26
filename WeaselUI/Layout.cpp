#include "stdafx.h"
#include "Layout.h"
#include <SkinGeometry.h>
using namespace weasel;

Layout::Layout(const UIStyle& style,
               const Context& context,
               const Status& status,
               PDWR pDWR)
    : _style(style),
      _context(context),
      _status(status),
      candidates(_context.cinfo.candies),
      comments(_context.cinfo.comments),
      labels(_context.cinfo.labels),
      id(_context.cinfo.highlighted),
      candidates_count((int)candidates.size()),
      labelFontValid(!!(_style.label_font_point > 0)),
      textFontValid(!!(_style.font_point > 0)),
      cmtFontValid(false) {
  if (pDWR) {
    float scale = pDWR->dpiScaleLayout;
    _style.min_width = (int)(_style.min_width * scale);
    _style.min_height = (int)(_style.min_height * scale);
    _style.max_width = (int)(_style.max_width * scale);
    _style.max_height = (int)(_style.max_height * scale);
    _style.border = (int)(_style.border * scale);
    _style.margin_x = (int)(_style.margin_x * scale);
    _style.margin_y = (int)(_style.margin_y * scale);
    _style.spacing = (int)(_style.spacing * scale);
    _style.candidate_spacing = (int)(_style.candidate_spacing * scale);
    _style.hilite_spacing = (int)(_style.hilite_spacing * scale);
    _style.hilite_padding_x = (int)(_style.hilite_padding_x * scale);
    _style.hilite_padding_y = (int)(_style.hilite_padding_y * scale);
    _style.round_corner = (int)(_style.round_corner * scale);
    _style.round_corner_ex = (int)(_style.round_corner_ex * scale);
    _style.shadow_radius = (int)(_style.shadow_radius * scale);
    _style.shadow_offset_x = (int)(_style.shadow_offset_x * scale);
    _style.shadow_offset_y = (int)(_style.shadow_offset_y * scale);
    _style.skin_width = (int)(_style.skin_width * scale);
    _style.skin_height = (int)(_style.skin_height * scale);
    _style.skin_left = (int)(_style.skin_left * scale);
    _style.skin_top = (int)(_style.skin_top * scale);
    _style.skin_right = (int)(_style.skin_right * scale);
    _style.skin_bottom = (int)(_style.skin_bottom * scale);
    _style.skin_preedit_top = (int)(_style.skin_preedit_top * scale);
    _style.skin_preedit_bottom = (int)(_style.skin_preedit_bottom * scale);
    _style.skin_preedit_left = (int)(_style.skin_preedit_left * scale);
    _style.skin_preedit_right = (int)(_style.skin_preedit_right * scale);
    _style.skin_candidate_top = (int)(_style.skin_candidate_top * scale);
    _style.skin_candidate_bottom = (int)(_style.skin_candidate_bottom * scale);
    _style.skin_candidate_left = (int)(_style.skin_candidate_left * scale);
    _style.skin_candidate_right = (int)(_style.skin_candidate_right * scale);
  }
  preedit_padding_ = candidate_padding_ = CSize(_style.hilite_padding_x, _style.hilite_padding_y);
  if (_style.background_image_mode == UIStyle::IMAGE_SKIN && _style.skin_layout == 1) {
    const auto code = skin::TextPadding(skin::TextRegion(_style, true), _style.hilite_padding_x, _style.hilite_padding_y);
    const auto list = skin::TextPadding(skin::TextRegion(_style, false), _style.hilite_padding_x, _style.hilite_padding_y);
    preedit_padding_ = CSize(code.x, code.y);
    candidate_padding_ = CSize(list.x, list.y);
    _style.hilite_padding_x = list.x; _style.hilite_padding_y = list.y;
  }
  real_margin_x = ((abs(_style.margin_x) > _style.hilite_padding_x)
                       ? abs(_style.margin_x)
                       : _style.hilite_padding_x);
  real_margin_y = ((abs(_style.margin_y) > _style.hilite_padding_y)
                       ? abs(_style.margin_y)
                       : _style.hilite_padding_y);
  offsetX = offsetY = 0;
  if (_style.shadow_radius != 0) {
    offsetX = abs(_style.shadow_offset_x) + _style.shadow_radius * 2;
    offsetY = abs(_style.shadow_offset_y) + _style.shadow_radius * 2;
    if ((_style.shadow_offset_x != 0) || (_style.shadow_offset_y != 0)) {
      offsetX -= _style.shadow_radius / 2;
      offsetY -= _style.shadow_radius / 2;
    }
  }
  offsetX += _style.border * 2;
  offsetY += _style.border * 2;
  if (_style.background_image_mode == UIStyle::IMAGE_SKIN)
    offsetX = offsetY = 0;
  if (_style.background_image_mode == UIStyle::IMAGE_SKIN && _style.skin_layout == 1) {
    // Skin text follows its authored regions rather than the ordinary panel width.
    _style.max_width = _style.max_height = 0;
    _style.min_width = _style.min_height = 0;
  }
}

GraphicsRoundRectPath::GraphicsRoundRectPath(const CRect rc,
                                             int corner,
                                             bool roundTopLeft,
                                             bool roundTopRight,
                                             bool roundBottomRight,
                                             bool roundBottomLeft) {
  if (!(roundTopLeft || roundTopRight || roundBottomRight || roundBottomLeft) ||
      corner <= 0) {
    Gdiplus::Rect& rcp =
        Gdiplus::Rect(rc.left, rc.top, rc.Width(), rc.Height());
    AddRectangle(rcp);
  } else {
    int cnx = ((corner * 2 <= rc.Width()) ? corner : (rc.Width() / 2));
    int cny = ((corner * 2 <= rc.Height()) ? corner : (rc.Height() / 2));
    int elWid = 2 * cnx;
    int elHei = 2 * cny;
    AddArc(rc.left, rc.top, elWid * roundTopLeft, elHei * roundTopLeft, 180,
           90);
    AddLine(rc.left + cnx * roundTopLeft, rc.top,
            rc.right - cnx * roundTopRight, rc.top);

    AddArc(rc.right - elWid * roundTopRight, rc.top, elWid * roundTopRight,
           elHei * roundTopRight, 270, 90);
    AddLine(rc.right, rc.top + cny * roundTopRight, rc.right,
            rc.bottom - cny * roundBottomRight);

    AddArc(rc.right - elWid * roundBottomRight,
           rc.bottom - elHei * roundBottomRight, elWid * roundBottomRight,
           elHei * roundBottomRight, 0, 90);
    AddLine(rc.right - cnx * roundBottomRight, rc.bottom,
            rc.left + cnx * roundBottomLeft, rc.bottom);

    AddArc(rc.left, rc.bottom - elHei * roundBottomLeft,
           elWid * roundBottomLeft, elHei * roundBottomLeft, 90, 90);
    AddLine(rc.left, rc.top + cny * roundTopLeft, rc.left,
            rc.bottom - cny * roundBottomLeft);
  }
}

void GraphicsRoundRectPath::AddRoundRect(int left,
                                         int top,
                                         int width,
                                         int height,
                                         int cornerx,
                                         int cornery) {
  if (cornery > 0 && cornerx > 0) {
    int cnx = ((cornerx * 2 <= width) ? cornerx : (width / 2));
    int cny = ((cornery * 2 <= height) ? cornery : (height / 2));
    int elWid = 2 * cnx;
    int elHei = 2 * cny;
    AddArc(left, top, elWid, elHei, 180, 90);
    AddLine(left + cnx, top, left + width - cnx, top);

    AddArc(left + width - elWid, top, elWid, elHei, 270, 90);
    AddLine(left + width, top + cny, left + width, top + height - cny);

    AddArc(left + width - elWid, top + height - elHei, elWid, elHei, 0, 90);
    AddLine(left + width - cnx, top + height, left + cnx, top + height);

    AddArc(left, top + height - elHei, elWid, elHei, 90, 90);
    AddLine(left, top + cny, left, top + height - cny);
  } else {
    Gdiplus::Rect& rc = Gdiplus::Rect(left, top, width, height);
    AddRectangle(rc);
  }
}
