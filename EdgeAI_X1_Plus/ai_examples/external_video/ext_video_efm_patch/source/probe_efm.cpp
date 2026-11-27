// Read-only IAV stream/resource probe. No ea_env_open, EFM init/get/feed, or
// SET ioctl.
#include "efm_state.hpp"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>
int main(int argc, char **argv) {
  int wanted = -1;
  if (argc == 3 && !strcmp(argv[1], "--stream")) {
    char *end = nullptr;
    long n = strtol(argv[2], &end, 10);
    if (*end || n < 0 || n > 7) {
      fprintf(stderr, "stream must be 0..7\n");
      return 2;
    }
    wanted = n;
  } else if (argc != 1) {
    fprintf(stderr, "Usage: probe_efm [--stream 0..7]\n");
    return 2;
  }
  int fd = open("/dev/iav", O_RDONLY);
  if (fd < 0) {
    perror("open /dev/iav");
    return 2;
  }
  int failed = 0;
  for (int id = 0; id < 8; id++) {
    if (wanted >= 0 && id != wanted)
      continue;
    iav_queryinfo q{};
    q.qid = IAV_INFO_STREAM;
    q.arg.stream.id = id;
    if (ioctl(fd, IAV_IOC_QUERY_INFO, &q)) {
      printf("stream=%d query_error=%s\n", id, strerror(errno));
      if (wanted >= 0)
        failed = 1;
      continue;
    }
    printf("stream=%d state=%s(%d)", id,
           ext::stream_state_name(q.arg.stream.state), int(q.arg.stream.state));
    iav_stream_cfg f{};
    f.id = id;
    f.cid = IAV_STMCFG_FORMAT;
    bool format_ok = ioctl(fd, IAV_IOC_GET_STREAM_CONFIG, &f) == 0;
    if (format_ok)
      printf(" codec=%d visible=%ux%u enc_src_id=%u", int(f.arg.format.type),
             f.arg.format.enc_win.width, f.arg.format.enc_win.height,
             f.arg.format.enc_src_id);
    else {
      printf(" format_query_error=%s", strerror(errno));
      failed = 1;
    }
    iav_stream_resource r{};
    r.stream_id = id;
    bool resource_ok = ioctl(fd, IAV_IOC_GET_STREAM_RESOURCE, &r) == 0;
    if (resource_ok)
      printf(" efm_enable=%u blur=%u efm_size=%ux%u skip_waiting=%u",
             r.efm_enable, r.efm_blur_enable, r.efm_size.width,
             r.efm_size.height, r.efm_skip_waiting);
    else {
      printf(" resource_query_error=%s", strerror(errno));
      failed = 1;
    }
    bool attach = ext::efm_attach_state(q.arg.stream.state) && format_ok &&
                  resource_ok && r.efm_enable && !r.efm_blur_enable &&
                  f.arg.format.enc_src_id == IAV_SRCBUF_EFM &&
                  (f.arg.format.type == IAV_STREAM_TYPE_H264 ||
                   f.arg.format.type == IAV_STREAM_TYPE_H265) &&
                  f.arg.format.enc_win.width == 1920 &&
                  f.arg.format.enc_win.height == 1080;
    printf(" candidate_1080p_efm=%s\n", attach ? "yes" : "no");
  }
  close(fd);
  return failed ? 1 : 0;
}
