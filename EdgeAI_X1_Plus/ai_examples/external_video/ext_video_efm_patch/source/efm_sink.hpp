#pragma once
#include "common.hpp"
#include "efm_pixels.hpp"
#include "efm_state.hpp"
#include "perf.hpp"
#include <cerrno>
#include <fcntl.h>
#include <iav_ioctl.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <unistd.h>
extern "C" {
#include <lib_efm.h>
}
#include <core/eazyai_core.h>
#include <iostream>
namespace ext {
class EfmSink {
  int fd = -1, lock = -1, stream = 0;
  bool initialized = false, cached_me = false, row_copy = true, verify_copy = false;
  EfmPixels pixels;
  uint64_t audited=0;
  efm_stream_cfg cfg{};

public:
  ~EfmSink() {
    if (initialized)
      efm_lib_deinit();
    if (fd >= 0)
      close(fd);
    if (lock >= 0) {
      flock(lock, LOCK_UN);
      close(lock);
    }
  }
  void open(int id, int w, int h, bool use_cached_me = false,
            bool use_row_copy = true, bool verify = false) {
    verify_copy=verify;
    cached_me = use_cached_me;
    row_copy = use_row_copy;
    need(id >= 0 && id < 8, "EFM stream must be 0..7");
    stream = id;
    std::string p =
        "/tmp/test_eazyai_ext_video_efm_" + std::to_string(id) + ".lock";
    lock = ::open(p.c_str(), O_CREAT | O_RDWR | O_NOFOLLOW, 0600);
    need(lock >= 0 && !flock(lock, LOCK_EX | LOCK_NB),
         "EFM stream already owned by another unified worker (or cannot lock)");
    fd = ::open("/dev/iav", O_RDWR);
    need(fd >= 0, "cannot open /dev/iav");
    ea_stream_info_t info{};
    need(!ea_env_stream_info(id, &info), "cannot query encoder stream");
    iav_queryinfo query{};
    query.qid = IAV_INFO_STREAM;
    query.arg.stream.id = id;
    const int query_result = ioctl(fd, IAV_IOC_QUERY_INFO, &query);
    need(query_result == 0,
         "cannot query encoder state: " + std::string(strerror(errno)));
    const auto state = query.arg.stream.state;
    std::cout << "efm preflight stream=" << id
              << " state=" << stream_state_name(state) << '(' << int(state)
              << ") visible=" << info.width << 'x' << info.height
              << " requested=" << w << 'x' << h << std::endl;
    need(info.width == w && info.height == h,
         "encoder visible dimensions must match output; selected=" +
             std::to_string(info.width) + "x" + std::to_string(info.height));
    need(efm_attach_state(state),
         "cannot attach EFM stream " + std::to_string(id) + ": state=" +
             stream_state_name(state) + "(" + std::to_string(int(state)) +
             "); require STARTING or ENCODING; IDLE needs explicit encoder "
             "start, STOPPING must finish first");
    efm_usr_cfg u{};
    u.iav_fd = fd;
    u.stream_map = 1U << id;
    need(!efm_lib_init(&u), "EFM library initialization failed");
    initialized = true;
    cfg.stream_id = id;
    need(!efm_get_stream_cfg(&cfg) && cfg.efm_enable && !cfg.efm_blur_enable,
         "stream must already have EFM enabled and blur disabled");
    need(cfg.stream_type == IAV_STREAM_TYPE_H264 ||
             cfg.stream_type == IAV_STREAM_TYPE_H265,
         "EFM stream must encode H264/H265");
    // Accept vertical DSP alignment only; a different visible size must be
    // configured explicitly.
    need(cfg.pool_info.yuv_size.width == unsigned(w) &&
             cfg.pool_info.yuv_size.height >= unsigned(h) &&
             cfg.pool_info.yuv_size.height <= unsigned(h + 31),
         "EFM pool differs from configured output geometry");
    std::cout << "attach EFM stream=" << id << " visible=" << w << 'x' << h
              << " pool=" << cfg.pool_info.yuv_size.width << 'x'
              << cfg.pool_info.yuv_size.height << '\n';
  }
  Timings feed(const Frame &frame, uint64_t pts) {
    Timings timings;
    auto tick = PerfClock::now();
    efm_buf_info b{};
    b.stream_id = stream;
    need(!efm_get_buf(&b), "efm_get_buf failed");
    timings["efm_get_ms"] = perf_ms(tick);
    tick = PerfClock::now();
    // Geometry checks precede every write. Driver cache synchronization remains
    // in efm_feed_buf; no skip_cache_sync flag is enabled.
    EfmLayout layout;
    layout.y = static_cast<uint8_t *>(b.yuv_luma_vir_addr);
    layout.uv = static_cast<uint8_t *>(b.yuv_chroma_vir_addr);
    layout.pitch = b.yuv_pitch;
    layout.height = b.yuv_height;
    layout.me1 = {static_cast<uint8_t *>(b.me1_vir_addr), b.me1_pitch,
                  b.me1_width, b.me1_height};
    layout.me0 = {static_cast<uint8_t *>(b.me0_vir_addr), b.me0_pitch,
                  b.me0_width, b.me0_height};
    layout.h265 = cfg.stream_type == IAV_STREAM_TYPE_H265;
    auto parts = pixels.write(frame, layout, cached_me, row_copy);
    timings.insert(parts.begin(), parts.end());
    timings["efm_copy_me_ms"] = perf_ms(tick);
    if(verify_copy) {
      auto audit_tick=PerfClock::now();pixels.verify(frame,layout);
      timings["efm_verify_copy_ms"]=perf_ms(audit_tick);
      if(audited++%30==0)std::cout<<"EFM_AUDIT verified="<<audited<<" seq="<<frame.seq
        <<" pitch="<<layout.pitch<<" pool_height="<<layout.height
        <<" scope=CPU-mapped-YUV-ME skip_cache_sync=0"<<std::endl;
    }
    tick = PerfClock::now();
    efm_feed_cfg f{};
    f.pts = pts;
    need(!efm_feed_buf(&b, &f), "efm_feed_buf failed");
    timings["efm_feed_ms"] = perf_ms(tick);
    return timings;
  }
};
} // namespace ext
