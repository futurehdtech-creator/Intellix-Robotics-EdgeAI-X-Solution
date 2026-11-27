#pragma once
#include "common.hpp"
#if defined(__aarch64__)
#include <arm_neon.h>
#endif
namespace ext {
inline void pack_rgb_u8(const uint8_t *src, int sp, const Letterbox &lb,
                        uint8_t *dst, size_t dp, size_t bytes,
                        int channels = 3) {
  need((channels == 3 || channels == 4) && src && dst &&
           sp >= lb.cw * channels && dp >= size_t(lb.nw) &&
           bytes >= 3 * dp * lb.nh,
       "RGB pack layout mismatch");
  memset(dst, 0, bytes);
  for (int k = 0; k < 3; k++)
    for (int y = 0; y < lb.nh; y++)
      memset(dst + k * dp * lb.nh + y * dp, 114, lb.nw);
  for (int y = 0; y < lb.ch; y++) {
    const uint8_t *s = src + size_t(y) * sp;
    uint8_t *r = dst + size_t(y + lb.top) * dp + lb.left, *g = r + dp * lb.nh,
            *b = g + dp * lb.nh;
    int x = 0;
#if defined(__aarch64__)
    for (; x + 16 <= lb.cw; x += 16) {
      if (channels == 4) {
        auto v = vld4q_u8(s + 4 * x);
        vst1q_u8(r + x, v.val[0]);
        vst1q_u8(g + x, v.val[1]);
        vst1q_u8(b + x, v.val[2]);
      } else {
        auto v = vld3q_u8(s + 3 * x);
        vst1q_u8(r + x, v.val[0]);
        vst1q_u8(g + x, v.val[1]);
        vst1q_u8(b + x, v.val[2]);
      }
    }
#endif
    for (; x < lb.cw; x++) {
      r[x] = s[channels * x];
      g[x] = s[channels * x + 1];
      b[x] = s[channels * x + 2];
    }
  }
}
inline void me_down_fast(uint8_t *dst, int pitch, int dw, int dh,
                         const uint8_t *src, int sp, int w, int h, int factor) {
  need(dst && src && w > 0 && h > 0 && dw > 0 && dh > 0 && pitch >= dw &&
           sp >= w && factor > 0,
       "invalid ME layout");
  if (factor != 2 && factor != 4) {
    me_down(dst, pitch, dw, dh, src, sp, w, h, factor);
    return;
  }
  int full = std::min(dw, w / factor);
  for (int y = 0; y < dh; y++) {
    uint8_t *d = dst + size_t(y) * pitch;
    int sy = std::min(h - 1, y * factor), x = 0;
    if (sy + factor <= h) {
      const uint8_t *a = src + size_t(sy) * sp;
#if defined(__aarch64__)
      if (factor == 4)
        for (; x + 4 <= full; x += 4) {
          auto sums = vpaddlq_u8(vld1q_u8(a + x * 4));
          for (int j = 1; j < 4; j++)
            sums = vaddq_u16(sums, vpaddlq_u8(vld1q_u8(a + size_t(j) * sp + x * 4)));
          auto s = vpaddlq_u16(sums);
          auto z = vmovn_u16(vcombine_u16(
              vmovn_u32(vshrq_n_u32(vaddq_u32(s, vdupq_n_u32(8)), 4)),
              vdup_n_u16(0)));
          uint32_t out = vget_lane_u32(vreinterpret_u32_u8(z), 0);
          memcpy(d + x, &out, 4);
        }
      if (factor == 2)
        for (; x + 8 <= full; x += 8) {
          auto s = vaddq_u16(vpaddlq_u8(vld1q_u8(a + x * 2)),
                             vpaddlq_u8(vld1q_u8(a + sp + x * 2)));
          vst1_u8(d + x,
                  vmovn_u16(vshrq_n_u16(vaddq_u16(s, vdupq_n_u16(2)), 2)));
        }
#endif
      if (factor == 4)
        for (; x < full; x++) {
          int q = x * 4;
          unsigned sum = 0;
          for (int j = 0; j < 4; j++) {
            auto row = a + size_t(j) * sp + q;
            sum += row[0] + row[1] + row[2] + row[3];
          }
          d[x] = (sum + 8) >> 4;
        }
      else
        for (; x < full; x++) {
          int q = x * 2;
          d[x] = (a[q] + a[q + 1] + a[sp + q] + a[sp + q + 1] + 2) >> 2;
        }
    }
    for (; x < dw; x++) {
      int sx = std::min(w - 1, x * factor), sum = 0, n = 0;
      for (int j = sy; j < std::min(h, sy + factor); j++)
        for (int i = sx; i < std::min(w, sx + factor); i++) {
          sum += src[size_t(j) * sp + i];
          n++;
        }
      d[x] = (sum + n / 2) / n;
    }
    std::fill(d + dw, d + pitch, d[dw - 1]);
  }
}
} // namespace ext
