#pragma once
#include "perf.hpp"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
namespace ext {
struct PipelineControl {
  std::atomic<bool> aborted{false};
  std::atomic<bool> *signal = nullptr;
  std::mutex mutex;
  std::exception_ptr error;
  bool stopped() const { return aborted.load() || (signal && signal->load()); }
  void fail() {
    std::lock_guard<std::mutex> guard(mutex);
    if (!error)
      error = std::current_exception();
    aborted = true;
    // Wake source reads as well as application queues on a worker failure.
    // The original exception is rethrown after every worker joins.
    if (signal)
      signal->store(true);
  }
};
template <class T> class Queue {
  std::mutex mutex;
  std::condition_variable cv;
  std::deque<T> data;
  size_t capacity;
  bool closed = false;
  PipelineControl &control;

public:
  Queue(size_t n, PipelineControl &c) : capacity(n), control(c) {}
  bool push(T &value, T *discarded = nullptr,
            std::function<void(T &, double)> publish = {}) {
    auto tick = PerfClock::now();
    std::unique_lock<std::mutex> guard(mutex);
    while (!closed && !control.stopped() && data.size() >= capacity) {
      if (discarded) {
        *discarded = std::move(data.front());
        data.pop_front();
        break;
      }
      cv.wait_for(guard, std::chrono::milliseconds(20));
    }
    if (closed || control.stopped())
      return false;
    if (publish)
      publish(value, perf_ms(tick));
    data.push_back(std::move(value));
    cv.notify_all();
    return true;
  }
  bool pop(T &value) {
    std::unique_lock<std::mutex> guard(mutex);
    while (!closed && !control.stopped() && data.empty())
      cv.wait_for(guard, std::chrono::milliseconds(20));
    if (control.stopped() || data.empty())
      return false;
    value = std::move(data.front());
    data.pop_front();
    cv.notify_all();
    return true;
  }
  void close() {
    std::lock_guard<std::mutex> guard(mutex);
    closed = true;
    cv.notify_all();
  }
};
struct PipelineCounts {
  uint64_t prepared = 0, inferred = 0, submitted = 0, dropped = 0;
  size_t slots = 0;
};
template <class Job> struct Stages {
  std::function<void()> prepare_start = [] {}, infer_start = [] {},
                        output_start = [] {}, prepare_end = [] {},
                        infer_end = [] {}, output_end = [] {};
  std::function<bool(Job &)> prepare;
  std::function<void(Job &)> infer, output;
};
// A slot has exactly one owner. Queues move unique_ptrs; no borrowed RGB/tensor
// pointers cross a stage boundary. Only the completed output stage recycles
// slots.
template <class Job>
PipelineCounts run_stages(Stages<Job> stages, bool parallel, bool live,
                          size_t depth, std::atomic<bool> &signal) {
  PipelineCounts counts;
  PipelineControl control;
  control.signal = &signal;
  if (!parallel) {
    bool prepared = false, inferred = false, output = false;
    try {
      inferred = true;
      stages.infer_start();
      prepared = true;
      stages.prepare_start();
      output = true;
      stages.output_start();
      Job job;
      while (!control.stopped()) {
        if (!stages.prepare(job))
          break;
        ++counts.prepared;
        stages.infer(job);
        ++counts.inferred;
        stages.output(job);
        ++counts.submitted;
      }
    } catch (...) {
      control.fail();
    }
    if (output)
      try {
        stages.output_end();
      } catch (...) {
        control.fail();
      }
    if (prepared)
      try {
        stages.prepare_end();
      } catch (...) {
        control.fail();
      }
    if (inferred)
      try {
        stages.infer_end();
      } catch (...) {
        control.fail();
      }
    counts.slots = 1;
    if (control.error)
      std::rethrow_exception(control.error);
    return counts;
  }
  using Ptr = std::unique_ptr<Job>;
  const size_t slots = 2 * depth + 3;
  counts.slots = slots;
  Queue<Ptr> free(slots, control), ready(depth, control), done(depth, control);
  for (size_t i = 0; i < slots; i++) {
    Ptr p(new Job);
    free.push(p);
  }
  auto close_all = [&] {
    free.close();
    ready.close();
    done.close();
  };
  auto worker = [&](auto start, auto body, auto finish, auto close) {
    try {
      start();
      body();
    } catch (...) {
      control.fail();
      close_all();
    }
    try {
      finish();
    } catch (...) {
      control.fail();
      close_all();
    }
    close();
  };
  std::vector<std::thread> threads;
  try {
    threads.emplace_back([&] {
      worker(
          stages.infer_start,
          [&] {
            Ptr p;
            while (!control.stopped()) {
              auto tick = PerfClock::now();
              if (!ready.pop(p))
                break;
              p->timings["infer_input_wait_ms"] = perf_ms(tick);
              p->timings["queue_pre_residence_ms"] = perf_ms(p->pre_enqueued);
              stages.infer(*p);
              ++counts.inferred;
              if (!done.push(p, nullptr, [](Ptr &v, double ms) {
                    v->timings["queue_output_push_ms"] = ms;
                    v->out_enqueued = PerfClock::now();
                  }))
                break;
            }
          },
          stages.infer_end, [&] { done.close(); });
    });
    threads.emplace_back([&] {
      worker(
          stages.output_start,
          [&] {
            Ptr p;
            while (!control.stopped()) {
              auto tick = PerfClock::now();
              if (!done.pop(p))
                break;
              p->timings["output_input_wait_ms"] = perf_ms(tick);
              p->timings["queue_output_residence_ms"] =
                  perf_ms(p->out_enqueued);
              stages.output(*p);
              ++counts.submitted;
              if (!free.push(p))
                break;
            }
          },
          stages.output_end, [] {});
    });
    threads.emplace_back([&] {
      worker(
          stages.prepare_start,
          [&] {
            Ptr p;
            while (!control.stopped()) {
              auto tick = PerfClock::now();
              if (!free.pop(p))
                break;
              double wait = perf_ms(tick);
              if (!stages.prepare(*p))
                break;
              ++counts.prepared;
              p->timings["slot_wait_ms"] = wait;
              Ptr discarded;
              if (!ready.push(p, live ? &discarded : nullptr,
                              [](Ptr &v, double ms) {
                                v->timings["queue_pre_push_ms"] = ms;
                                v->pre_enqueued = PerfClock::now();
                              }))
                break;
              if (discarded) {
                ++counts.dropped;
                if (!free.push(discarded))
                  break;
              }
            }
          },
          stages.prepare_end, [&] { ready.close(); });
    });
  } catch (...) {
    control.fail();
    close_all();
  }
  for (auto &t : threads)
    if (t.joinable())
      t.join();
  if (control.error)
    std::rethrow_exception(control.error);
  return counts;
}
} // namespace ext
