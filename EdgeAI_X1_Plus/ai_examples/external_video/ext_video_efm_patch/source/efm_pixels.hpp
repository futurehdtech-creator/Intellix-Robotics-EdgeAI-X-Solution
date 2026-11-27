#pragma once
#include "common.hpp"
#include "fast_pixels.hpp"
#include "perf.hpp"
namespace ext {
struct EfmPlane {
  uint8_t *data = nullptr;
  int pitch = 0, width = 0, height = 0;
};
struct EfmLayout {
  uint8_t *y = nullptr, *uv = nullptr;
  int pitch = 0, height = 0;
  EfmPlane me1, me0;
  bool h265 = false;
};
class EfmPixels {
  std::vector<uint8_t> me1, me0;
  static void valid(const EfmPlane &p) {
    need(p.data && p.width > 0 && p.height > 0 && p.pitch >= p.width,
         "invalid EFM ME layout");
  }

public:
  // Debug-only CPU readback. This checks bytes in the mapping, not DSP-side
  // cache visibility or hardware encoder correctness.
  void verify(const Frame &f,const EfmLayout &b) {
    auto sy=f.nv12.data(),uv=sy+size_t(f.w)*f.h;
    bool y_ok=true,uv_ok=true;
    for(int y=0;y<b.height;++y) {
      auto src=sy+size_t(std::min(y,f.h-1))*f.w;
      auto dst=b.y+size_t(y)*b.pitch;
      y_ok=y_ok && !memcmp(dst,src,f.w);
      for(int x=f.w;x<b.pitch;++x)y_ok=y_ok && dst[x]==src[f.w-1];
    }
    need(y_ok,"EFM_AUDIT Y mismatch before feed");
    for(int y=0;y<b.height/2;++y)
      for(int x=0;x<b.pitch;++x) {
        int sx=x<f.w?x:f.w-2+(x&1);
        uv_ok=uv_ok && b.uv[size_t(y)*b.pitch+x]==uv[size_t(std::min(y,f.h/2-1))*f.w+sx];
      }
    need(uv_ok,"EFM_AUDIT UV mismatch before feed");
    std::vector<uint8_t> one(size_t(b.me1.pitch)*b.me1.height);
    me_down(one.data(),b.me1.pitch,b.me1.width,b.me1.height,sy,f.w,f.w,f.h,4);
    need(!memcmp(one.data(),b.me1.data,one.size()),"EFM_AUDIT ME1 mismatch before feed");
    if(b.h265) {
      std::vector<uint8_t> zero(size_t(b.me0.pitch)*b.me0.height);
      me_down(zero.data(),b.me0.pitch,b.me0.width,b.me0.height,one.data(),b.me1.pitch,b.me1.width,b.me1.height,2);
      need(!memcmp(zero.data(),b.me0.data,zero.size()),"EFM_AUDIT ME0 mismatch before feed");
    }
  }
  Timings write(const Frame &f, const EfmLayout &b, bool cached,
                bool row_copy = true) {
    Timings t;
    const auto cpu = perf_cpu_now_ms();
    need(f.w > 0 && f.h > 0 && !(f.w & 1) && !(f.h & 1) &&
             f.nv12.size() == size_t(f.w) * f.h * 3 / 2,
         "invalid EFM source frame");
    need(b.y && b.uv && b.pitch >= f.w && b.height >= f.h && !(b.pitch & 1) &&
             !(b.height & 1),
         "invalid EFM YUV layout");
    valid(b.me1);
    if (b.h265)
      valid(b.me0);
    auto tick = PerfClock::now();
    auto sy = f.nv12.data(), suv = sy + size_t(f.w) * f.h;
    // Copy contiguous visible rows in one call; extension/pitch retains the
    // exact original edge replication rules.
    if (b.pitch == f.w && !row_copy) {
      memcpy(b.y, sy, size_t(f.w) * f.h);
      memcpy(b.uv, suv, size_t(f.w) * f.h / 2);
    }
    for (int j = b.pitch == f.w && !row_copy ? f.h : 0; j < b.height; ++j) {
      int row = std::min(f.h - 1, j);
      memcpy(b.y + size_t(j) * b.pitch, sy + size_t(row) * f.w, f.w);
      std::fill(b.y + size_t(j) * b.pitch + f.w, b.y + size_t(j + 1) * b.pitch,
                sy[size_t(row + 1) * f.w - 1]);
    }
    for (int j = b.pitch == f.w && !row_copy ? f.h / 2 : 0; j < b.height / 2;
         ++j) {
      const auto from = suv + size_t(std::min(f.h / 2 - 1, j)) * f.w;
      memcpy(b.uv + size_t(j) * b.pitch, from, f.w);
      for (int x = f.w; x < b.pitch; x += 2) {
        b.uv[size_t(j) * b.pitch + x] = from[f.w - 2];
        b.uv[size_t(j) * b.pitch + x + 1] = from[f.w - 1];
      }
    }
    t["efm_yuv_copy_ms"] = perf_ms(tick);
    tick = PerfClock::now();
    if (cached)
      me1.resize(size_t(b.me1.pitch) * b.me1.height);
    uint8_t *d1 = cached ? me1.data() : b.me1.data;
    // Use the already-drawn CPU image, avoiding reads from the EFM Y mapping.
    me_down_fast(d1, b.me1.pitch, b.me1.width, b.me1.height, cached ? sy : b.y,
                 cached ? f.w : b.pitch, f.w, f.h, 4);
    t["efm_me1_compute_ms"] = perf_ms(tick);
    tick = PerfClock::now();
    if (b.h265) {
      if (cached)
        me0.resize(size_t(b.me0.pitch) * b.me0.height);
      // Preserve the original two-stage rounding and padded ME1 dimensions.
      me_down_fast(cached ? me0.data() : b.me0.data, b.me0.pitch, b.me0.width,
                   b.me0.height, d1, b.me1.pitch, b.me1.width, b.me1.height, 2);
    }
    t["efm_me0_compute_ms"] = perf_ms(tick);
    tick = PerfClock::now();
    if (cached) {
      memcpy(b.me1.data, me1.data(), me1.size());
      if (b.h265)
        memcpy(b.me0.data, me0.data(), me0.size());
    }
    t["efm_me_copy_ms"] = perf_ms(tick);
    perf_record_cpu(t, "efm_pixels_cpu_ms", cpu);
    return t;
  }
};
} // namespace ext
