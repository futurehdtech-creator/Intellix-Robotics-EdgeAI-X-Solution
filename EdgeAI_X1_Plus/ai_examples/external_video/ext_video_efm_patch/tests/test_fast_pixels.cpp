#include "fast_pixels.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace ext;
int main(){
 std::mt19937 rng(73);
 for(int factor:{2,4,3})for(int w:{1,2,7,16,31,1920})for(int h:{1,2,9,32,1080}){
  int sp=w+11,dw=(w+factor-1)/factor+3,dh=(h+factor-1)/factor+2,dp=dw+7;
  std::vector<uint8_t> src(size_t(sp)*h),a(size_t(dp)*dh,0),b=a;for(auto&v:src)v=rng();
  me_down(a.data(),dp,dw,dh,src.data(),sp,w,h,factor);me_down_fast(b.data(),dp,dw,dh,src.data(),sp,w,h,factor);assert(a==b);
 }
 for(auto dims:{std::pair<int,int>{1920,1080},{640,480},{180,320}}){auto lb=Letterbox::make(dims.first,dims.second,416,416);int dp=512,sp=lb.cw*3+13;size_t bytes=3*dp*416+128;
  std::vector<uint8_t> src(size_t(sp)*lb.ch),a(bytes,0),b(bytes,9);for(auto&v:src)v=rng();
  for(int k=0;k<3;k++)for(int y=0;y<416;y++)for(int x=0;x<416;x++){int xx=x-lb.left,yy=y-lb.top;float v=114;if(xx>=0&&yy>=0&&xx<lb.cw&&yy<lb.ch)v=src[size_t(yy)*sp+xx*3+k];a[k*dp*416+y*dp+x]=uint8_t(v);}
  pack_rgb_u8(src.data(),sp,lb,b.data(),dp,bytes);assert(a==b);
 }
 const int w=1920,h=1080,dw=480,dh=272,dp=512;std::vector<uint8_t>src(w*h),dst(dp*dh);for(auto&v:src)v=rng();
 auto bench=[&](bool fast){auto tick=std::chrono::steady_clock::now();for(int i=0;i<80;i++){if(fast)me_down_fast(dst.data(),dp,dw,dh,src.data(),w,w,h,4);else me_down(dst.data(),dp,dw,dh,src.data(),w,w,h,4);}return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-tick).count()/80;};
 double old=bench(false),opt=bench(true);std::cout<<"PASS: ME exact including padded/partial rows; RGB planar input byte-exact; host scalar ME ms baseline="<<old<<" optimized="<<opt<<" speedup="<<old/opt<<" (not board FPS)\n";
}
