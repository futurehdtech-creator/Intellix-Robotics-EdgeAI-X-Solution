#pragma once
#include "common.hpp"
#include "perf.hpp"
namespace ext {
struct Result {
  Timings timings;
  std::vector<float> depth;
  int depth_w = 0, depth_h = 0;
  std::vector<Box> boxes;
  std::vector<uint8_t> map;
  int mw = 0, mh = 0;
};
} // namespace ext
