#pragma once
#include <iav_ioctl.h>
namespace ext {
inline const char *stream_state_name(iav_stream_state state) {
  switch (state) {
  case IAV_STREAM_STATE_IDLE:
    return "IDLE";
  case IAV_STREAM_STATE_STARTING:
    return "STARTING";
  case IAV_STREAM_STATE_ENCODING:
    return "ENCODING";
  case IAV_STREAM_STATE_STOPPING:
    return "STOPPING";
  default:
    return "UNKNOWN";
  }
}
inline bool efm_attach_state(iav_stream_state state) {
  // Cooper DSPv6 lib_efm accepts STARTING while waiting for its first frame.
  // A new producer must not attach while the encoder is stopping.
  return state == IAV_STREAM_STATE_STARTING ||
         state == IAV_STREAM_STATE_ENCODING;
}
} // namespace ext
