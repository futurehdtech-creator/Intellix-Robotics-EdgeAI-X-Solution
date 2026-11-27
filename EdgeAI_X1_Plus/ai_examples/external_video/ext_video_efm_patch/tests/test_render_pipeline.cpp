#include "pipeline.hpp"
#include "render.hpp"
#include <cassert>
#include <iostream>
using namespace ext;
struct RenderJob {
  Timings timings;
  PerfClock::time_point pre_enqueued, out_enqueued;
  Frame frame;
  Result result;
};
static std::vector<std::vector<uint8_t>> run(bool parallel,
                                             const std::string &task) {
  std::atomic<bool> stop{false};
  int next = 0;
  std::vector<std::vector<uint8_t>> images;
  Stages<RenderJob> s;
  s.prepare = [&](RenderJob &j) {
    if (next == 12)
      return false;
    j.timings.clear();
    j.frame.w = 64;
    j.frame.h = 48;
    j.frame.seq = next++;
    j.frame.pts_ns = j.frame.seq * 33333333;
    j.frame.nv12.assign(64 * 48 * 3 / 2, uint8_t(30 + j.frame.seq));
    return true;
  };
  s.infer = [&](RenderJob &j) {
    Result r;
    Box b{8, 8, 40, 40, .9, 1, {}};
    if (task == "pose")
      for (int k = 0; k < 17; k++) {
        b.kpt.push_back(10 + k);
        b.kpt.push_back(12 + k);
        b.kpt.push_back(.9);
      }
    r.boxes.push_back(b);
    if (task == "seg") {
      r.mw = r.mh = 8;
      r.map.assign(64, 0);
      r.map[j.frame.seq % 64] = 2;
    }
    if (task == "depth") {
      r.depth_w = 8;
      r.depth_h = 6;
      r.depth.resize(48);
      for (size_t k = 0; k < 48; k++)
        r.depth[k] = float((k * (j.frame.seq + 1)) % 47);
    }
    j.result = std::move(r);
  };
  s.output = [&](RenderJob &j) {
    assert(j.frame.seq == images.size());
    draw_result(j.frame, j.result, task,
                Letterbox::make(64, 48, 32, 32, task != "depth"));
    images.push_back(j.frame.nv12);
  };
  auto count = run_stages(s, parallel, false, 1, stop);
  assert(count.submitted == 12);
  return images;
}
int main() {
  for (const std::string task : {"det", "pose", "seg", "face", "depth"})
    assert(run(false, task) == run(true, task));
  std::cout << "PASS: all five task render outputs byte-identical in "
               "serial/parallel with synthetic owned inference results, "
               "including copied depth maps\n";
}
