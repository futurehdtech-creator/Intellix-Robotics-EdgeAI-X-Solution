#include "h264_guard.hpp"
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
using namespace ext;

// Build one AVC slice NAL: first_mb_in_slice(0), slice_type, pps 0, frame_num.
// log2_max_frame_num is 4 in the embedded x264 SPS below.
static std::vector<uint8_t> slice_nal(uint8_t header, unsigned slice_type,
                                      unsigned frame_num,
                                      unsigned first_mb = 0) {
  std::vector<uint8_t> out{header};
  unsigned bit = 0;
  auto put = [&](unsigned v, unsigned n) {
    for (int i = int(n) - 1; i >= 0; --i) {
      if ((bit & 7) == 0)
        out.push_back(0);
      if ((v >> i) & 1)
        out.back() |= uint8_t(1u << (7 - (bit & 7)));
      ++bit;
    }
  };
  auto ue = [&](uint32_t v) {
    unsigned len = 0;
    for (uint32_t x = v + 1; x > 1; x >>= 1)
      ++len;
    put(0, len);
    put(v + 1, len + 1);
  };
  ue(first_mb);
  ue(slice_type);
  ue(0); // pic_parameter_set_id
  put(frame_num, 4);
  put(1, 1); // rbsp_stop_one_bit; the reader ignores trailing bits
  return out;
}
static SliceRefInfo parse(H264ParamSets &params, uint8_t header,
                          unsigned slice_type, unsigned frame_num,
                          unsigned first_mb = 0) {
  auto nal = slice_nal(header, slice_type, frame_num, first_mb);
  SliceRefInfo s;
  bool ok = params.parse_slice(nal.data(), nal.size(), header & 31,
                               (header >> 5) & 3, s);
  assert(ok && s.parsed);
  return s;
}
static H264Unit unit(bool idr) {
  H264Unit u;
  u.valid = true;
  u.vcl = true;
  u.idr = idr;
  return u;
}
int main() {
  // SPS/PPS from the real x264 High/B-frame fixture used by the RTSP tests:
  // profile 100, log2_max_frame_num_minus4=0, pic_order_cnt_type=0,
  // gaps_in_frame_num_allowed_flag=0, frame_mbs_only_flag=1.
  const uint8_t sps[] = {0x67, 0x64, 0x00, 0x1e, 0xac, 0xd9, 0x40, 0xa0,
                         0x2f, 0xf9, 0x70, 0x16, 0xa0, 0x20, 0x20, 0x28,
                         0x00, 0x00, 0x03, 0x00, 0x08, 0x00, 0x00, 0x03,
                         0x01, 0xe0, 0x78, 0xb1, 0x6c, 0xb0};
  const uint8_t pps[] = {0x68, 0xef, 0x8f, 0xcb};
  H264ParamSets params;
  assert(params.parse_nal(sps, sizeof(sps)));
  assert(params.parse_nal(pps, sizeof(pps)));

  // The same parameter sets must arrive through the depay codec_data record.
  const uint8_t config[] = {
      0x01, 0x64, 0x00, 0x1e, 0xff, 0xe1, 0x00, 0x1e, 0x67, 0x64, 0x00, 0x1e,
      0xac, 0xd9, 0x40, 0xa0, 0x2f, 0xf9, 0x70, 0x16, 0xa0, 0x20, 0x20, 0x28,
      0x00, 0x00, 0x03, 0x00, 0x08, 0x00, 0x00, 0x03, 0x01, 0xe0, 0x78, 0xb1,
      0x6c, 0xb0, 0x01, 0x00, 0x04, 0x68, 0xef, 0x8f, 0xcb};
  H264ParamSets from_config;
  assert(from_config.parse_avc_config(config, sizeof(config)));
  assert(parse(from_config, 0x41, 0, 1).frame_num == 1);

  // Reference-chain continuity across x264 decode order:
  // IDR(0) P(1) Bref(2) Bnonref(3) P(3) ...
  H264ReferenceGuard guard;
  assert(guard.access_unit(unit(true), false, false,
                           parse(params, 0x65, 2, 0)));
  assert(guard.access_unit(unit(false), false, false,
                           parse(params, 0x41, 0, 1)));
  assert(guard.access_unit(unit(false), false, false,
                           parse(params, 0x41, 6, 2)));
  // A non-reference B may carry the next reference's frame_num; it must not
  // advance or break the chain.
  auto b = parse(params, 0x01, 6, 3);
  assert(!b.reference && !b.idr);
  assert(guard.access_unit(unit(false), false, false, b));
  assert(guard.access_unit(unit(false), false, false,
                           parse(params, 0x41, 0, 3)));
  uint64_t rg = 0, rc = 0, ru = 0;
  guard.reference_counts(rg, rc, ru);
  assert(rg == 0 && rc == 3);

  // Missing reference picture: frame_num jumps 3 -> 5. The dependent AU must
  // not reach the decoder, and the guard must stay closed until a clean IDR.
  assert(!guard.access_unit(unit(false), false, false,
                            parse(params, 0x41, 0, 5)));
  assert(!guard.access_unit(unit(false), false, false,
                            parse(params, 0x01, 6, 6)));
  assert(!guard.access_unit(unit(false), false, false,
                            parse(params, 0x41, 0, 6)));
  guard.reference_counts(rg, rc, ru);
  assert(rg == 1);
  assert(guard.access_unit(unit(true), false, false,
                           parse(params, 0x65, 2, 0)));
  assert(guard.access_unit(unit(false), false, false,
                           parse(params, 0x41, 0, 1)));

  // A previously unseen IDR frame_num becomes the new origin; a following
  // reference that continues from it is accepted (no repeated false gaps).
  H264ReferenceGuard odd_idr;
  assert(odd_idr.access_unit(unit(true), false, false,
                             parse(params, 0x65, 2, 7)));
  assert(odd_idr.access_unit(unit(false), false, false,
                             parse(params, 0x41, 0, 8)));
  odd_idr.reference_counts(rg, rc, ru);
  assert(rg == 0);

  // Cases the minimal reader cannot prove must pass unchecked, not freeze.
  H264ReferenceGuard unchecked;
  auto first = parse(params, 0x41, 0, 1);
  assert(unchecked.access_unit(unit(true), false, false, first));
  SliceRefInfo not_first = parse(params, 0x41, 0, 9, 3);
  assert(not_first.parsed && !not_first.first_slice);
  assert(unchecked.access_unit(unit(false), false, false, not_first));
  SliceRefInfo interlaced = parse(params, 0x41, 0, 9);
  interlaced.progressive = false;
  assert(unchecked.access_unit(unit(false), false, false, interlaced));
  SliceRefInfo unknown;
  unknown.reference = true;
  unknown.idr = false;
  assert(unchecked.access_unit(unit(false), false, false, unknown));
  unchecked.reference_counts(rg, rc, ru);
  assert(rg == 0 && ru == 3);

  // gaps_in_frame_num_allowed streams legitimately skip frame_num values.
  H264ReferenceGuard gaps_allowed;
  assert(gaps_allowed.access_unit(unit(true), false, false,
                                  parse(params, 0x65, 2, 0)));
  SliceRefInfo gap_ok = parse(params, 0x41, 0, 1);
  gap_ok.gaps_allowed = true;
  assert(gaps_allowed.access_unit(unit(false), false, false, gap_ok));
  SliceRefInfo gap_skipped = parse(params, 0x41, 0, 4);
  gap_skipped.gaps_allowed = true;
  assert(gaps_allowed.access_unit(unit(false), false, false, gap_skipped));
  assert(gaps_allowed.access_unit(unit(false), false, false,
                                  parse(params, 0x41, 0, 5)));
  gaps_allowed.reference_counts(rg, rc, ru);
  assert(rg == 0);

  // Sequence loss still takes precedence and is not bypassed by the new check.
  H264ReferenceGuard seq;
  assert(seq.packet({true, 1, 7, 0}));
  assert(seq.access_unit(unit(true), false, false,
                         parse(params, 0x65, 2, 0)));
  assert(seq.packet({true, 3, 7, 3000})); // packet 2 missing
  assert(!seq.access_unit(unit(false), false, false,
                          parse(params, 0x41, 0, 1)));
  assert(seq.access_unit(unit(true), false, false,
                         parse(params, 0x65, 2, 0)));

  std::cout << "PASS: SPS/PPS/AVC-config parsing, reference frame_num chain, "
               "B-frame non-reference immunity, fail-closed recovery, "
               "gaps_allowed/interlaced/unknown pass-through\n";
}
