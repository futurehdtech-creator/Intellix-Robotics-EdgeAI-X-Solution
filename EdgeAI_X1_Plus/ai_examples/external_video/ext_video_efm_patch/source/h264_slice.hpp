#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace ext {
// Minimal H.264 parameter-set and slice-header reader used only to prove that
// the reference-picture chain is continuous. It intentionally stops at the
// fields needed for frame_num; it is not a conformance or entropy validator.
// Any stream this parser cannot prove is reported as unchecked and retains the
// previous sequence/framing/IDR behavior instead of guessing damage.
class H264BitReader {
  const uint8_t *data_;
  size_t size_, pos_ = 0;

public:
  H264BitReader(const uint8_t *data, size_t size) : data_(data), size_(size) {}
  bool bit(unsigned &value) {
    if (pos_ >= size_ * 8)
      return false;
    value = (data_[pos_ >> 3] >> (7 - (pos_ & 7))) & 1;
    ++pos_;
    return true;
  }
  bool bits(unsigned count, uint32_t &value) {
    if (count > 32 || pos_ + count > size_ * 8)
      return false;
    uint32_t v = 0;
    for (unsigned i = 0; i < count; ++i) {
      unsigned b;
      if (!bit(b))
        return false;
      v = (v << 1) | b;
    }
    value = v;
    return true;
  }
  bool ue(uint32_t &value) {
    unsigned zeros = 0, b;
    for (;;) {
      if (!bit(b))
        return false;
      if (b)
        break;
      if (++zeros > 31)
        return false;
    }
    uint32_t suffix = 0;
    if (zeros && !bits(zeros, suffix))
      return false;
    value = ((uint32_t(1) << zeros) - 1) + suffix;
    return true;
  }
  bool se(int32_t &value) {
    uint32_t v;
    if (!ue(v))
      return false;
    value = (v & 1) ? int32_t((v + 1) / 2) : -int32_t(v / 2);
    return true;
  }
};
// Remove emulation-prevention bytes from a NAL payload head. The caller keeps
// its own fixed buffer; this path runs per access unit and never allocates.
inline bool h264_rbsp(const uint8_t *src, size_t size, uint8_t *dst, size_t cap,
                      size_t &written) {
  written = 0;
  unsigned zeros = 0;
  for (size_t i = 0; i < size; ++i) {
    if (zeros >= 2 && src[i] == 3) {
      zeros = 0;
      continue;
    }
    // Slice NALs are far longer than the header fields this reader needs.
    // Truncation after cap bytes is expected; callers fail gracefully if a
    // required field crossed the boundary.
    if (written >= cap)
      break;
    dst[written++] = src[i];
    zeros = src[i] ? 0 : zeros + 1;
  }
  return written > 0;
}
struct SpsRefInfo {
  bool valid = false;
  bool progressive = false; // frame_mbs_only_flag
  bool gaps_allowed = false;
  bool separate_colour_plane = false;
  unsigned log2_max_frame_num = 4;
};
struct PpsRefInfo {
  bool valid = false;
  unsigned sps_id = 0;
};
// Parsed from the first VCL NAL of one access unit.
struct SliceRefInfo {
  bool parsed = false;
  bool reference = false;   // nal_ref_idc != 0
  bool idr = false;         // nal_unit_type 5
  bool first_slice = false; // first_mb_in_slice == 0
  bool field = false;       // field_pic_flag, only for non-progressive SPS
  bool progressive = false;
  bool gaps_allowed = false;
  uint32_t frame_num = 0;
  unsigned log2_max_frame_num = 0;
};
class H264ParamSets {
  std::array<SpsRefInfo, 32> sps_{};
  std::array<PpsRefInfo, 256> pps_{};
  static bool high_profile(uint32_t profile) {
    switch (profile) {
    case 100:
    case 110:
    case 122:
    case 244:
    case 44:
    case 83:
    case 86:
    case 118:
    case 128:
    case 138:
    case 139:
    case 134:
    case 135:
      return true;
    default:
      return false;
    }
  }
  static bool skip_scaling_list(H264BitReader &br, unsigned size) {
    int32_t last = 8, next = 8, delta;
    for (unsigned j = 0; j < size; ++j) {
      if (next) {
        if (!br.se(delta))
          return false;
        next = ((last + delta) % 256 + 256) % 256;
      }
      if (next)
        last = next;
    }
    return true;
  }
  bool parse_sps(const uint8_t *nal, size_t size) {
    if (size < 4 || (nal[0] & 31) != 7)
      return false;
    uint8_t rbsp[1024];
    size_t n = 0;
    if (!h264_rbsp(nal + 1, size - 1, rbsp, sizeof(rbsp), n))
      return false;
    H264BitReader br(rbsp, n);
    uint32_t profile, constraints, level, id;
    if (!br.bits(8, profile) || !br.bits(8, constraints) ||
        !br.bits(8, level) || !br.ue(id) || id >= 32)
      return false;
    bool separate = false;
    if (high_profile(profile)) {
      uint32_t chroma, depth;
      if (!br.ue(chroma) || chroma > 3)
        return false;
      if (chroma == 3) {
        unsigned b;
        if (!br.bit(b))
          return false;
        separate = b != 0;
      }
      if (!br.ue(depth) || !br.ue(depth))
        return false;
      unsigned qpprime, scaling;
      if (!br.bit(qpprime) || !br.bit(scaling))
        return false;
      if (scaling) {
        const unsigned lists = chroma == 3 ? 12 : 8;
        for (unsigned i = 0; i < lists; ++i) {
          unsigned present;
          if (!br.bit(present))
            return false;
          if (present && !skip_scaling_list(br, i < 6 ? 16 : 64))
            return false;
        }
      }
    }
    uint32_t log2_minus4, poc_type;
    if (!br.ue(log2_minus4) || log2_minus4 > 12 || !br.ue(poc_type) ||
        poc_type > 2)
      return false;
    if (poc_type == 0) {
      uint32_t unused;
      if (!br.ue(unused) || unused > 12)
        return false;
    } else if (poc_type == 1) {
      unsigned always;
      int32_t offset;
      uint32_t cycle;
      if (!br.bit(always) || !br.se(offset) || !br.se(offset) ||
          !br.ue(cycle) || cycle > 255)
        return false;
      for (uint32_t i = 0; i < cycle; ++i)
        if (!br.se(offset))
          return false;
    }
    uint32_t refs, width, height;
    unsigned gaps, frame_only;
    if (!br.ue(refs) || !br.bit(gaps) || !br.ue(width) || !br.ue(height) ||
        !br.bit(frame_only))
      return false;
    SpsRefInfo &s = sps_[id];
    s.valid = true;
    s.log2_max_frame_num = log2_minus4 + 4;
    s.gaps_allowed = gaps != 0;
    s.progressive = frame_only != 0;
    s.separate_colour_plane = separate;
    return true;
  }
  bool parse_pps(const uint8_t *nal, size_t size) {
    if (size < 2 || (nal[0] & 31) != 8)
      return false;
    uint8_t rbsp[256];
    size_t n = 0;
    if (!h264_rbsp(nal + 1, size - 1, rbsp, sizeof(rbsp), n))
      return false;
    H264BitReader br(rbsp, n);
    uint32_t id, sps_id;
    if (!br.ue(id) || id >= 256 || !br.ue(sps_id) || sps_id >= 32)
      return false;
    pps_[id].valid = true;
    pps_[id].sps_id = sps_id;
    return true;
  }

public:
  void reset() {
    sps_.fill(SpsRefInfo{});
    pps_.fill(PpsRefInfo{});
  }
  bool parse_nal(const uint8_t *nal, size_t size) {
    if (!nal || !size)
      return false;
    if ((nal[0] & 31) == 7)
      return parse_sps(nal, size);
    if ((nal[0] & 31) == 8)
      return parse_pps(nal, size);
    return false;
  }
  // AVCDecoderConfigurationRecord from the depay caps. Returns true if at least
  // one SPS or PPS was parsed; individual bad records are ignored.
  bool parse_avc_config(const uint8_t *p, size_t n) {
    if (!p || n < 7 || p[0] != 1)
      return false;
    bool any = false;
    size_t at = 6;
    unsigned count = p[5] & 31;
    for (unsigned i = 0; i < count; ++i) {
      if (at + 2 > n)
        return any;
      size_t len = (size_t(p[at]) << 8) | p[at + 1];
      at += 2;
      if (at + len > n)
        return any;
      any = parse_nal(p + at, len) || any;
      at += len;
    }
    if (at >= n)
      return any;
    count = p[at++];
    for (unsigned i = 0; i < count; ++i) {
      if (at + 2 > n)
        return any;
      size_t len = (size_t(p[at]) << 8) | p[at + 1];
      at += 2;
      if (at + len > n)
        return any;
      any = parse_nal(p + at, len) || any;
      at += len;
    }
    return any;
  }
  // Parse first_mb_in_slice/slice_type/pic_parameter_set_id/frame_num from the
  // first VCL NAL of an access unit. Returns false when the stream uses a
  // profile/geometry this reader cannot prove; the caller must then leave the
  // reference check unchecked rather than treating it as damage.
  bool parse_slice(const uint8_t *nal, size_t size, unsigned nal_type,
                   unsigned nal_ref_idc, SliceRefInfo &out) const {
    out = SliceRefInfo{};
    out.reference = nal_ref_idc != 0;
    out.idr = nal_type == 5;
    if (size < 2 || nal_type < 1 || nal_type > 5)
      return false;
    uint8_t rbsp[128];
    size_t n = 0;
    if (!h264_rbsp(nal + 1, size - 1, rbsp, sizeof(rbsp), n))
      return false;
    H264BitReader br(rbsp, n);
    uint32_t first_mb, slice_type, pps_id;
    if (!br.ue(first_mb) || !br.ue(slice_type) || slice_type > 9 ||
        !br.ue(pps_id) || pps_id >= 256)
      return false;
    const PpsRefInfo &pps = pps_[pps_id];
    if (!pps.valid)
      return false;
    const SpsRefInfo &sps = sps_[pps.sps_id];
    if (!sps.valid)
      return false;
    if (sps.separate_colour_plane) {
      uint32_t plane;
      if (!br.bits(2, plane))
        return false;
    }
    uint32_t frame_num;
    if (!br.bits(sps.log2_max_frame_num, frame_num))
      return false;
    out.frame_num = frame_num;
    out.first_slice = first_mb == 0;
    out.progressive = sps.progressive;
    out.gaps_allowed = sps.gaps_allowed;
    out.log2_max_frame_num = sps.log2_max_frame_num;
    if (!sps.progressive) {
      unsigned field, bottom;
      if (!br.bit(field))
        return false;
      out.field = field != 0;
      if (out.field && !br.bit(bottom))
        return false;
    }
    out.parsed = true;
    return true;
  }
};
} // namespace ext
