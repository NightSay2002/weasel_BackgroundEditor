#pragma once
#include <algorithm>
#include <cmath>

namespace weasel::skin {
// Insert copies of one source pixel; never rescale the artwork on either side.
inline int SourcePixel(int destination, int original, int expanded, int seam) {
  seam = std::clamp(seam, 0, original - 1);
  const int extra = (std::max)(0, expanded - original);
  if (destination < seam) return destination;
  if (destination <= seam + extra) return seam;
  return (std::min)(original - 1, destination - extra);
}
inline int SourcePixelDpi(int destination, int original, int expanded, int seam, int dpi) {
  seam = std::clamp(seam, 0, original - 1);
  const int base = (std::max)(1, original * dpi / 96);
  const int extra = (std::max)(0, expanded - base);
  const int start = seam * dpi / 96, end = (seam + 1) * dpi / 96;
  if (destination >= start && destination < end + extra) return seam;
  const int mapped = ((destination < start ? destination : destination - extra) * 96 + 48) / dpi;
  return std::clamp(mapped, 0, original - 1);
}
struct Region {
  int left, top, right, bottom;
  int Width() const { return right - left; }
  int Height() const { return bottom - top; }
};
struct Padding { int x, y; };
inline Padding TextPadding(const Region& area, int x, int y) {
  return {std::clamp(x, 0, (area.Width() - 1) / 4),
          std::clamp(y, 0, (area.Height() - 1) / 4)};
}
inline Region FromInsets(int width, int height, int left, int top, int right, int bottom) {
  left = std::clamp(left, 0, width - 1);
  top = std::clamp(top, 0, height - 1);
  return {left, top, std::clamp(width - right, left + 1, width),
          std::clamp(height - bottom, top + 1, height)};
}
template <class Style>
inline Region TextRegion(const Style& s, bool code, float scale = 1) {
  return FromInsets((std::max)(1, static_cast<int>(s.skin_width * scale)),
                    (std::max)(1, static_cast<int>(s.skin_height * scale)),
                    static_cast<int>((code ? s.skin_preedit_left : s.skin_candidate_left) * scale),
                    static_cast<int>((code ? s.skin_preedit_top : s.skin_candidate_top) * scale),
                    static_cast<int>((code ? s.skin_preedit_right : s.skin_candidate_right) * scale),
                    static_cast<int>((code ? s.skin_preedit_bottom : s.skin_candidate_bottom) * scale));
}
// Client-pixel hit testing keeps handles equally easy to grab at every image zoom.
inline int HitHandle(const Region& code, const Region& list, int seam_x, int seam_y,
                     int x, int y, int radius, int selected) {
  const int xs[] = {code.left, list.left, code.right, list.right};
  const int ys[] = {code.top, list.top, code.bottom, list.bottom};
  int hit = -1, nearest = radius * radius + 1;
  for (int i = 0; i < 4; ++i) {
    const int distance = (x - xs[i]) * (x - xs[i]) + (y - ys[i]) * (y - ys[i]);
    if (distance <= radius * radius && (distance < nearest || (distance == nearest && i == selected))) {
      nearest = distance; hit = i;
    }
  }
  if (hit >= 0) return hit;
  const int dx = std::abs(x - seam_x), dy = std::abs(y - seam_y);
  if (dx > radius && dy > radius) return -1;
  if (dx == dy && (selected == 4 || selected == 5)) return selected;
  return dx <= dy ? 4 : 5;
}
struct Growth { int x = 0, y = 0; };
inline void Include(Growth& growth, const Region& area, int width, int height) {
  growth.x = (std::max)(growth.x, width - area.Width());
  growth.y = (std::max)(growth.y, height - area.Height());
}
enum class PlacementIssue { none, overlap, horizontal_sample, vertical_sample };
inline PlacementIssue CheckPlacement(const Region& code, const Region& list,
                                     int sample_x, int sample_y) {
  if (code.bottom > list.top) return PlacementIssue::overlap;
  if (sample_x >= (std::min)(code.right, list.right)) return PlacementIssue::horizontal_sample;
  // A sample just before the list origin is valid: the text itself stays fixed.
  if (sample_y < code.bottom || sample_y >= list.bottom) return PlacementIssue::vertical_sample;
  return PlacementIssue::none;
}
}
