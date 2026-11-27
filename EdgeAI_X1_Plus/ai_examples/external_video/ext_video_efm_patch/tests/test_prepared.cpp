#include "baseline_color.hpp"
#include "prepared_input.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace ext;
int main() {
  std::mt19937 rng(37);
  for (bool rgbx : {false, true})
    for (bool depth : {false, true})
      for (int bytes : {1, 2, 4}) {
        int n = depth ? 224 : 416;
        auto lb = Letterbox::make(640, 480, n, n, !depth);
        InputSpec spec{lb, bytes, size_t(n * bytes + 64), 0, depth};
        spec.size = 3 * spec.pitch * n;
        Preprocessor prep;
        prep.open(spec, rgbx);
        baseline::ColorResize ref;
        ref.open(640, 480, lb.cw, lb.ch);
        Frame f;
        f.w = 640;
        f.h = 480;
        f.nv12.resize(640 * 480 * 3 / 2);
        for (auto &v : f.nv12)
          v = rng();
        auto rgb = ref.run(f);
        std::vector<uint8_t> expected(spec.size, 0), actual;
        const float mean[3] = {123.675f, 116.28f, 103.53f},
                    stdv[3] = {58.395f, 57.12f, 57.375f};
        for (int k = 0; k < 3; k++)
          for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
              float v = 114;
              int xx = x - lb.left, yy = y - lb.top;
              if (xx >= 0 && yy >= 0 && xx < lb.cw && yy < lb.ch)
                v = rgb[(size_t(yy) * lb.cw + xx) * 3 + k];
              auto p = expected.data() + k * spec.pitch * n + y * spec.pitch +
                       x * bytes;
              if (bytes == 1)
                *p = uint8_t(v);
              else {
                v = depth ? (v - mean[k]) / stdv[k] : v / 255.f;
                if (bytes == 4)
                  memcpy(p, &v, 4);
                else {
                  _Float16 h = static_cast<_Float16>(v);
                  memcpy(p, &h, 2);
                }
              }
            }
        prep.run(f, actual);
        assert(actual == expected);
        auto previous = actual;
        for (auto &v : f.nv12)
          v = rng();
        std::vector<uint8_t> next;
        prep.run(f, next);
        assert(previous == actual);
        assert(next != actual);
      }
  std::cout << "PASS: independent staged U8/FP16/FP32 padded inputs byte-match "
               "prior formulas for YOLO/Depth; next-frame preprocessing cannot "
               "overwrite prior input\n";
}
