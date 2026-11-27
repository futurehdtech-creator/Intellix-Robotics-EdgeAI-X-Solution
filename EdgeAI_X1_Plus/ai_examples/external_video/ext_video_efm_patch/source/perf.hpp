#pragma once
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
namespace ext {
using PerfClock = std::chrono::steady_clock;
inline double perf_ms(PerfClock::time_point start) {
  return std::chrono::duration<double, std::milli>(PerfClock::now() - start)
      .count();
}
using Timings = std::map<std::string, double>;
inline double perf_cpu_now_ms() {
  timespec t{};
  if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t))
    return -1;
  return t.tv_sec * 1000.0 + t.tv_nsec / 1000000.0;
}
inline void perf_record_cpu(Timings &t, const char *key, double before) {
  const auto after = perf_cpu_now_ms();
  if (before >= 0 && after >= before)
    t[key] = after - before;
}

struct PerfStats {
  unsigned long long count = 0;
  Timings sum;
  PerfClock::time_point start = PerfClock::now();
  void add(const Timings &t) {
    ++count;
    for (auto &p : t)
      sum[p.first] += p.second;
  }
  void print(const char *phase) const {
    double seconds =
        std::chrono::duration<double>(PerfClock::now() - start).count();
    std::cout << std::fixed << std::setprecision(3) << "PERF phase=" << phase
              << " frames=" << count << " wall_s=" << seconds
              << " pipeline_fps=" << (seconds > 0 ? count / seconds : 0);
    for (auto &p : sum)
      std::cout << " avg_" << p.first << '=' << (count ? p.second / count : 0);
    std::cout << std::endl;
  }
};
} // namespace ext
