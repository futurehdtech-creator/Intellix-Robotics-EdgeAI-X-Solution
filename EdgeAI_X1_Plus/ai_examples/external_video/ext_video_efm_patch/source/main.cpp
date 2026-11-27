#include "frame_prefetch.hpp"
#include "gst_reader.hpp"
#include "perf.hpp"
#include "pipeline.hpp"
#include "prepared_input.hpp"
#include "render.hpp"
#include <future>
#ifndef HOST_DECODE_ONLY
#include "efm_sink.hpp"
#include "model.hpp"
#endif
#include <csignal>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <thread>
#include <unistd.h>
#ifndef TARGET_CHIP
#define TARGET_CHIP "host-decode-only"
#endif
static std::atomic<bool> stopping{false};
static_assert(std::atomic<bool>::is_always_lock_free,
              "signal flag must be lock-free");
static void stop(int) { stopping.store(true, std::memory_order_relaxed); }
using namespace ext;
struct Job {
  uint64_t result_seq = 0, result_pts = 0;
  Frame frame;
  std::vector<uint8_t> input;
  Result result;
  Timings timings;
  PerfClock::time_point started, decoded, pre_enqueued, out_enqueued;
};
int main(int argc, char **argv) {
  try {
    const std::vector<std::string> allowed = {
        "--source",   "--uri",        "--live",         "--width",
        "--height",   "--frames",     "--efm",          "--decode-only",
        "--decoded-output", "--decoded-metadata", "--efm-verify-copy", "--metadata", "--raw-output", "--model",        "--task",
        "--input",    "--size",       "--conf",         "--stream",
        "--output",   "--shape",      "--pipeline",     "--queue-depth",
        "--rtsp-latency-ms", "--decoder", "--efm-me",   "--copy-mode",  "--decode-ahead", "--color-format"};
    std::map<std::string, std::string> args;
    std::vector<std::string> output, shape;
    for (int i = 1; i < argc; i++) {
      std::string k = argv[i];
      if (k == "--version") {
        std::cout << "test_eazyai_ext_video unified EFM v1.10-refguard1 " << TARGET_CHIP
                  << '\n';
        return 0;
      }
      need(std::find(allowed.begin(), allowed.end(), k) != allowed.end(),
           "unknown option: " + k);
      need(i + 1 < argc, "all options require a value");
      std::string v = argv[++i];
      if (k == "--output")
        output.push_back(v);
      else if (k == "--shape")
        shape.push_back(v);
      else
        args[k] = v;
    }
    auto get = [&](const std::string &k, const std::string &def = "") {
      auto it = args.find(k);
      return it == args.end() ? def : it->second;
    };
    auto integer = [&](const std::string &k, int def) {
      return std::stoi(get(k, std::to_string(def)));
    };
    std::cout << "APP_VERSION unified-efm=v1.10-refguard1 target=" << TARGET_CHIP << std::endl;
    int w = integer("--width", 1920), h = integer("--height", 1080),
        limit = integer("--frames", 0);
    bool live = integer("--live", 0), efm = integer("--efm", 1),
         decode_only = integer("--decode-only", 0);
    need(w >= 2 && h >= 2 && w <= 7680 && h <= 4320 && !(w & 1) && !(h & 1) &&
             limit >= 0,
         "invalid even NV12 dimensions/frame limit");
    need(get("--decoder", "software") == "software", "only software decode is supported; hardware decode is disabled");
    need(!get("--uri", get("--source")).empty(), "--source required");
    const int rtsp_latency=integer("--rtsp-latency-ms",500);
    need(rtsp_latency>=0 && rtsp_latency<=5000,"rtsp-latency-ms must be 0..5000");
    std::signal(SIGINT, stop);
    std::signal(SIGTERM, stop);
    std::string meta = get("--metadata");
    need(!meta.empty(), "--metadata required");
    int md = ::open(meta.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0644);
    need(md >= 0, "metadata exists or parent directory is not writable");
    close(md);
    std::ofstream log(meta);
    need(bool(log), "cannot open metadata");
    std::ofstream raw;
    if (!get("--raw-output").empty()) {
      int rd = ::open(get("--raw-output").c_str(), O_CREAT | O_EXCL | O_WRONLY,
                      0644);
      need(rd >= 0, "raw output already exists or is not writable");
      close(rd);
      raw.open(get("--raw-output"), std::ios::binary);
      need(raw.is_open(), "cannot open raw output");
    }

    const int verify_copy=integer("--efm-verify-copy",0);
    need(verify_copy==0 || verify_copy==1,"efm-verify-copy must be 0 or 1");
    need(!verify_copy || efm,"efm-verify-copy requires EFM mode");
    std::ofstream decoded_raw,decoded_meta;
    need(get("--decoded-output").empty()==get("--decoded-metadata").empty(),
         "decoded-output and decoded-metadata must be provided together");
    if(!get("--decoded-output").empty()) {
      for(auto key:{"--decoded-output","--decoded-metadata"}) {
        int fd=::open(get(key).c_str(),O_CREAT | O_EXCL | O_WRONLY,0644);
        need(fd>=0,"decoded diagnostic output exists or is not writable");close(fd);
      }
      decoded_raw.open(get("--decoded-output"),std::ios::binary);
      decoded_meta.open(get("--decoded-metadata"));
      need(decoded_raw.is_open() && decoded_meta.is_open(),"cannot open decoded diagnostics");
      std::cout<<"DIAGNOSTICS decoded_nv12=1 before_preprocess=1 affects_performance=1"<<std::endl;
    }
    const bool parallel = get("--pipeline", "parallel") == "parallel";
    need(parallel || get("--pipeline", "parallel") == "serial",
         "--pipeline must be parallel or serial");
    const int depth = integer("--queue-depth", 1);
    need(depth >= 1 && depth <= 4, "queue-depth must be 1..4");
    const std::string me_mode = get("--efm-me", "mapped");
    need(me_mode == "cached" || me_mode == "mapped",
         "--efm-me must be cached or mapped");
    const auto copy_mode = get("--copy-mode", "row");
    need(copy_mode == "row" || copy_mode == "bulk",
         "--copy-mode must be row or bulk");
    const auto ahead = integer("--decode-ahead", 0);
    const auto color_format = get("--color-format", "rgb");
    need(ahead >= 0 && ahead <= 2, "decode-ahead must be 0..2");
    need(color_format == "rgb" || color_format == "rgbx",
         "--color-format must be rgb or rgbx");
    need(!decode_only || !efm, "decode-only must use --efm 0");
#ifndef HOST_DECODE_ONLY
    struct Env {
      Env() {
        need(!ea_env_open(EA_ENV_ENABLE_IAV | EA_ENV_ENABLE_CAVALRY |
                          EA_ENV_ENABLE_VPROC | EA_ENV_ENABLE_NNCTRL),
             "ea_env_open failed");
      }
      ~Env() { ea_env_close(); }
    };
    std::unique_ptr<Env> env;
    if (!decode_only)
      env.reset(new Env);
    ModelConfig cfg;
    if (!decode_only) {
      cfg.path = get("--model");
      cfg.task = get("--task");
      cfg.input = get("--input");
      cfg.size = integer("--size", 416);
      cfg.conf = std::stod(get("--conf", ".25"));
      need(cfg.conf > 0 && cfg.conf < 1, "invalid confidence");
      cfg.outputs = output;
      for (auto &s : shape) {
        std::array<size_t, 4> a{};
        std::istringstream is(s);
        char sep;
        need(bool(is >> a[0] >> sep) && a[0] > 0 && sep == ',', "bad shape");
        for (int i = 1; i < 4; i++) {
          need(bool(is >> a[i]) && a[i] > 0, "bad shape");
          if (i < 3)
            need(bool(is >> sep) && sep == ',', "bad shape");
        }
        is >> std::ws;
        need(is.eof(), "trailing shape fields");
        cfg.shapes.push_back(a);
      }
    }
    std::unique_ptr<Model> model;
    std::unique_ptr<EfmSink> sink;
#else
    need(decode_only && !efm, "host build supports decode-only only");
#endif
    gst_init(nullptr, nullptr);
    std::string uri = get("--uri", get("--source"));
    if (uri.find("://") == std::string::npos) {
      GError *error = nullptr;
      gchar *absolute = g_canonicalize_filename(uri.c_str(), nullptr);
      gchar *encoded = gst_filename_to_uri(absolute, &error);
      g_free(absolute);
      need(encoded, "cannot convert filename to URI");
      uri = encoded;
      g_free(encoded);
      if (error)
        g_error_free(error);
    }
    std::promise<InputSpec> ready;
    auto spec_future = ready.get_future().share();
    InputSpec prep_spec, render_spec;
    std::unique_ptr<Reader> reader;
    std::unique_ptr<Preprocessor> prep;
    std::unique_ptr<FramePrefetch> prefetch;
    uint64_t acquired = 0;
    uint64_t read_count = 0, count = 0, first_pts = 0;
    Timeline timeline;
    PerfStats stats;
    auto playback_wall = PerfClock::now();
    Stages<Job> stages;
    stages.infer_start = [&] {
      try {
        InputSpec spec;
        if (stopping.load()) {
          ready.set_value(spec);
          return;
        }
#ifndef HOST_DECODE_ONLY
        if (!decode_only) {
          model.reset(new Model);
          model->open(cfg, w, h);
          spec = model->input_spec();
        }
#endif
        ready.set_value(spec);
      } catch (...) {
        ready.set_exception(std::current_exception());
        throw;
      }
    };
    stages.infer_end = [&] {
#ifndef HOST_DECODE_ONLY
      model.reset();
#endif
    };
    stages.prepare_start = [&] {
      prep_spec = spec_future.get();
      if (stopping.load())
        return;
      if (!decode_only) {
        prep.reset(new Preprocessor);
        prep->open(prep_spec, color_format == "rgbx");
      }
      if (ahead) {
        prefetch.reset(new FramePrefetch(
            ahead, stopping,
            [&](const std::atomic<bool> *cancel) {
              reader.reset(new Reader(uri, w, h, live, cancel,
                                      copy_mode == "row", &stopping, unsigned(rtsp_latency)));
            },
            [&](Frame &f, Timings *t) {
              if (limit && acquired >= unsigned(limit))
                return false;
              if (!reader->next(f, t))
                return false;
              ++acquired;
              return true;
            },
            [&] { reader.reset(); }));
      } else {
        reader.reset(
            new Reader(uri, w, h, live, &stopping, copy_mode == "row", nullptr, unsigned(rtsp_latency)));
      }
    };
    stages.prepare_end = [&] {
      prefetch.reset();
      reader.reset();
      prep.reset();
    };
    stages.output_start = [&] { render_spec = spec_future.get(); };
    stages.output_end = [&] {
#ifndef HOST_DECODE_ONLY
      sink.reset();
#endif
    };
    stages.prepare = [&](Job &j) {
      if (limit && read_count >= unsigned(limit))
        return false;
      const auto prepare_tick = PerfClock::now();
      j.started = prepare_tick;
      const auto cpu = perf_cpu_now_ms();
      j.timings.clear();
      j.result = Result{};
      if (prefetch) {
        if (!prefetch->next(j.frame, j.timings, j.started, j.decoded))
          return false;
      } else {
        if (!reader->next(j.frame, &j.timings))
          return false;
        j.decoded = PerfClock::now();
        j.timings["decode_wait_copy_ms"] = perf_ms(j.started);
      }
      if(decoded_raw.is_open()) {
        auto dump_tick=PerfClock::now();
        decoded_raw.write(reinterpret_cast<const char *>(j.frame.nv12.data()),j.frame.nv12.size());
        decoded_meta<<"{\"seq\":"<<j.frame.seq<<",\"source_pts_ns\":"<<j.frame.pts_ns
                    <<",\"width\":"<<j.frame.w<<",\"height\":"<<j.frame.h<<"}\n";
        need(bool(decoded_raw) && bool(decoded_meta),"decoded diagnostics write failed");
        j.timings["decoded_dump_ms"]=perf_ms(dump_tick);
      }
      auto tick = PerfClock::now();
      const auto pre_cpu = perf_cpu_now_ms();
      if (prep)
        prep->run(j.frame, j.input, &j.timings);
      j.timings["preprocess_ms"] = perf_ms(tick);
      perf_record_cpu(j.timings, "preprocess_cpu_ms", pre_cpu);
      perf_record_cpu(j.timings, "prepare_cpu_ms", cpu);
      j.timings["prepare_wall_ms"] = perf_ms(prepare_tick);
      j.timings["read_prepare_latency_ms"] = perf_ms(j.started);
      ++read_count;
      return true;
    };
    stages.infer = [&](Job &j) {
      const auto cpu = perf_cpu_now_ms();
#ifndef HOST_DECODE_ONLY
      if (model)
        j.result = model->infer(j.input);
#endif
      j.timings.insert(j.result.timings.begin(), j.result.timings.end());
      perf_record_cpu(j.timings, "infer_cpu_ms", cpu);
      j.result_seq = j.frame.seq;
      j.result_pts = j.frame.pts_ns;
    };
    stages.output = [&](Job &j) {
      need(j.result_seq == j.frame.seq && j.result_pts == j.frame.pts_ns,
           "frame/result identity mismatch");
      auto output_tick = PerfClock::now();
      const auto cpu = perf_cpu_now_ms();
      auto &f = j.frame;
      auto &r = j.result;
      auto &timings = j.timings;
      if (!count)
        stats.start = j.started;
      auto tick = PerfClock::now();
      if (!decode_only)
        draw_result(f, r, get("--task"), render_spec.lb);
      timings["draw_ms"] = perf_ms(tick);
#ifndef HOST_DECODE_ONLY
      if (efm && !sink) {
        tick = PerfClock::now();
        sink.reset(new EfmSink);
        sink->open(integer("--stream", -1), w, h, me_mode == "cached",
                   copy_mode == "row", bool(verify_copy));
        timings["efm_attach_ms"] = perf_ms(tick);
      }
#endif
      if (!count) {
        first_pts = f.pts_ns;
        playback_wall = PerfClock::now();
      }
      need(f.pts_ns >= first_pts, "source PTS moved backwards");
      auto due = playback_wall + std::chrono::nanoseconds(f.pts_ns - first_pts);
      tick = PerfClock::now();
      if (!live)
        while (!stopping.load() && PerfClock::now() < due)
          std::this_thread::sleep_for(std::chrono::milliseconds(2));
      timings["pace_wait_ms"] = perf_ms(tick);
      // Already-dequeued work is completed on a user stop; no uninitialized EFM
      // buffer is fed.
      uint64_t hw = 0;
      tick = PerfClock::now();
#ifndef HOST_DECODE_ONLY
      if (sink)
        need(!ea_env_hw_timer_pts(&hw), "cannot query 90 kHz hardware PTS");
#endif
      uint64_t efm_pts = timeline.map(f.pts_ns, hw);
      timings["pts_map_ms"] = perf_ms(tick);
#ifndef HOST_DECODE_ONLY
      if (sink) {
        auto t = sink->feed(f, efm_pts);
        timings.insert(t.begin(), t.end());
      }
#endif
      timings["presentation_lag_ms"] = std::max(
          0., std::chrono::duration<double, std::milli>(PerfClock::now() - due)
                  .count());
      timings["decoded_to_submit_ms"] = perf_ms(j.decoded);
      tick = PerfClock::now();
      if (raw.is_open()) {
        raw.write(reinterpret_cast<const char *>(f.nv12.data()), f.nv12.size());
        need(bool(raw),"processed NV12 write failed");
      }
      timings["raw_write_ms"] = perf_ms(tick);
      timings["frame_before_log_ms"] = perf_ms(j.started);
      tick = PerfClock::now();
      log << "{\"nv12_colorimetry\":\"bt709-limited\",\"seq\":" << f.seq
          << ",\"source_pts_ns\":" << f.pts_ns
          << ",\"duration_ns\":" << f.duration_ns
          << ",\"efm_pts_90k\":" << efm_pts
          << ",\"efm_submitted\":" << (efm ? "true" : "false")
          << ",\"width\":" << w << ",\"height\":" << h;
      log << ",\"pipeline\":\"" << (parallel ? "parallel" : "serial")
          << "\",\"queue_depth\":" << depth << ",\"efm_me\":\"" << me_mode
          << "\",\"copy_mode\":\"" << copy_mode
          << "\",\"decode_ahead\":" << ahead << ",\"color_format\":\""
          << color_format << "\"";
#ifndef HOST_DECODE_ONLY
      log << ",\"rtsp_latency_ms\":" << rtsp_latency << ",\"rtsp_drop_on_latency\":false";
      log << ",\"task\":\"" << get("--task") << "\",\"boxes\":[";
      bool comma = false;
      for (auto &b : r.boxes) {
        if (comma)
          log << ',';
        comma = true;
        log << "{\"xyxy\":[" << b.x0 << ',' << b.y0 << ',' << b.x1 << ','
            << b.y1 << "],\"score\":" << b.score << ",\"class_id\":" << b.cls
            << ",\"keypoints\":[";
        for (size_t k = 0; k < b.kpt.size(); k++) {
          if (k)
            log << ',';
          log << b.kpt[k];
        }
        log << "]}";
      }
      log << ']';
#endif
      log << ",\"timing_ms\":{";
      bool timing_comma = false;
      for (auto &p : timings) {
        if (timing_comma)
          log << ',';
        timing_comma = true;
        log << '"' << p.first << "\":" << p.second;
      }
      log << '}';
      log << ",\"process_ms\":"
          << std::chrono::duration<double, std::milli>(
                 std::chrono::steady_clock::now() - j.decoded)
                 .count()
          << "}\n";
      log.flush();
      need(bool(log) && (!raw.is_open() || bool(raw)), "output write failed");
      timings["log_write_flush_ms"] = perf_ms(tick);
      timings["output_stage_ms"] = perf_ms(output_tick);
      timings["frame_latency_ms"] = perf_ms(j.decoded);
      perf_record_cpu(timings, "output_cpu_ms", cpu);
      stats.add(timings);

      ++count;
      if (count % 30 == 0) {
        stats.print("interval");
        std::cout << "processed=" << count << " source_pts_ns=" << f.pts_ns
                  << std::endl;
      }
    };
    std::cout << "pipeline=" << (parallel ? "parallel" : "serial")
              << " queue_depth=" << depth << " efm_me=" << me_mode
              << " copy_mode=" << copy_mode << " decode_ahead=" << ahead
              << " color_format=" << color_format
              << " file_policy=ordered-backpressure "
                 "rtsp_policy=drop-decoded-raw-only"
              << std::endl;
    PipelineCounts counts;
    try {
      counts = run_stages(stages, parallel, live, depth, stopping);
    } catch (...) {
      stats.print("error");
      throw;
    }
    for(auto stream:{&raw,&decoded_raw,&decoded_meta})if(stream->is_open()) {
      stream->flush();need(bool(*stream),"diagnostic output flush failed");
    }
    stats.print("final");
    std::cout << "PIPELINE prepared=" << counts.prepared
              << " inferred=" << counts.inferred
              << " output=" << counts.submitted
              << " dropped_pre_infer=" << counts.dropped
              << " slots=" << counts.slots << std::endl;
    std::cout << "completed frames=" << count << " efm=" << efm << std::endl;
    need(count > 0 || stopping.load(), "no decoded frames");
    need(live || stopping.load() || counts.prepared == counts.submitted,
         "file pipeline lost frames");
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "ERROR: " << e.what() << '\n';
    return 2;
  }
}
