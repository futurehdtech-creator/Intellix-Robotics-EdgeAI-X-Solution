#include "pipeline.hpp"
#include <cassert>
#include <future>
#include <iostream>
#include <stdexcept>
using namespace ext;
struct TestJob {
  Timings timings;
  PerfClock::time_point pre_enqueued, out_enqueued;
  uint64_t seq = 0, pts = 0, result = 0;
  std::vector<uint8_t> frame, input;
};
struct Run {
  PipelineCounts counts;
  std::vector<uint64_t> seq, pts;
  int concurrency = 0;
};
Run execute(bool parallel, bool live, bool inject_failure = false) {
  std::atomic<bool> signal{false};
  std::atomic<int> active{0}, maxactive{0};
  int next = 0;
  Run result;
  Stages<TestJob> s;
  auto busy = [&](int ms) {
    int n = ++active;
    int seen = maxactive.load();
    while (seen < n && !maxactive.compare_exchange_weak(seen, n)) {
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
    --active;
  };
  s.prepare = [&](TestJob &j) {
    if (next == 40)
      return false;
    j.timings.clear();
    j.seq = next++;
    j.pts = j.seq * 3000;
    j.frame.assign(64, j.seq);
    j.input.assign(64, j.seq ^ 123);
    busy(live ? 1 : 3);
    return true;
  };
  s.infer = [&](TestJob &j) {
    if (inject_failure && j.seq == 7)
      throw std::runtime_error("injected network error");
    for (auto v : j.input)
      assert(v == (j.seq ^ 123));
    busy(live ? 6 : 3);
    j.result = j.seq * 17;
  };
  s.output = [&](TestJob &j) {
    assert(j.result == j.seq * 17);
    for (auto v : j.frame)
      assert(v == j.seq);
    busy(3);
    result.seq.push_back(j.seq);
    result.pts.push_back(j.pts);
  };
  result.counts = run_stages(s, parallel, live, 1, signal);
  result.concurrency = maxactive;
  return result;
}
int main() {
  auto serial = execute(false, false), parallel = execute(true, false);
  assert(serial.seq == parallel.seq && serial.pts == parallel.pts);
  assert(parallel.seq.size() == 40);
  assert(parallel.counts.prepared == 40 && parallel.counts.inferred == 40 &&
         parallel.counts.submitted == 40 && parallel.counts.dropped == 0 &&
         parallel.counts.slots == 5);
  assert(parallel.concurrency >= 2);
  auto live = execute(true, true);
  assert(live.counts.dropped > 0);
  assert(live.counts.prepared == live.counts.inferred + live.counts.dropped);
  assert(live.counts.inferred == live.counts.submitted);
  for (size_t i = 1; i < live.pts.size(); i++)
    assert(live.pts[i] > live.pts[i - 1]);
  bool failed = false;
  try {
    execute(true, false, true);
  } catch (const std::runtime_error &e) {
    failed = std::string(e.what()) == "injected network error";
  }
  assert(failed);
  // Startup failure wakes producers/consumers waiting for the immutable model
  // spec.
  std::atomic<bool> stop{false};
  std::promise<int> ready;
  auto f = ready.get_future().share();
  Stages<TestJob> s;
  s.infer_start = [&] {
    try {
      throw std::runtime_error("load failed");
    } catch (...) {
      ready.set_exception(std::current_exception());
      throw;
    }
  };
  s.prepare_start = [&] { f.get(); };
  s.output_start = [&] { f.get(); };
  s.prepare = [](TestJob &) { return false; };
  s.infer = [](TestJob &) {};
  s.output = [](TestJob &) {};
  failed = false;
  try {
    run_stages(s, true, false, 1, stop);
  } catch (...) {
    failed = true;
  }
  assert(failed);
  // An output failure also interrupts an active source read, rather than
  // waiting for the decoder's network timeout.
  stop = false;
  Stages<TestJob> output_fail;
  int prepared = 0;
  output_fail.prepare = [&](TestJob &) {
    if (++prepared == 1)
      return true;
    while (!stop.load())
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return false;
  };
  output_fail.infer = [](TestJob &) {};
  output_fail.output = [](TestJob &) {
    throw std::runtime_error("output failed");
  };
  failed = false;
  try {
    run_stages(output_fail, true, false, 1, stop);
  } catch (const std::runtime_error &e) {
    failed = std::string(e.what()) == "output failed";
  }
  assert(failed && stop.load());
  stop = false;
  // Cancellation with both bounded queues under pressure cannot hang.
  Stages<TestJob> cancel;
  int reads = 0;
  cancel.prepare = [&](TestJob &) {
    ++reads;
    return true;
  };
  cancel.infer = [](TestJob &) {
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  };
  cancel.output = [&](TestJob &) { stop = true; };
  auto counts = run_stages(cancel, true, false, 1, stop);
  assert(counts.submitted == 1);
  std::cout << "PASS: ordered EOF drain, bounded 5-slot ownership, overlapping "
               "workers, RTSP pre-inference drop/PTS gaps, worker/startup "
               "exception propagation and pressured cancellation\n";
}
