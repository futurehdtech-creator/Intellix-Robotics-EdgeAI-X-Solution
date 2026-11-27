#pragma once
#include "common.hpp"
#include "perf.hpp"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
namespace ext {
// Own all queued bytes. The returned Frame swaps with the old job's buffer;
// decoder memory/GstSample pointers never escape the read callback.
class FramePrefetch {
  struct Item {
    Frame frame;
    Timings timings;
    PerfClock::time_point started, decoded;
  };
  using Ptr = std::unique_ptr<Item>;
  std::mutex mutex;
  std::condition_variable cv;
  std::deque<Ptr> free, ready;
  const size_t depth;
  std::atomic<bool> cancel{false};
  const std::atomic<bool> &external;
  bool closed = false;
  std::exception_ptr error;
  std::thread worker;
  bool stopped() const { return cancel.load() || external.load(); }

public:
  using Start = std::function<void(const std::atomic<bool> *)>;
  using Read = std::function<bool(Frame &, Timings *)>;
  using End = std::function<void()>;
  FramePrefetch(size_t n, const std::atomic<bool> &stop, Start start, Read read,
                End end)
      : depth(n), external(stop) {
    need(n >= 1 && n <= 2, "decode-ahead must be 1..2");
    for (size_t i = 0; i < n + 2; i++)
      free.emplace_back(new Item);
    worker = std::thread([this, start, read, end] {
      try {
        start(&cancel);
        while (!stopped()) {
          Ptr p;
          {
            std::unique_lock<std::mutex> lock(mutex);
            while (free.empty() && !stopped())
              cv.wait_for(lock, std::chrono::milliseconds(20));
            if (stopped())
              break;
            p = std::move(free.front());
            free.pop_front();
          }
          p->started = PerfClock::now();
          p->timings.clear();
          if (!read(p->frame, &p->timings))
            break;
          p->decoded = PerfClock::now();
          p->timings["decode_wait_copy_ms"] = perf_ms(p->started);
          {
            std::unique_lock<std::mutex> lock(mutex);
            const auto tick = PerfClock::now();
            while (ready.size() >= depth && !stopped())
              cv.wait_for(lock, std::chrono::milliseconds(20));
            if (stopped())
              break;
            p->timings["decode_prefetch_push_ms"] = perf_ms(tick);
            ready.push_back(std::move(p));
            cv.notify_all();
          }
        }
      } catch (...) {
        std::lock_guard<std::mutex> lock(mutex);
        error = std::current_exception();
      }
      try {
        end();
      } catch (...) {
        std::lock_guard<std::mutex> lock(mutex);
        if (!error)
          error = std::current_exception();
      }
      {
        std::lock_guard<std::mutex> lock(mutex);
        closed = true;
        cv.notify_all();
      }
    });
  }
  ~FramePrefetch() {
    cancel = true;
    cv.notify_all();
    if (worker.joinable())
      worker.join();
  }
  bool next(Frame &frame, Timings &timings, PerfClock::time_point &started,
            PerfClock::time_point &decoded) {
    const auto tick = PerfClock::now();
    std::unique_lock<std::mutex> lock(mutex);
    while (ready.empty() && !closed && !stopped())
      cv.wait_for(lock, std::chrono::milliseconds(20));
    if (error)
      std::rethrow_exception(error);
    if (stopped() || ready.empty())
      return false;
    auto p = std::move(ready.front());
    ready.pop_front();
    std::swap(frame, p->frame);
    timings = std::move(p->timings);
    started = p->started;
    decoded = p->decoded;
    timings["decode_prefetch_take_wait_ms"] = perf_ms(tick);
    timings["decode_prefetch_age_ms"] = perf_ms(decoded);
    free.push_back(std::move(p));
    cv.notify_all();
    return true;
  }
};
} // namespace ext
