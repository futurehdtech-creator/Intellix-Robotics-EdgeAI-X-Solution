#include "h264_buffer.hpp"
#include <cassert>
#include <random>
#include <vector>
#include <iostream>
static GstBuffer *fragmented(const std::vector<uint8_t> &bytes,size_t split) {
 auto b=gst_buffer_new();
 for(size_t at=0;at<bytes.size();) {
   size_t n=std::min(split,bytes.size()-at);auto m=gst_allocator_alloc(nullptr,n,nullptr);
   GstMapInfo map{};assert(gst_memory_map(m,&map,GST_MAP_WRITE));memcpy(map.data,bytes.data()+at,n);gst_memory_unmap(m,&map);
   gst_buffer_append_memory(b,m);at+=n;
 }
 return b;
}
int main() {
 gst_init(nullptr,nullptr);std::mt19937 rng(190725);
 for(unsigned i=0;i<5000;++i) {
   std::vector<uint8_t> v(rng()%192);for(auto &x:v)x=rng();
   if(v.size()>=12 && i%2)v[0]=(v[0]&63)|128;
   auto b=fragmented(v,17);auto n=gst_buffer_n_memory(b);
   auto a=ext::inspect_rtp(v.data(),v.size()),c=ext::inspect_rtp_buffer(b);
   assert(a.valid==c.valid);if(a.valid)assert(a.seq==c.seq && a.ssrc==c.ssrc && a.timestamp==c.timestamp);
   assert(gst_buffer_n_memory(b)==n);gst_buffer_unref(b);
 }
 for(unsigned length:{1,2,3,4})for(unsigned i=0;i<3000;++i) {
   std::vector<uint8_t> v;
   for(unsigned k=0;k<1+rng()%4;++k) {
     unsigned len=2+rng()%120;
     for(unsigned j=0;j<length;++j)v.push_back(uint8_t(len>>(8*(length-j-1))));
     v.push_back(k%2?0x41:0x65);for(unsigned j=1;j<len;++j)v.push_back(uint8_t(rng()));
   }
   if(i%3==0)v.resize(rng()%v.size());
   auto b=fragmented(v,31);auto n=gst_buffer_n_memory(b);
   auto a=ext::inspect_h264(v.data(),v.size(),length),c=ext::inspect_h264_buffer(b,length);
   assert(a.valid==c.valid && a.vcl==c.vcl && a.idr==c.idr);
   assert(gst_buffer_n_memory(b)==n);gst_buffer_unref(b);
 }
 // A large split AVC payload must remain split, not be merged/copied by inspection.
 std::vector<uint8_t> large(512*1024,0x88);unsigned len=large.size()-4;
 for(unsigned j=0;j<4;++j)large[j]=uint8_t(len>>(8*(3-j)));
 large[4]=0x65;
 auto b=fragmented(large,65536);auto n=gst_buffer_n_memory(b);
 assert(ext::inspect_h264_buffer(b,4).valid && gst_buffer_n_memory(b)==n && n==8);gst_buffer_unref(b);
 // Parameter-set and first-VCL heads are extracted without merging memories,
 // and the reference reader sees the real x264 frame_num sequence.
 {
  const uint8_t sps[]={0x67,0x64,0x00,0x1e,0xac,0xd9,0x40,0xa0,0x2f,0xf9,0x70,0x16,
                       0xa0,0x20,0x20,0x28,0x00,0x00,0x03,0x00,0x08,0x00,0x00,0x03,
                       0x01,0xe0,0x78,0xb1,0x6c,0xb0};
  const uint8_t pps[]={0x68,0xef,0x8f,0xcb};
  const uint8_t slice[]={0x41,0xe3}; // first_mb0,slice_type0,pps0,frame_num1
  std::vector<uint8_t> au;
  auto add=[&](const uint8_t *p,size_t m){for(unsigned j=0;j<4;++j)au.push_back(uint8_t(m>>(8*(3-j))));au.insert(au.end(),p,p+m);};
  add(sps,sizeof(sps));add(pps,sizeof(pps));add(slice,sizeof(slice));
  ext::H264ParamSets params;ext::SliceRefInfo ref;
  auto ab=fragmented(au,7);auto before=gst_buffer_n_memory(ab);
  auto u=ext::inspect_h264_buffer(ab,4,params,ref);
  assert(u.valid && u.vcl && !u.idr);
  assert(ref.parsed && ref.reference && ref.first_slice && ref.progressive);
  assert(ref.frame_num==1 && ref.gaps_allowed==false);
  assert(gst_buffer_n_memory(ab)==before);
  gst_buffer_unref(ab);
  // An AU without SPS/PPS but with earlier parameters cached still parses.
  std::vector<uint8_t> bare;
  for(unsigned j=0;j<4;++j)bare.push_back(uint8_t(sizeof(slice)>>(8*(3-j))));
  bare.insert(bare.end(),slice,slice+sizeof(slice));
  auto bb=fragmented(bare,3);ext::SliceRefInfo ref2;
  auto u2=ext::inspect_h264_buffer(bb,4,params,ref2);
  assert(u2.valid && ref2.parsed && ref2.frame_num==1);
  gst_buffer_unref(bb);
 }
 std::cout<<"PASS:17000 contiguous/fragmented RTP and AVC parity cases;512KiB split payload is not merged;SPS/PPS/frame_num AU heads extracted from split memories\n";
}
