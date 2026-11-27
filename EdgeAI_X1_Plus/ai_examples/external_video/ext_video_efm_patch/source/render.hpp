#pragma once
#include "result.hpp"
namespace ext {
inline void draw_pose(Frame &f, const Box &b) {
  static const int edges[][2] = {{0, 1},   {0, 2},   {1, 3},   {2, 4},
                                 {5, 6},   {5, 7},   {7, 9},   {6, 8},
                                 {8, 10},  {5, 11},  {6, 12},  {11, 12},
                                 {11, 13}, {13, 15}, {12, 14}, {14, 16}};
  for (auto &e : edges)
    if (b.kpt[e[0] * 3 + 2] > .5 && b.kpt[e[1] * 3 + 2] > .5)
      line(f, b.kpt[e[0] * 3], b.kpt[e[0] * 3 + 1], b.kpt[e[1] * 3],
           b.kpt[e[1] * 3 + 1], 3);
}
inline void draw_depth(Frame &f, const Result &r) {
  int h = r.depth_h, w = r.depth_w;
  const auto &v = r.depth;
  need(h > 0 && w > 0 && v.size() == size_t(w) * h,
       "depth result layout mismatch");
  auto sorted = v;
  sorted.erase(std::remove_if(sorted.begin(), sorted.end(),
                              [](float x) { return !std::isfinite(x); }),
               sorted.end());
  need(!sorted.empty(), "non-finite depth output");
  std::sort(sorted.begin(), sorted.end());
  float lo = sorted[sorted.size() / 50], hi = sorted[sorted.size() * 49 / 50];
  for (int y = 0; y < f.h; y++)
    for (int x = 0; x < f.w; x++) {
      float z = v[size_t(y * h / f.h) * w + x * w / f.w];
      float a = std::isfinite(z) && hi > lo
                    ? std::clamp((z - lo) / (hi - lo), 0.f, 1.f)
                    : 0;
      f.nv12[size_t(y) * f.w + x] = 16 + int(219 * a);
    }
  std::fill(f.nv12.begin() + size_t(f.w) * f.h, f.nv12.end(),
            128); // Relative depth grayscale, per-frame 2/98 percentile;
                  // never metric.
}
inline void draw_result(Frame &f, const Result &r, const std::string &task,
                        const Letterbox &lb) {
  if (task == "depth") {
    draw_depth(f, r);
    return;
  }
  if (!r.map.empty())
    mask(f, r.map, r.mw, r.mh, lb);
  for (auto &b : r.boxes) {
    if (task == "face")
      mosaic(f, b);
    box(f, b);
    if (!b.kpt.empty())
      draw_pose(f, b);
  }
}
} // namespace ext
