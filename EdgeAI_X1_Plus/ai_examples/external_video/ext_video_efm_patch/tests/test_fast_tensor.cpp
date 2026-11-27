#include "fast_tensor.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
static float reference(uint16_t b) {
  int e=(b>>10)&31,m=b&1023;
  float value=e==0?std::ldexp(float(m),-24):e==31?(m?NAN:INFINITY):std::ldexp(1.f+m/1024.f,e-15);
  return b&32768?-value:value;
}
int main() {
  std::vector<uint16_t> source(65536);
  std::vector<float> result(source.size());
  for(size_t i=0;i<source.size();++i)source[i]=i;
  ext::unpack_half_row(reinterpret_cast<const uint8_t*>(source.data()),result.data(),source.size());
  for(size_t i=0;i<source.size();++i) {
    float expected=reference(source[i]),actual=result[i];
    if(std::isnan(expected))assert(std::isnan(actual));
    else {assert(actual==expected);if(expected==0)assert(std::signbit(actual)==std::signbit(expected));}
  }
  for(size_t n=1;n<31;++n) {
    std::vector<float> short_result(n+1,-100);
    ext::unpack_half_row(reinterpret_cast<const uint8_t*>(source.data())+2,short_result.data(),n);
    for(size_t i=0;i<n;++i)assert(short_result[i]==reference(source[i+1]));
    assert(short_result[n]==-100);
  }
  // Covers detector, pose, face, segmentation prototype and depth-style widths,
  // including non-vector tails, deliberately padded rows, and both dtypes.
  for (size_t cols : {size_t(5),size_t(57),size_t(84),size_t(104),size_t(224)})
    for (int bytes : {2,4}) {
      const size_t rows=37,pitch=cols*bytes+18;
      std::vector<uint8_t> padded(rows*pitch+3,0xcd);
      std::vector<float> result(rows*cols+1,-100);
      for (size_t r=0;r<rows;++r)
        for (size_t c=0;c<cols;++c) {
          uint16_t bits=uint16_t((r*cols+c)*17);
          if (bytes==2)std::memcpy(padded.data()+1+r*pitch+c*2,&bits,2);
          else {
            float value=reference(bits);
            std::memcpy(padded.data()+1+r*pitch+c*4,&value,4);
          }
        }
      auto before=padded;
      ext::unpack_float_rows(padded.data()+1,result.data(),rows,cols,pitch,bytes);
      for(size_t i=0;i<rows*cols;++i) {
        float expected=reference(uint16_t(i*17)),actual=result[i];
        if(std::isnan(expected))assert(std::isnan(actual));
        else {assert(actual==expected);if(!expected)assert(std::signbit(actual)==std::signbit(expected));}
      }
      assert(padded==before && result.back()==-100);
    }
  std::cout<<"PASS: all 65536 FP16 encodings, signed zero, tails and unaligned rows\n";
}
