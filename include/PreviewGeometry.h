#pragma once
#include <windows.h>
#include <algorithm>

namespace weasel::preview {
struct Placement {
  POINT origin;
  POINT offset;
  SIZE overflow;
};

// Bounds are a viewport, never a target size for resampling the candidate bitmap.
inline Placement Place(const RECT& bounds, SIZE image, POINT offset, int padding) {
  const LONG width = (std::max)(0L, bounds.right - bounds.left - 2 * padding);
  const LONG height = (std::max)(0L, bounds.bottom - bounds.top - 2 * padding);
  Placement result{};
  result.overflow = {(std::max)(0L, image.cx - width),
                     (std::max)(0L, image.cy - height)};
  result.offset = {std::clamp(offset.x, 0L, result.overflow.cx),
                   std::clamp(offset.y, 0L, result.overflow.cy)};
  result.origin = {bounds.left + padding + (std::max)(0L, (width - image.cx) / 2) - result.offset.x,
                   bounds.top + padding + (std::max)(0L, (height - image.cy) / 2) - result.offset.y};
  return result;
}
}
