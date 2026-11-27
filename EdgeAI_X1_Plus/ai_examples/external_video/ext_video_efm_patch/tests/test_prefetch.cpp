#include "frame_prefetch.hpp"
#include <cassert>
#include <iostream>
using namespace ext;
int main() {
  std::atomic<bool> stop{false};
  for (int depth : {1, 2}) {
    int seq = 0;
    bool ended = false;
    FramePrefetch p(
        depth, stop, [](const std::atomic<bool> *) {},
        [&](Frame &f, Timings *) {
          if (seq == 80)
            return false;
          f.seq = seq;
          f.pts_ns = uint64_t(seq) * 33333333;
          f.nv12.assign(128, uint8_t(seq++));
          return true;
        },
        [&] { ended = true; });
    Frame f;
    Timings t;
    PerfClock::time_point a, b;
    int count = 0;
    while (p.next(f, t, a, b)) {
      assert(f.seq == unsigned(count) &&
             f.pts_ns == uint64_t(count) * 33333333);
      for (auto x : f.nv12)
        assert(x == count);
      f.nv12.assign(256, 0xff); // Simulate renderer writes and slot recycling.
      ++count;
    }
    assert(count == 80 && ended);
  }
  for (bool startup : {false, true}) {
    bool caught = false;
    FramePrefetch p(
        1, stop,
        [&](const std::atomic<bool> *) {
          if (startup)
            throw std::runtime_error("start");
        },
        [](Frame &, Timings *) -> bool { throw std::runtime_error("read"); },
        [] {});
    Frame f;
    Timings t;
    PerfClock::time_point a, b;
    try {
      p.next(f, t, a, b);
    } catch (const std::runtime_error &) {
      caught = true;
    }
    assert(caught);
  }
  // Destruction while a source is waiting must cancel and join.
  {
    std::atomic<bool> active{false};
    const std::atomic<bool> *cancel = nullptr;
    auto p = std::make_unique<FramePrefetch>(
        1, stop, [&](const std::atomic<bool> *c) { cancel = c; },
        [&](Frame &, Timings *) {
          active = true;
          while (!cancel->load())
            std::this_thread::yield();
          return false;
        },
        [] {});
    while (!active.load())
      std::this_thread::yield();
    p.reset();
  }
  // A global error/signal also unblocks an empty consumer queue.
  {
    std::atomic<bool> active{false};
    FramePrefetch p(
        1, stop, [](const std::atomic<bool> *) {},
        [&](Frame &, Timings *) {
          active = true;
          while (!stop.load())
            std::this_thread::yield();
          return false;
        },
        [] {});
    std::thread cancel([&] {
      while (!active.load())
        std::this_thread::yield();
      stop = true;
    });
    Frame f;
    Timings t;
    PerfClock::time_point a, b;
    assert(!p.next(f, t, a, b));
    cancel.join();
  }
  std::cout << "PASS: prefetch depth1/2 ordered owned bytes/PTS, EOF drain, "
               "source/start exceptions, cancellation and destruction joins\n";
}
