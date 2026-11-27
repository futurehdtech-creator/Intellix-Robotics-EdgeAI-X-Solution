#pragma once
#include "color_resize.hpp"
#include "fast_pixels.hpp"
#include "perf.hpp"
namespace ext {
struct InputSpec {
  Letterbox lb{};
  int bytes = 0;
  size_t pitch = 0, size = 0;
  bool depth = false;
};
class Preprocessor {
  InputSpec spec;
  ColorResize color;

public:
  void open(const InputSpec &s, bool rgbx = false) {
    spec = s;
    color.open(s.lb.sw, s.lb.sh, s.lb.cw, s.lb.ch, 1, rgbx);
  }
  void run(const Frame &f, std::vector<uint8_t> &data,
           Timings *timings = nullptr) {
    auto tick = PerfClock::now();
    const auto &b = spec.lb;
    auto v = color.run_view(f);
    if (timings)
      (*timings)["preprocess_color_resize_ms"] = perf_ms(tick);
    tick = PerfClock::now();
    data.resize(spec.size);
    if (spec.bytes == 1) {
      pack_rgb_u8(v.data, v.pitch, b, data.data(), spec.pitch, spec.size,
                  v.channels);
      if (timings)
        (*timings)["preprocess_pack_ms"] = perf_ms(tick);
      return;
    }
    need((spec.bytes == 2 || spec.bytes == 4) &&
             spec.pitch >= size_t(b.nw * spec.bytes) &&
             spec.size >= 3 * spec.pitch * b.nh,
         "invalid float input layout");
    memset(data.data(), 0, data.size());
    const float mean[3] = {123.675f, 116.28f, 103.53f},
                stdv[3] = {58.395f, 57.12f, 57.375f};
    for (int k = 0; k < 3; k++)
      for (int y = 0; y < b.nh; y++)
        for (int x = 0; x < b.nw; x++) {
          float value = 114;
          int xx = x - b.left, yy = y - b.top;
          if (xx >= 0 && yy >= 0 && xx < b.cw && yy < b.ch)
            value = v.data[size_t(yy) * v.pitch + xx * v.channels + k];
          value = spec.depth ? (value - mean[k]) / stdv[k] : value / 255.f;
          auto dst = data.data() + k * spec.pitch * b.nh + y * spec.pitch +
                     x * spec.bytes;
          if (spec.bytes == 4)
            memcpy(dst, &value, 4);
          else {
#if defined(__aarch64__)
            __fp16 half = value;
#else
            _Float16 half = static_cast<_Float16>(value);
#endif
            memcpy(dst, &half, 2);
          }
        }
    if (timings)
      (*timings)["preprocess_pack_ms"] = perf_ms(tick);
  }
};
} // namespace ext
