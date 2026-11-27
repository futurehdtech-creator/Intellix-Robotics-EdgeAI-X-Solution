#include "color_resize.hpp"
#include <cassert>
#include <iostream>
using namespace ext;
int main() {
  ColorResize converter;
  converter.open(16, 8, 8, 4);
  Frame f;
  f.w = 16;
  f.h = 8;
  f.nv12.assign(16 * 8 * 3 / 2, 128);
  std::fill(f.nv12.begin(), f.nv12.begin() + 128, 16);
  auto black = converter.run(f);
  for (auto p : black)
    assert(p <= 2);
  std::fill(f.nv12.begin(), f.nv12.begin() + 128, 235);
  auto white = converter.run(f);
  for (auto p : white)
    assert(p >= 253);
  // BT.709 limited primary red: RGB approximately 255,0,0 (matrix/range, not
  // only layout).
  std::fill(f.nv12.begin(), f.nv12.begin() + 128, 63);
  for (size_t i = 128; i < f.nv12.size(); i += 2) {
    f.nv12[i] = 102;
    f.nv12[i + 1] = 240;
  }
  auto red = converter.run(f);
  for (size_t i = 0; i < red.size(); i += 3) {
    assert(red[i] >= 250);
    assert(red[i + 1] <= 4);
    assert(red[i + 2] <= 4);
  }
  std::fill(f.nv12.begin(), f.nv12.begin() + 128, 16);
  std::fill(f.nv12.begin() + 128, f.nv12.end(), 128);
  for (auto p : converter.run(f))
    assert(p <= 2);
  std::cout << "PASS: BT709 limited NV12 to full-range RGB, black/white/red, "
               "model-size resize\n";
}
