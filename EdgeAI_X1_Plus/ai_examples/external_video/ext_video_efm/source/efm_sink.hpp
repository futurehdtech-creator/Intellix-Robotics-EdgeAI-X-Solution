#pragma once
#include "common.hpp"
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
  bool initialized = false;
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
  void open(int id, int w, int h) {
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
    need(info.width == w && info.height == h,
         "encoder visible dimensions must match output");
    iav_queryinfo query{};
    query.qid = IAV_INFO_STREAM;
    query.arg.stream.id = id;
    need(!ioctl(fd, IAV_IOC_QUERY_INFO, &query) &&
             query.arg.stream.state == IAV_STREAM_STATE_ENCODING,
         "selected encoder is not running; configure a spare EFM stream "
         "explicitly first");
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
  void feed(const Frame &frame, uint64_t pts) {
    const int w = frame.w, h = frame.h;
    efm_buf_info b{};
    b.stream_id = stream;
    need(!efm_get_buf(&b), "efm_get_buf failed");
    // EFM has no cancel call. On invalid SDK geometry stop immediately; never
    // write beyond pool bounds.
    need(b.yuv_luma_vir_addr && b.yuv_chroma_vir_addr && b.yuv_pitch >= w &&
             b.yuv_height >= h && !(b.yuv_pitch & 1) && !(b.yuv_height & 1),
         "invalid EFM YUV layout");
    need(b.me1_vir_addr && b.me1_width > 0 && b.me1_height > 0 &&
             b.me1_pitch >= b.me1_width,
         "invalid EFM ME1 layout");
    if (cfg.stream_type == IAV_STREAM_TYPE_H265)
      need(b.me0_vir_addr && b.me0_width > 0 && b.me0_height > 0 &&
               b.me0_pitch >= b.me0_width,
           "invalid EFM ME0 layout");
    auto dy = static_cast<uint8_t *>(b.yuv_luma_vir_addr),
         duv = static_cast<uint8_t *>(b.yuv_chroma_vir_addr);
    auto sy = frame.nv12.data(), suv = sy + size_t(w) * h;
    for (int j = 0; j < b.yuv_height; j++) {
      int row = std::min(h - 1, j);
      memcpy(dy + size_t(j) * b.yuv_pitch, sy + size_t(row) * w, w);
      std::fill(dy + size_t(j) * b.yuv_pitch + w,
                dy + size_t(j + 1) * b.yuv_pitch, sy[size_t(row + 1) * w - 1]);
    }
    for (int j = 0; j < b.yuv_height / 2; j++) {
      auto from = suv + size_t(std::min(h / 2 - 1, j)) * w;
      memcpy(duv + size_t(j) * b.yuv_pitch, from, w);
      for (int i = w; i < b.yuv_pitch; i += 2) {
        duv[size_t(j) * b.yuv_pitch + i] = from[w - 2];
        duv[size_t(j) * b.yuv_pitch + i + 1] = from[w - 1];
      }
    }
    me_down(static_cast<uint8_t *>(b.me1_vir_addr), b.me1_pitch, b.me1_width,
            b.me1_height, dy, b.yuv_pitch, w, h, 4);
    if (cfg.stream_type == IAV_STREAM_TYPE_H265)
      me_down(static_cast<uint8_t *>(b.me0_vir_addr), b.me0_pitch, b.me0_width,
              b.me0_height, static_cast<uint8_t *>(b.me1_vir_addr), b.me1_pitch,
              b.me1_width, b.me1_height, 2);
    efm_feed_cfg f{};
    f.pts = pts;
    need(!efm_feed_buf(&b, &f), "efm_feed_buf failed");
  }
};
} // namespace ext
