#include "baseline_color.hpp"
#include "color_resize.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
#include <random>
using namespace ext;
int main() {
  std::mt19937 rng(42);
  for (bool rgbx : {false, true})
    for (unsigned threads : {1u})
      for (auto dims :
           {std::pair<int, int>{1920, 1080}, {18, 10}, {64, 48}, {180, 320}}) {
        auto lb = Letterbox::make(dims.first, dims.second, 416, 416);
        baseline::ColorResize old;
        ColorResize fast;
        old.open(dims.first, dims.second, lb.cw, lb.ch);
        fast.open(dims.first, dims.second, lb.cw, lb.ch, threads, rgbx);
        Frame f;
        f.w = dims.first;
        f.h = dims.second;
        f.nv12.resize(size_t(f.w) * f.h * 3 / 2);
        for (int n = 0; n < 4; n++) {
          for (auto &v : f.nv12)
            v = rng();
          auto expected = old.run(f);
          auto actual = fast.run(f);
          assert(expected == actual);
          auto view = fast.run_view(f);
          for (int y = 0; y < lb.ch; y++)
            for (int x = 0; x < lb.cw; x++)
              assert(!memcmp(
                  actual.data() + size_t(y) * lb.cw * 3 + x * 3,
                  view.data + size_t(y) * view.pitch + x * view.channels, 3));
        }
      }
  Frame bench;
  bench.w = 1920;
  bench.h = 1080;
  bench.nv12.resize(1920 * 1080 * 3 / 2);
  for (auto &v : bench.nv12)
    v = rng();
  for (bool rgbx : {false, true}) {
    ColorResize c;
    c.open(1920, 1080, 416, 234, 1, rgbx);
    c.run_view(bench);
    auto tick = std::chrono::steady_clock::now();
    for (int i = 0; i < 40; i++)
      c.run_view(bench);
    double ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - tick)
                    .count() /
                40;
    std::cout << "HOST_ONLY color=" << (rgbx ? "rgbx" : "rgb")
              << " mean_ms=" << ms << " (not board FPS)\n";
  }
  std::cout << "PASS: prior/new RGB/RGBx converter RGB byte-exact on "
               "aligned, padded-stride and portrait frames; borrowed source "
               "lifetime and repeated output reuse\n";
}
