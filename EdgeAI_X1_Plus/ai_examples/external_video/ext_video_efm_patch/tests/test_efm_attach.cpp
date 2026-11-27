#include "efm_sink.hpp"
#include <cassert>
#include <cstdarg>
#include <iostream>
#include <string>
static iav_stream_state state = IAV_STREAM_STATE_STARTING;
static int width = 1920, height = 1080, init_count = 0, cfg_count = 0,
           deinit_count = 0, query_fail = 0;
static std::vector<uint8_t> y(1920 * 1088), uv(1920 * 544), me1(512 * 272),
    me0(256 * 136);
static int feeds = 0;
static bool use_h265 = false;
extern "C" {
int __real_open(const char *, int, ...);
int __wrap_open(const char *path, int flags, ...) {
  mode_t mode = 0;
  if (flags & O_CREAT) {
    va_list ap;
    va_start(ap, flags);
    mode = va_arg(ap, int);
    va_end(ap);
  }
  return __real_open(!strcmp(path, "/dev/iav") ? "/dev/null" : path, flags,
                     mode);
}
int __wrap_ioctl(int, unsigned long request, ...) {
  va_list ap;
  va_start(ap, request);
  auto p = va_arg(ap, void *);
  va_end(ap);
  assert(request == IAV_IOC_QUERY_INFO);
  if (query_fail) {
    errno = EIO;
    return -1;
  }
  auto q = static_cast<iav_queryinfo *>(p);
  q->arg.stream.state = state;
  return 0;
}
int ea_env_stream_info(int stream, ea_stream_info_t *info) {
  assert(stream == 1);
  info->width = width;
  info->height = height;
  return 0;
}
int efm_lib_init(efm_usr_cfg *cfg) {
  assert(cfg->stream_map == (1U << 1));
  init_count++;
  return 0;
}
int efm_lib_deinit() {
  deinit_count++;
  return 0;
}
int efm_get_stream_cfg(efm_stream_cfg *cfg) {
  cfg_count++;
  cfg->efm_enable = 1;
  cfg->efm_blur_enable = 0;
  cfg->stream_type = use_h265 ? IAV_STREAM_TYPE_H265 : IAV_STREAM_TYPE_H264;
  cfg->pool_info.yuv_size.width = 1920;
  cfg->pool_info.yuv_size.height = 1088;
  return 0;
}
int efm_get_buf(efm_buf_info *b) {
  assert(b->stream_id == 1);
  b->yuv_luma_vir_addr = y.data();
  b->yuv_chroma_vir_addr = uv.data();
  b->yuv_pitch = 1920;
  b->yuv_height = 1088;
  b->me1_vir_addr = me1.data();
  b->me1_pitch = 512;
  b->me1_width = 480;
  b->me1_height = 272;
  b->me0_vir_addr = me0.data();
  b->me0_pitch = 256;
  b->me0_width = 240;
  b->me0_height = 136;
  return 0;
}
int efm_feed_buf(efm_buf_info *b, efm_feed_cfg *f) {
  assert(b->stream_id == 1 && f->pts == 123456 && !f->skip_cache_sync &&
         !f->is_last_frame);
  ++feeds;
  return 0;
}
}
static void check(iav_stream_state next, bool allowed,
                  const char *expected = "") {
  state = next;
  init_count = cfg_count = deinit_count = 0;
  bool opened = false;
  std::string error;
  try {
    ext::EfmSink sink;
    sink.open(1, 1920, 1080);
    opened = true;
  } catch (const std::exception &e) {
    error = e.what();
  }
  assert(opened == allowed);
  if (allowed) {
    assert(init_count == 1 && cfg_count == 1 && deinit_count == 1);
  } else {
    assert(init_count == 0 && cfg_count == 0 && deinit_count == 0);
    assert(error.find(expected) != std::string::npos);
  }
}
int main() {
  check(IAV_STREAM_STATE_STARTING, true);
  check(IAV_STREAM_STATE_ENCODING, true);
  check(IAV_STREAM_STATE_IDLE, false, "state=IDLE(0)");
  check(IAV_STREAM_STATE_STOPPING, false, "state=STOPPING(3)");
  check(IAV_STREAM_STATE_UNKNOWN, false, "state=UNKNOWN(255)");
  width = 3840;
  height = 2160;
  check(IAV_STREAM_STATE_ENCODING, false, "dimensions must match");
  width = 1920;
  height = 1080;
  query_fail = 1;
  check(IAV_STREAM_STATE_STARTING, false, "cannot query encoder state");
  query_fail = 0;
  state = IAV_STREAM_STATE_ENCODING;
  ext::Frame frame;
  frame.w = 1920;
  frame.h = 1080;
  frame.nv12.resize(1920 * 1080 * 3 / 2);
  for (size_t i = 0; i < frame.nv12.size(); ++i)
    frame.nv12[i] = uint8_t(i * 71 + i / 31);
  for (bool h265 : {false, true}) {
    use_h265 = h265;
    std::vector<uint8_t> old_y, old_uv, old_me1, old_me0;
    for (bool cached : {false, true}) {
      ext::EfmSink sink;
      sink.open(1, 1920, 1080, cached,true,true);
      auto timings = sink.feed(frame, 123456);
      assert(timings.at("efm_verify_copy_ms")>=0 && timings.at("efm_get_ms") >= 0 &&
             timings.at("efm_copy_me_ms") >= 0 &&
             timings.at("efm_me1_compute_ms") >= 0 &&
             timings.at("efm_feed_ms") >= 0);
      if (!cached) {
        old_y = y;
        old_uv = uv;
        old_me1 = me1;
        old_me0 = me0;
      } else
        assert(old_y == y && old_uv == uv && old_me1 == me1 && old_me0 == me0);
    }
  }
  assert(feeds == 4);
  std::cout << "PASS: real EfmSink feed integration H264/H265 cached/mapped "
               "bytes identical, PTS/stream and mandatory cache sync retained; "
               "actual EfmSink::open accepts STARTING/ENCODING, rejects "
               "IDLE/STOPPING/UNKNOWN, 4K mismatch, ioctl errors; no hardware "
               "touched\n";
}
