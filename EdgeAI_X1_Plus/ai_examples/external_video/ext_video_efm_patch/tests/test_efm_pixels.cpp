#include "efm_pixels.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace ext;
struct Guarded {
  std::vector<uint8_t> v;
  size_t bytes;
  explicit Guarded(size_t n) : v(n + 128, 0xcd), bytes(n) {}
  uint8_t *data() { return v.data() + 64; }
  void guard() const {
    for (size_t i = 0; i < 64; ++i) {
      assert(v[i] == 0xcd && v[64 + bytes + i] == 0xcd);
    }
  }
};
struct Buffers {
  Guarded y, uv, m1, m0;
  EfmLayout b;
  Buffers(int w, int h, int pitch, int pool_h, bool h265)
      : y(size_t(pitch) * pool_h), uv(size_t(pitch) * pool_h / 2),
        m1(size_t((w + 3) / 4 + 8) * ((pool_h + 3) / 4)),
        m0(size_t((w + 7) / 8 + 8) * ((pool_h + 7) / 8)) {
    (void)h;
    b.y = y.data();
    b.uv = uv.data();
    b.pitch = pitch;
    b.height = pool_h;
    b.me1 = {m1.data(), (w + 3) / 4 + 8, (w + 3) / 4, (pool_h + 3) / 4};
    b.me0 = {m0.data(), (w + 7) / 8 + 8, (w + 7) / 8, (pool_h + 7) / 8};
    b.h265 = h265;
  }
  void check() const {
    y.guard();
    uv.guard();
    m1.guard();
    m0.guard();
  }
  void same(const Buffers &o) const {
    assert(y.v == o.y.v && uv.v == o.uv.v && m1.v == o.m1.v && m0.v == o.m0.v);
    check();
    o.check();
  }
};
// Independent scalar oracle preserves the v1.4 row/pitch replication and
// ME1->ME0 two-stage rounding, including expanded pool rows and ME padding.
void reference(const Frame &f, EfmLayout b) {
  const auto sy = f.nv12.data(), suv = sy + size_t(f.w) * f.h;
  for (int j = 0; j < b.height; ++j) {
    int row = std::min(f.h - 1, j);
    memcpy(b.y + size_t(j) * b.pitch, sy + size_t(row) * f.w, f.w);
    std::fill(b.y + size_t(j) * b.pitch + f.w, b.y + size_t(j + 1) * b.pitch,
              sy[size_t(row + 1) * f.w - 1]);
  }
  for (int j = 0; j < b.height / 2; ++j) {
    const auto from = suv + size_t(std::min(f.h / 2 - 1, j)) * f.w;
    memcpy(b.uv + size_t(j) * b.pitch, from, f.w);
    for (int x = f.w; x < b.pitch; x += 2) {
      b.uv[size_t(j) * b.pitch + x] = from[f.w - 2];
      b.uv[size_t(j) * b.pitch + x + 1] = from[f.w - 1];
    }
  }
  me_down(b.me1.data, b.me1.pitch, b.me1.width, b.me1.height, b.y, b.pitch, f.w,
          f.h, 4);
  if (b.h265)
    me_down(b.me0.data, b.me0.pitch, b.me0.width, b.me0.height, b.me1.data,
            b.me1.pitch, b.me1.width, b.me1.height, 2);
}
int main() {
  EfmPixels cached, mapped;
  std::mt19937 rng(38175);
  int count = 0;
  for (bool row_copy : {true, false})
    for (auto wh :
         {std::pair<int, int>{2, 2}, {18, 10}, {320, 180}, {1920, 1080}})
      for (int extra : {0, 8})
        for (int pad : {0, 16})
          for (bool h265 : {false, true})
            for (int pattern = 0; pattern < 3; ++pattern) {
              int w = wh.first, h = wh.second;
              Frame f;
              f.w = w;
              f.h = h;
              f.nv12.resize(size_t(w) * h * 3 / 2);
              for (auto &v : f.nv12)
                v = pattern == 0 ? uint8_t(rng()) : pattern == 1 ? 0 : 255;
              // A high contrast overlay-like edge must also enter the ME data.
              f.nv12[0] = 240;
              f.nv12[w - 1] = 16;
              const auto source = f.nv12;
              Buffers oracle(w, h, w + pad, h + extra, h265),
                  a(w, h, w + pad, h + extra, h265),
                  b(w, h, w + pad, h + extra, h265);
              reference(f, oracle.b);
              auto ta = cached.write(f, a.b, true, row_copy),
                   tb = mapped.write(f, b.b, false, row_copy);
              cached.verify(f,a.b);mapped.verify(f,b.b);
              a.same(oracle);
              b.same(oracle);
              assert(f.nv12 == source);
              for (auto key : {"efm_yuv_copy_ms", "efm_me1_compute_ms",
                               "efm_me0_compute_ms", "efm_me_copy_ms"})
                assert(ta.at(key) >= 0 && tb.at(key) >= 0);
              ++count;
            }
  // Readback detects Y, UV, ME1 and ME0 corruption before feed.
  {Frame f;f.w=18;f.h=10;f.nv12.assign(270,119);Buffers b(18,10,32,18,true);
   cached.write(f,b.b,true);cached.verify(f,b.b);
   for(auto byte:{b.b.y,b.b.uv,b.b.me1.data,b.b.me0.data}) {
     *byte^=1;bool rejected=false;try{cached.verify(f,b.b);}catch(...){rejected=true;}
     assert(rejected);*byte^=1;
   }
  }
  // Invalid layouts reject before touching any destination bytes.
  Frame f;
  f.w = 18;
  f.h = 10;
  f.nv12.resize(270);
  Buffers bad(18, 10, 18, 10, true);
  const auto before = bad.y.v;
  bad.b.me0.data = nullptr;
  bool failed = false;
  try {
    cached.write(f, bad.b, true);
  } catch (...) {
    failed = true;
  }
  assert(failed && before == bad.y.v);
  std::cout << "PASS: " << count
            << " cached/mapped EFM YUV/ME1/ME0 buffers byte-exact versus "
               "scalar v1.4 oracle, pitch/pool extension/edge/guard checks, "
               "reusable scratch, invalid layout guard\n";
}
