#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace ext {
// IEEE binary16 -> binary32, including subnormals. Avoid per-value ldexp in
// the 3549x84 output; retain the hw1 CPU optimization on a source rebuild.
inline float half_float_fast(uint16_t bits) {
  uint32_t sign=uint32_t(bits&0x8000)<<16;
  uint32_t exponent=(bits>>10)&31, mantissa=bits&1023, output;
  if(!exponent) {
    if(!mantissa)output=sign;
    else {
      int e=-14;
      while(!(mantissa&1024)){mantissa<<=1;--e;}
      output=sign|(uint32_t(e+127)<<23)|((mantissa&1023)<<13);
    }
  }else if(exponent==31)output=sign|0x7f800000|(mantissa<<13);
  else output=sign|((exponent+112)<<23)|(mantissa<<13);
  float value;std::memcpy(&value,&output,sizeof(value));return value;
}
inline void unpack_half_row(const uint8_t *source,float *destination,size_t count) {
  size_t column=0;
#if defined(__aarch64__)
  for(;column+8<=count;column+=8) {
    auto h=vld1q_u16(reinterpret_cast<const uint16_t*>(source+column*2));
    vst1q_f32(destination+column,vcvt_f32_f16(vreinterpret_f16_u16(vget_low_u16(h))));
    vst1q_f32(destination+column+4,vcvt_f32_f16(vreinterpret_f16_u16(vget_high_u16(h))));
  }
#endif
  for(;column<count;++column) {
    uint16_t value;std::memcpy(&value,source+column*2,2);
    destination[column]=half_float_fast(value);
  }
}
// The caller validates the SDK tensor size, pitch and floating-point dtype.
// Keep row pitch out of the compact destination for every task adapter.
inline void unpack_float_rows(const uint8_t *source, float *destination,
                              size_t rows, size_t cols, size_t pitch, int bytes) {
  for (size_t row=0;row<rows;++row) {
    if (bytes==4)
      std::memcpy(destination+row*cols,source+row*pitch,cols*sizeof(float));
    else
      unpack_half_row(source+row*pitch,destination+row*cols,cols);
  }
}
} // namespace ext
