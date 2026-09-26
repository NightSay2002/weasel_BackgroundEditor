#pragma once
#include "SkinGeometry.h"
#include <gdiplus.h>
#include <memory>
#include <vector>
#include <cstdint>

namespace weasel::skin {
inline std::unique_ptr<Gdiplus::Bitmap> RepeatBitmap(
    Gdiplus::Bitmap& source, int width, int height, int seam_x, int seam_y, int dpi = 96) {
  const int sw = source.GetWidth(), sh = source.GetHeight();
  if (sw <= 0 || sh <= 0 || width <= 0 || height <= 0 || dpi <= 0 ||
      static_cast<uint64_t>(width) * height > 32000000) return {};
  auto result = std::make_unique<Gdiplus::Bitmap>(width, height, PixelFormat32bppARGB);
  Gdiplus::BitmapData input{}, output{};
  Gdiplus::Rect from(0, 0, sw, sh), to(0, 0, width, height);
  if (source.LockBits(&from, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &input) != Gdiplus::Ok) return {};
  if (result->LockBits(&to, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &output) != Gdiplus::Ok) {
    source.UnlockBits(&input); return {};
  }
  std::vector<int> columns(width);
  for (int x = 0; x < width; ++x)
    columns[x] = SourcePixelDpi(x, sw, width, seam_x, dpi);
  for (int y = 0; y < height; ++y) {
    const int row = SourcePixelDpi(y, sh, height, seam_y, dpi);
    const auto* src = reinterpret_cast<const uint32_t*>(static_cast<const BYTE*>(input.Scan0) + row * input.Stride);
    auto* dst = reinterpret_cast<uint32_t*>(static_cast<BYTE*>(output.Scan0) + y * output.Stride);
    for (int x = 0; x < width; ++x) dst[x] = src[columns[x]];
  }
  result->UnlockBits(&output); source.UnlockBits(&input);
  return result;
}
}
