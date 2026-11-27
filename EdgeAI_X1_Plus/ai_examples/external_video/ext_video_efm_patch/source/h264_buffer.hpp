#pragma once
#include "h264_guard.hpp"
#include "h264_slice.hpp"
#include <gst/gst.h>
namespace ext {
// Read only RTP headers. gst_buffer_map() on fragmented packets can merge and
// copy their payload; checking sequence numbers must not require that copy.
inline RtpHeader inspect_rtp_buffer(GstBuffer *b) {
  RtpHeader r;uint8_t header[12];
  if(!b)return r;
  size_t n=gst_buffer_get_size(b);
  if(n<12 || gst_buffer_extract(b,0,header,12)!=12 || (header[0]>>6)!=2)return r;
  size_t h=12+4*(header[0]&15);if(h>n)return r;
  if(header[0]&16) {
    uint8_t ext[4];if(n-h<4 || gst_buffer_extract(b,h,ext,4)!=4)return r;
    size_t bytes=4+4*((size_t(ext[2])<<8)|ext[3]);if(bytes>n-h)return r;h+=bytes;
  }
  uint8_t padding=0;
  if(header[0]&32) {
    if(gst_buffer_extract(b,n-1,&padding,1)!=1 || !padding)return r;
  }
  if(padding>n-h || n-h-padding==0)return r;
  r.valid=true;r.seq=(uint16_t(header[2])<<8)|header[3];
  r.timestamp=(uint32_t(header[4])<<24)|(uint32_t(header[5])<<16)|(uint32_t(header[6])<<8)|header[7];
  r.ssrc=(uint32_t(header[8])<<24)|(uint32_t(header[9])<<16)|(uint32_t(header[10])<<8)|header[11];
  return r;
}
// Walk one access unit without merging its payload memories. Framing is the
// same check as before; when params/slice are provided, the heads of SPS/PPS
// and of the first VCL NAL are copied (a few hundred bytes at most) so the
// reference-chain reader can prove frame_num continuity.
inline H264Unit inspect_h264_buffer_impl(GstBuffer *b, unsigned length_size,
                                         H264ParamSets *params,
                                         SliceRefInfo *slice) {
  H264Unit u;
  if (!b) {
    u.valid = false;
    return u;
  }
  size_t n = gst_buffer_get_size(b);
  if (!length_size) {
    // AnnexB needs start-code scanning. AVC/AU, used by the reported stream,
    // has an O(number-of-NALs) fast path below without payload merging.
    GstMapInfo map{};
    u.valid = false;
    if (gst_buffer_map(b, &map, GST_MAP_READ)) {
      u = inspect_h264(map.data, map.size, 0);
      gst_buffer_unmap(b, &map);
    }
    return u;
  }
  if (!n || length_size > 4) {
    u.valid = false;
    return u;
  }
  size_t at = 0;
  bool saw_vcl = false;
  while (at < n) {
    uint8_t prefix[4], header = 0;
    if (n - at < length_size ||
        gst_buffer_extract(b, at, prefix, length_size) != length_size) {
      u.valid = false;
      break;
    }
    size_t len = 0;
    for (unsigned j = 0; j < length_size; ++j)
      len = (len << 8) | prefix[j];
    at += length_size;
    if (!len || len > n - at || gst_buffer_extract(b, at, &header, 1) != 1 ||
        !h264_nal_header(u, header, len)) {
      u.valid = false;
      break;
    }
    const unsigned type = header & 31, nri = (header >> 5) & 3;
    if (params && (type == 7 || type == 8 || (!saw_vcl && type >= 1 && type <= 5))) {
      // SPS/PPS can be longer than a slice header (scaling lists, VUI). Bound
      // the copy; an over-long parameter set is left unchecked, not guessed.
      uint8_t head[1024];
      size_t take = len < sizeof(head) ? len : sizeof(head);
      if (gst_buffer_extract(b, at, head, take) == take) {
        if (type == 7 || type == 8)
          params->parse_nal(head, take);
        else if (slice)
          params->parse_slice(head, take, type, nri, *slice);
      }
      if (type >= 1 && type <= 5)
        saw_vcl = true;
    }
    at += len;
  }
  return u;
}
inline H264Unit inspect_h264_buffer(GstBuffer *b, unsigned length_size) {
  return inspect_h264_buffer_impl(b, length_size, nullptr, nullptr);
}
inline H264Unit inspect_h264_buffer(GstBuffer *b, unsigned length_size,
                                    H264ParamSets &params, SliceRefInfo &slice) {
  return inspect_h264_buffer_impl(b, length_size, &params, &slice);
}
} // namespace ext
