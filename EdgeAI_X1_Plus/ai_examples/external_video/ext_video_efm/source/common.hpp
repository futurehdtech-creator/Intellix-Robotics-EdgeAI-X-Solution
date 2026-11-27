#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
namespace ext {
inline void need(bool b, const std::string &s) {
  if (!b)
    throw std::runtime_error(s);
}
struct Frame {
  uint64_t seq = 0, pts_ns = 0, duration_ns = 0;
  int w = 0, h = 0;
  std::vector<uint8_t> nv12;
};
struct Letterbox {
  int nw, nh, cw, ch, left, top, sw, sh;
  static Letterbox make(int w, int h, int n, int m, bool keep = true) {
    need(w > 0 && h > 0 && n > 0 && m > 0, "invalid dimensions");
    double s = std::min(double(n) / w, double(m) / h);
    int cw = keep ? int(std::round(w * s)) : n,
        ch = keep ? int(std::round(h * s)) : m;
    return {n, m, cw, ch, (n - cw) / 2, (m - ch) / 2, w, h};
  }
  double x(double u) const { return (u - left) * sw / cw; }
  double y(double v) const { return (v - top) * sh / ch; }
};
struct Box {
  double x0, y0, x1, y1, score;
  int cls;
  std::vector<double> kpt;
};
inline Box from_network_xyxy(const Letterbox &lb, double x, double y, double xx,
                             double yy, double score, int cls = 0) {
  return {std::clamp(lb.x(x), 0., double(lb.sw - 1)),
          std::clamp(lb.y(y), 0., double(lb.sh - 1)),
          std::clamp(lb.x(xx), 0., double(lb.sw - 1)),
          std::clamp(lb.y(yy), 0., double(lb.sh - 1)),
          score,
          cls,
          {}};
}
inline Box from_face_cxcywh(const Letterbox &lb, double cx, double cy, double w,
                            double h, double score) {
  return from_network_xyxy(lb, cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2,
                           score);
}
inline void pixel(Frame &f, int x, int y, int cls, int alpha = 256) {
  if (x < 0 || y < 0 || x >= f.w || y >= f.h)
    return;
  static const int colors[6][3] = {{180, 80, 200},  {210, 50, 90},
                                   {140, 200, 60},  {200, 160, 200},
                                   {110, 190, 190}, {230, 128, 128}};
  auto c = colors[unsigned(cls) % 6];
  size_t yi = size_t(y) * f.w + x,
         uv = size_t(f.w) * f.h + size_t(y / 2) * f.w + (x & ~1);
  f.nv12[yi] = (f.nv12[yi] * (256 - alpha) + c[0] * alpha) / 256;
  f.nv12[uv] = (f.nv12[uv] * (256 - alpha) + c[1] * alpha) / 256;
  f.nv12[uv + 1] = (f.nv12[uv + 1] * (256 - alpha) + c[2] * alpha) / 256;
}
inline void line(Frame &f, int x, int y, int xx, int yy, int c) {
  x = std::max(0, std::min(f.w - 1, x));
  xx = std::max(0, std::min(f.w - 1, xx));
  y = std::max(0, std::min(f.h - 1, y));
  yy = std::max(0, std::min(f.h - 1, yy));
  int dx = std::abs(xx - x), sx = x < xx ? 1 : -1, dy = -std::abs(yy - y),
      sy = y < yy ? 1 : -1, e = dx + dy;
  for (;;) {
    pixel(f, x, y, c);
    pixel(f, x + 1, y, c);
    if (x == xx && y == yy)
      break;
    int q = 2 * e;
    if (q >= dy) {
      e += dy;
      x += sx;
    }
    if (q <= dx) {
      e += dx;
      y += sy;
    }
  }
}
inline void text(Frame &f, int x, int y, const std::string &s) {
  // Small numeric labels: class ID and confidence. Complete labels remain in
  // metadata.
  static const uint16_t digits[10] = {0x7b6f, 0x2492, 0x73e7, 0x73cf, 0x5bc9,
                                      0x79cf, 0x79ef, 0x7249, 0x7bef, 0x7bcf};
  for (char ch : s) {
    if (ch >= '0' && ch <= '9') {
      auto bits = digits[ch - '0'];
      for (int j = 0; j < 5; j++)
        for (int i = 0; i < 3; i++)
          if (bits & (1 << (14 - j * 3 - i)))
            for (int b = 0; b < 3; b++)
              for (int a = 0; a < 3; a++)
                pixel(f, x + i * 3 + a, y + j * 3 + b, 5);
    } else if (ch == '.')
      for (int a = 0; a < 3; a++)
        pixel(f, x + a, y + 14, 5);
    x += 12;
  }
}
inline void box(Frame &f, const Box &b) {
  line(f, b.x0, b.y0, b.x1, b.y0, b.cls);
  line(f, b.x1, b.y0, b.x1, b.y1, b.cls);
  line(f, b.x1, b.y1, b.x0, b.y1, b.cls);
  line(f, b.x0, b.y1, b.x0, b.y0, b.cls);
  text(f, std::max(0, int(b.x0)), std::max(0, int(b.y0) - 18),
       std::to_string(b.cls) + " " + std::to_string(int(b.score * 100)));
}
inline void mosaic(Frame &f, const Box &b) {
  int x0 = std::max(0, int(b.x0) & ~1), y0 = std::max(0, int(b.y0) & ~1),
      x1 = std::min(f.w, int(std::ceil(b.x1))),
      y1 = std::min(f.h, int(std::ceil(b.y1)));
  for (int y = y0; y < y1; y += 16)
    for (int x = x0; x < x1; x += 16) {
      int xe = std::min(x + 16, x1), ye = std::min(y + 16, y1);
      unsigned sum = 0, n = 0;
      for (int j = y; j < ye; j++)
        for (int i = x; i < xe; i++) {
          sum += f.nv12[size_t(j) * f.w + i];
          n++;
        }
      for (int j = y; j < ye; j++)
        for (int i = x; i < xe; i++)
          f.nv12[size_t(j) * f.w + i] = sum / std::max(1u, n);
      for (int j = y / 2; j < (ye + 1) / 2; j++)
        for (int i = x; i < xe; i++)
          f.nv12[size_t(f.w) * f.h + size_t(j) * f.w + i] = 128;
    }
}
inline void mask(Frame &f, const std::vector<uint8_t> &map, int mw, int mh,
                 const Letterbox &lb) {
  need(map.size() == size_t(mw) * mh, "mask size mismatch");
  for (int y = 0; y < f.h; y += 2)
    for (int x = 0; x < f.w; x += 2) {
      int my = std::min(mh - 1,
                        int((double(y) * lb.ch / f.h + lb.top) * mh / lb.nh));
      int mx = std::min(mw - 1,
                        int((double(x) * lb.cw / f.w + lb.left) * mw / lb.nw));
      int c = map[size_t(my) * mw + mx];
      if (!c)
        continue;
      // Blend Y separately; update the shared chroma pair only once per 2x2
      // block.
      static const int colors[6][3] = {{180, 80, 200},  {210, 50, 90},
                                       {140, 200, 60},  {200, 160, 200},
                                       {110, 190, 190}, {230, 128, 128}};
      auto col = colors[unsigned(c - 1) % 6];
      for (int j = y; j < y + 2; j++)
        for (int i = x; i < x + 2; i++) {
          auto &v = f.nv12[size_t(j) * f.w + i];
          v = (v * 3 + col[0] * 2) / 5;
        }
      size_t uv = size_t(f.w) * f.h + size_t(y / 2) * f.w + x;
      f.nv12[uv] = (f.nv12[uv] * 3 + col[1] * 2) / 5;
      f.nv12[uv + 1] = (f.nv12[uv + 1] * 3 + col[2] * 2) / 5;
    }
}
inline void me_down(uint8_t *dst, int pitch, int dw, int dh, const uint8_t *src,
                    int sp, int w, int h, int factor) {
  need(dst && dw > 0 && dh > 0 && pitch >= dw, "invalid ME layout");
  for (int j = 0; j < dh; j++) {
    for (int i = 0; i < dw; i++) {
      int sx = std::min(w - 1, i * factor), sy = std::min(h - 1, j * factor),
          sum = 0, n = 0;
      for (int y = sy; y < std::min(h, sy + factor); y++)
        for (int x = sx; x < std::min(w, sx + factor); x++) {
          sum += src[size_t(y) * sp + x];
          n++;
        }
      dst[size_t(j) * pitch + i] = (sum + n / 2) / n;
    }
    std::fill(dst + size_t(j) * pitch + dw, dst + size_t(j + 1) * pitch,
              dst[size_t(j) * pitch + dw - 1]);
  }
}
inline uint64_t ns90k(uint64_t ns) {
  return ns / 1000000000 * 90000 + (ns % 1000000000) * 90000 / 1000000000;
}
struct Timeline {
  bool started = false;
  uint64_t first = 0, last = 0, base = 0, last90k = 0;
  uint64_t map(uint64_t pts, uint64_t hw) {
    if (!started) {
      started = true;
      first = last = pts;
      base = last90k = hw;
      return hw;
    }
    need(
        pts > last,
        "duplicate/backward decoded PTS: stop rather than reuse stale results");
    uint64_t delta = ns90k(pts - first);
    need(delta <= UINT64_MAX - base, "90 kHz timeline overflow");
    uint64_t result = base + delta;
    need(result > last90k, "source PTS interval below one 90 kHz tick");
    last = pts;
    last90k = result;
    return result;
  }
};
} // namespace ext
