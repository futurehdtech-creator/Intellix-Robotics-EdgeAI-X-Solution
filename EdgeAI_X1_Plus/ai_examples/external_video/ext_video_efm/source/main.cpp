#include "gst_reader.hpp"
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
static volatile std::sig_atomic_t stopping = 0;
static void stop(int) { stopping = 1; }
using namespace ext;
int main(int argc, char **argv) {
  try {
    const std::vector<std::string> allowed = {
        "--source", "--uri",    "--live",        "--width",    "--height",
        "--frames", "--efm",    "--decode-only", "--metadata", "--raw-output",
        "--model",  "--task",   "--input",       "--size",     "--conf",
        "--stream", "--output", "--shape"};
    std::map<std::string, std::string> args;
    std::vector<std::string> output, shape;
    for (int i = 1; i < argc; i++) {
      std::string k = argv[i];
      if (k == "--version") {
        std::cout << "test_eazyai_ext_video unified EFM v1 " << TARGET_CHIP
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
    int w = integer("--width", 1920), h = integer("--height", 1080),
        limit = integer("--frames", 0);
    bool live = integer("--live", 0), efm = integer("--efm", 1),
         decode_only = integer("--decode-only", 0);
    need(w >= 2 && h >= 2 && w <= 7680 && h <= 4320 && !(w & 1) && !(h & 1) &&
             limit >= 0,
         "invalid even NV12 dimensions/frame limit");
    need(!get("--uri", get("--source")).empty(), "--source required");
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
    std::unique_ptr<Model> model;
    std::unique_ptr<EfmSink> sink;
    if (!decode_only) {
      env.reset(new Env);
      ModelConfig c;
      c.path = get("--model");
      c.task = get("--task");
      c.input = get("--input");
      c.size = integer("--size", 416);
      c.conf = std::stod(get("--conf", ".25"));
      need(c.conf > 0 && c.conf < 1, "conf must be between zero and one");
      c.outputs = output;
      for (auto &s : shape) {
        std::array<size_t, 4> a{};
        std::istringstream is(s);
        char sep;
        need(bool(is >> a[0] >> sep) && a[0] > 0 && sep == ',', "bad shape");
        for (int j = 1; j < 4; j++) {
          need(bool(is >> a[j]) && a[j] > 0, "bad shape");
          if (j < 3)
            need(bool(is >> sep) && sep == ',', "bad shape");
        }
        is >> std::ws;
        need(is.eof(), "unexpected trailing shape values");
        c.shapes.push_back(a);
      }
      model.reset(new Model);
      model->open(c, w, h);
    }
    if (efm) {
      need(!decode_only, "decode-only must use --efm 0");
      sink.reset(new EfmSink);
      sink->open(integer("--stream", -1), w, h);
    }
#else
    need(decode_only && !efm, "host build supports decode-only, EFM disabled");
#endif
    std::string uri = get("--uri", get("--source"));
    if (uri.find("://") == std::string::npos) {
      GError *error = nullptr;
      gchar *absolute = g_canonicalize_filename(uri.c_str(), nullptr);
      gchar *encoded = gst_filename_to_uri(absolute, &error);
      g_free(absolute);
      need(encoded, "cannot convert local filename to URI");
      uri = encoded;
      g_free(encoded);
      if (error)
        g_error_free(error);
    }
    Reader reader(uri, w, h, live, &stopping);
    Frame f;
    Timeline timeline;
    uint64_t first_pts = 0, count = 0;
    auto wall = std::chrono::steady_clock::now();
    while (!stopping && (!limit || count < unsigned(limit)) && reader.next(f)) {
      auto start = std::chrono::steady_clock::now();
#ifndef HOST_DECODE_ONLY
      Result r;
      if (model)
        r = model->run(f);
#endif
      if (!count) {
        wall = std::chrono::steady_clock::now();
        first_pts = f.pts_ns;
      }
      // File playback is paced by decoded timestamps, not frame-count/fps
      // synthesis.
      if (!live) {
        need(f.pts_ns >= first_pts, "source PTS moved backwards");
        auto due = wall + std::chrono::nanoseconds(f.pts_ns - first_pts);
        while (!stopping && std::chrono::steady_clock::now() < due)
          std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
      if (stopping)
        break;
      uint64_t hw = 0;
#ifndef HOST_DECODE_ONLY
      if (sink)
        need(!ea_env_hw_timer_pts(&hw), "cannot query 90 kHz hardware PTS");
#endif
      uint64_t efm_pts = timeline.map(f.pts_ns, hw);
#ifndef HOST_DECODE_ONLY
      if (sink)
        sink->feed(f, efm_pts);
#endif
      if (raw.is_open())
        raw.write(reinterpret_cast<const char *>(f.nv12.data()), f.nv12.size());
      log << "{\"nv12_colorimetry\":\"bt709-limited\",\"seq\":" << f.seq
          << ",\"source_pts_ns\":" << f.pts_ns
          << ",\"duration_ns\":" << f.duration_ns
          << ",\"efm_pts_90k\":" << efm_pts
          << ",\"efm_submitted\":" << (efm ? "true" : "false")
          << ",\"width\":" << w << ",\"height\":" << h;
#ifndef HOST_DECODE_ONLY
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
      log << ",\"process_ms\":"
          << std::chrono::duration<double, std::milli>(
                 std::chrono::steady_clock::now() - start)
                 .count()
          << "}\n";
      log.flush();
      need(bool(log) && (!raw.is_open() || bool(raw)), "output write failed");
      count++;
      if (count % 30 == 0)
        std::cout << "processed=" << count << " source_pts_ns=" << f.pts_ns
                  << std::endl;
    }
    std::cout << "completed frames=" << count << " efm=" << efm << std::endl;
    need(count > 0 || stopping, "no decoded frames");
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "ERROR: " << e.what() << '\n';
    return 2;
  }
}
