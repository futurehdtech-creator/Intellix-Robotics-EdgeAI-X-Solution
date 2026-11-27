#include "fast_pixels.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace ext;
int main() {
  std::mt19937 rng(51);
  for (auto wh : {std::pair<int, int>{18, 10}, {1920, 1080}, {180, 320}}) {
    auto b = Letterbox::make(wh.first, wh.second, 416, 416);
    int s3 = b.cw * 3 + 12, s4 = b.cw * 4 + 16;
    size_t dp = 480, bytes = 3 * dp * 416 + 64;
    std::vector<uint8_t> rgb(size_t(s3) * b.ch), rgbx(size_t(s4) * b.ch);
    for (auto &v : rgb)
      v = rng();
    for (auto &v : rgbx)
      v = rng();
    for (int y = 0; y < b.ch; y++)
      for (int x = 0; x < b.cw; x++)
        for (int k = 0; k < 3; k++)
          rgbx[size_t(y) * s4 + x * 4 + k] = rgb[size_t(y) * s3 + x * 3 + k];
    std::vector<uint8_t> a(bytes), z(bytes);
    pack_rgb_u8(rgb.data(), s3, b, a.data(), dp, bytes);
    pack_rgb_u8(rgbx.data(), s4, b, z.data(), dp, bytes, 4);
    assert(a == z);
  }
  std::cout << "PASS: RGBx fourth byte ignored, RGB/RGBx U8 planar input "
               "including letterbox/pitch/tail byte-exact\n";
}
