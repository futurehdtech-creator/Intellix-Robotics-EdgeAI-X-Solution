#include "common.hpp"
#include <cassert>
#include <iostream>
using namespace ext;
static Frame frame(int w, int h) {
  Frame f;
  f.w = w;
  f.h = h;
  f.nv12.assign(size_t(w) * h * 3 / 2, 64);
  return f;
}
int main() {
  auto lb = Letterbox::make(1920, 1080, 416, 416);
  assert(lb.cw == 416 && lb.ch == 234 && lb.top == 91);
  assert(std::abs(lb.x(208) - 960) < 1e-6);
  assert(std::abs(lb.y(208) - 540) < 1e-6);
  auto face = from_face_cxcywh(Letterbox::make(16, 8, 16, 16), 8, 8, 4, 4, .9);
  assert(face.x0 == 6 && face.x1 == 10 && face.y0 == 2 && face.y1 == 6);
  auto stretch = Letterbox::make(1920, 1080, 224, 224, false);
  assert(stretch.top == 0 && stretch.ch == 224);
  Timeline t;
  assert(t.map(3000000000, 123) == 123);
  assert(t.map(3100000000, 0) == 9123);
  assert(t.map(4100000000, 0) == 99123);
  bool failed = false;
  try {
    t.map(4000000000, 0);
  } catch (...) {
    failed = true;
  }
  assert(failed);
  Timeline dup;
  dup.map(0, 100);
  failed = false;
  try {
    dup.map(0, 0);
  } catch (...) {
    failed = true;
  }
  assert(failed);
  assert(ns90k(1000000000000000ULL) == 90000000000ULL);
  Timeline too_close;
  too_close.map(0, 0);
  failed = false;
  try {
    too_close.map(1, 0);
  } catch (...) {
    failed = true;
  }
  assert(failed);
  // Letterboxed mask: padding rows are excluded when mapping back onto output
  // pixels.
  auto f = frame(16, 8);
  std::vector<uint8_t> m(16, 0);
  m[4] = 1;
  m[5] = 1;
  m[6] = 1;
  m[7] = 1;
  mask(f, m, 4, 4, Letterbox::make(16, 8, 16, 16));
  assert(f.nv12[0] > 64 && f.nv12[7 * 16] == 64);
  auto orig = f.nv12;
  Box b{1, 1, 15.8, 7.9, .9, 0, {}};
  mosaic(f, b);
  assert(f.nv12 != orig);
  box(f, b);
  line(f, -100, -100, 100, 100, 0);
  // ME must represent the painted frame, including extended DSP padding.
  Frame small = frame(8, 8);
  std::fill(small.nv12.begin(), small.nv12.begin() + 64, 200);
  uint8_t me[12];
  std::fill(me, me + 12, 0);
  me_down(me, 4, 2, 3, small.nv12.data(), 8, 8, 8, 4);
  for (auto v : me)
    assert(v == 200);
  std::cout << "PASS: inverse letterbox/mask, same-frame NV12 draw/mosaic, "
               "padded ME, source PTS gaps and discontinuities\n";
}
