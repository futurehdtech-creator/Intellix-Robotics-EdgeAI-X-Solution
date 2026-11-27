#include "h264_guard.hpp"
#include <cassert>
#include <iostream>
#include <vector>
#include <thread>
using namespace ext;
int main() {
  const uint8_t avc[]={0,0,0,2,0x65,0x88};
  auto idr=inspect_h264(avc,sizeof(avc),4);assert(idr.valid && idr.idr && idr.vcl);
  const uint8_t annex[]={0,0,0,1,0x67,0x11,0,0,1,0x41,0x88};
  auto pred=inspect_h264(annex,sizeof(annex),0);assert(pred.valid && !pred.idr && pred.vcl);
  for(size_t n=0;n<sizeof(avc);++n)assert(!inspect_h264(avc,n,4).valid);
  const uint8_t empty[]={0,0,0,0},bad_nal[]={1,0xe5};
  assert(!inspect_h264(empty,sizeof(empty),4).valid);
  assert(!inspect_h264(bad_nal,sizeof(bad_nal),1).valid);
  std::vector<uint8_t> packet(14,0);packet[0]=0x80;packet[1]=96;packet[3]=1;packet[11]=7;
  packet[12]=0x65;packet[13]=0x88;
  auto r=inspect_rtp(packet.data(),packet.size());assert(r.valid && r.seq==1 && r.ssrc==7);
  for(size_t n=0;n<13;++n)assert(!inspect_rtp(packet.data(),n).valid);
  packet[0]=0x90;assert(!inspect_rtp(packet.data(),14).valid);packet[0]=0xa0;packet.back()=0;
  assert(!inspect_rtp(packet.data(),14).valid);
  H264ReferenceGuard guard;
  // No GstRTPPacketLost event or corrupted-buffer flag is supplied in this test.
  assert(guard.packet({true,65534,7,0}));assert(!guard.access_unit(pred,false,false));
  assert(guard.packet({true,65535,7,3000}));assert(guard.access_unit(idr,false,false));
  assert(guard.packet({true,0,7,6000}));assert(guard.access_unit(pred,false,false));
  assert(!guard.packet({true,0,7,6000})); // duplicate
  assert(!guard.packet({true,65535,7,3000})); // late
  assert(guard.packet({true,2,7,9000}));assert(!guard.access_unit(pred,false,false));
  assert(guard.packet({true,3,7,12000}));assert(!guard.access_unit(pred,false,false));
  assert(guard.packet({true,4,7,15000}));assert(guard.access_unit(idr,false,false));
  // A gap within an IDR picture must not unblock dependent pictures.
  assert(guard.packet({true,5,7,18000}));assert(guard.packet({true,7,7,18000}));
  assert(!guard.access_unit(idr,false,false));
  assert(guard.packet({true,8,7,21000}));assert(!guard.access_unit(pred,false,false));
  assert(guard.packet({true,9,7,24000}));assert(guard.access_unit(idr,false,false));
  assert(guard.packet({true,10,8,27000}));assert(!guard.access_unit(pred,false,false)); // SSRC
  assert(guard.packet({true,11,8,30000}));assert(guard.access_unit(idr,false,false));
  assert(!guard.access_unit(pred,true,false));assert(guard.access_unit(idr,false,false));
  assert(!guard.access_unit(pred,false,true));assert(guard.access_unit(idr,false,false));
  // Depay may defer an incomplete IDR until the following RTP timestamp.
  assert(guard.packet({true,12,8,33000}));assert(guard.packet({true,14,8,36000}));
  assert(!guard.access_unit(idr,false,false)); // timestamp change must not clear the gap latch
  assert(guard.packet({true,15,8,39000}));assert(!guard.access_unit(pred,false,false));
  assert(guard.packet({true,16,8,42000}));assert(guard.access_unit(idr,false,false));
  uint64_t gaps,resets,dropped,idrs,malformed;guard.counts(gaps,resets,dropped,idrs,malformed);
  assert(gaps==3 && dropped>=7 && idrs>=5 && malformed>=2);
  H264ReferenceGuard concurrent;
  std::thread input([&]{for(unsigned i=0;i<20000;++i) {
    concurrent.packet({true,uint16_t(i),7,i*3000});concurrent.access_unit(i%30?idr:pred,false,false);
  }});
  std::thread recovery([&]{for(unsigned i=0;i<20000;++i) {
    concurrent.invalidate();uint64_t g,r,d,k,m;concurrent.counts(g,r,d,k,m);
  }});
  input.join();recovery.join();
  std::cout<<"PASS: AVC/AnnexB framing, RTP headers/wrap/duplicate/late/SSRC, silent sequence gaps, damaged IDR rejection and recovery\n";
}
