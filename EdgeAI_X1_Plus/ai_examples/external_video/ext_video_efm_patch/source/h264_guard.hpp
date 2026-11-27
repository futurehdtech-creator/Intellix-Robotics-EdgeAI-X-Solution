#pragma once
#include "h264_slice.hpp"
#include <cstddef>
#include <cstdint>
#include <mutex>
namespace ext {
struct H264Unit {
  bool valid = true, vcl = false, idr = false;
};
inline bool h264_nal_header(H264Unit &unit,uint8_t first,size_t n) {
  if (!n || (first&128) || !(first&31) || (first&31)>23) return false;
  auto type=first&31;
  if(type>=1 && type<=5) {
    if(n<2) return false;
    unit.vcl=true;
    if(type==5) {if(!(first&96))return false;unit.idr=true;}
  }
  return true;
}
inline bool h264_nal(H264Unit &unit,const uint8_t *p,size_t n) {
  return n && h264_nal_header(unit,p[0],n);
}
// Validate framing, not the full entropy-coded slice syntax. Never classify
// image contents as damaged by appearance, color or a "gray frame" heuristic.
inline H264Unit inspect_h264(const uint8_t *p,size_t n,unsigned length_size) {
  H264Unit u;
  if(!p || !n){u.valid=false;return u;}
  if(length_size) {
    if(length_size>4){u.valid=false;return u;}
    size_t at=0;
    while(at<n) {
      if(n-at<length_size){u.valid=false;break;}
      size_t len=0;for(unsigned j=0;j<length_size;++j)len=(len<<8)|p[at++];
      if(!len || len>n-at || !h264_nal(u,p+at,len)){u.valid=false;break;}
      at+=len;
    }
    return u;
  }
  auto start=[&](size_t at)->unsigned {
    if(at+3<=n && !p[at] && !p[at+1] && p[at+2]==1)return 3;
    if(at+4<=n && !p[at] && !p[at+1] && !p[at+2] && p[at+3]==1)return 4;
    return 0;
  };
  size_t at=0;while(at<n && !start(at)){if(p[at]){u.valid=false;return u;}++at;}
  if(at==n){u.valid=false;return u;}
  while(at<n) {
    unsigned prefix=start(at);if(!prefix){u.valid=false;return u;}
    size_t begin=at+prefix,end=begin;
    while(end<n && !start(end))++end;
    if(!h264_nal(u,p+begin,end-begin)){u.valid=false;return u;}
    at=end;
  }
  return u;
}
struct RtpHeader {
  bool valid=false;
  uint16_t seq=0;
  uint32_t ssrc=0, timestamp=0;
};
inline RtpHeader inspect_rtp(const uint8_t *p,size_t n) {
  RtpHeader r;
  if(!p || n<12 || (p[0]>>6)!=2)return r;
  size_t h=12+4*(p[0]&15);
  if(h>n)return r;
  if(p[0]&16) {
    if(n-h<4)return r;
    size_t extension=4+4*((size_t(p[h+2])<<8)|p[h+3]);
    if(extension>n-h)return r;
    h+=extension;
  }
  size_t padding=(p[0]&32)?p[n-1]:0;
  if((p[0]&32) && !padding)return r;
  if(padding>n-h || n-h-padding==0)return r;
  r.valid=true;r.seq=(uint16_t(p[2])<<8)|p[3];
  r.timestamp=(uint32_t(p[4])<<24)|(uint32_t(p[5])<<16)|(uint32_t(p[6])<<8)|p[7];
  r.ssrc=(uint32_t(p[8])<<24)|(uint32_t(p[9])<<16)|(uint32_t(p[10])<<8)|p[11];
  return r;
}
// Per H264 media track. RTP/probe threads can differ; synchronize the reference
// state. Recovery is fail-closed: no dependent picture is passed until an IDR
// whose packets were all observed.
//
// Two independent loss signatures are checked before the decoder:
//   1. RTP sequence holes (packet-level loss, including reordered delivery).
//   2. H.264 reference-picture frame_num discontinuity (whole encoded pictures
//      dropped by an upstream encoder/relay while RTP sequence stayed
//      continuous, e.g. a re-sequencing RTSP proxy). Only reference pictures
//      participate; non-reference B pictures never change the chain. Streams
//      whose SPS declares gaps_in_frame_num_allowed, interlaced/field streams,
//      or parameter sets this minimal reader cannot prove are left unchecked
//      instead of inventing damage.
class H264ReferenceGuard {
  std::mutex mutex;
  bool waiting=true,seen_rtp=false,damaged_picture=false;
  uint16_t sequence=0;
  uint32_t ssrc=0;
  bool have_ref=false;
  uint32_t last_ref=0;
public:
  uint64_t gaps=0, resets=0, rejected=0, recovered=0, malformed=0;
  uint64_t ref_gaps=0, ref_checked=0, ref_unchecked=0;
  void invalidate(){
    std::lock_guard<std::mutex> lock(mutex);
    waiting=true;have_ref=false;++resets;
  }
  bool packet(const RtpHeader &rtp) {
    std::lock_guard<std::mutex> lock(mutex);
    if(!rtp.valid){waiting=true;damaged_picture=true;++malformed;return false;}
    bool gap=false;
    if(seen_rtp && rtp.ssrc==ssrc) {
      uint16_t delta=uint16_t(rtp.seq-sequence);
      if(delta==0 || delta>32768)return false; // duplicate/late after jitter reordering
      if(delta>1){waiting=true;gap=true;gaps+=delta-1;++resets;}
    }else if(seen_rtp){waiting=true;gap=true;++resets;}
    // Even an IDR AU must be rejected when packets from that picture are missing.
    // Latch until an AU is observed: depay may emit the previous AU only when
    // the next RTP timestamp arrives. Clearing on timestamp change is unsafe.
    damaged_picture=damaged_picture || gap;
    sequence=rtp.seq;ssrc=rtp.ssrc;seen_rtp=true;
    return true;
  }
  bool access_unit(const H264Unit &u,bool discont,bool corrupt,
                   const SliceRefInfo &slice=SliceRefInfo{}) {
    std::lock_guard<std::mutex> lock(mutex);
    if(discont){waiting=true;have_ref=false;++resets;}
    bool damaged=damaged_picture;damaged_picture=false;
    if(!u.valid || corrupt || damaged){waiting=true;++malformed;++rejected;return false;}
    if(u.idr){
      waiting=false;++recovered;
      // An IDR is self-contained regardless of its header values. Use its
      // parsed frame_num as the new chain origin when available so encoders
      // that do not zero frame_num at IDR do not cause a false gap later.
      if(slice.parsed){have_ref=true;last_ref=slice.frame_num;}
      else have_ref=false;
      return true;
    }
    if(waiting && u.vcl){++rejected;return false;}
    if(u.vcl && slice.parsed && slice.reference &&
       slice.first_slice && !slice.field && slice.progressive) {
      ++ref_checked;
      if(have_ref && !slice.gaps_allowed) {
        uint32_t mask=(uint32_t(1)<<slice.log2_max_frame_num)-1;
        uint32_t expected=(last_ref+1)&mask;
        if(slice.frame_num!=expected){
          // A reference picture is missing between the last accepted one and
          // this AU. Do not hand the decoder a chain it cannot repair.
          waiting=true;++ref_gaps;++rejected;return false;
        }
      }
      have_ref=true;last_ref=slice.frame_num;
    }else if(u.vcl && slice.reference){
      ++ref_unchecked;
    }
    return true; // SPS/PPS/SEI can configure the decoder while awaiting IDR
  }
  void counts(uint64_t &g,uint64_t &r,uint64_t &d,uint64_t &i,uint64_t &m) {
    std::lock_guard<std::mutex> lock(mutex);g=gaps;r=resets;d=rejected;i=recovered;m=malformed;
  }
  void reference_counts(uint64_t &g,uint64_t &c,uint64_t &u) {
    std::lock_guard<std::mutex> lock(mutex);g=ref_gaps;c=ref_checked;u=ref_unchecked;
  }
};
} // namespace ext
