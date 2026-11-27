#pragma once
#include "common.hpp"
#include <gst/gst.h>
#include <gst/video/video.h>
namespace ext {
// Explicit SDR color contract: output NV12 is BT.709 limited; model RGB is full
// range. Keep gamma/primaries unchanged. Unlike the SDK's default VPROC matrix
// this respects decoded video range/matrix. CPU conversion/resizing is shared
// by host and target.
struct RGBView {
  const uint8_t *data;
  int pitch;
  int channels = 3;
};
class ColorResize {
  GstVideoInfo si{}, di{};
  GstVideoConverter *converter = nullptr;
  GstBuffer *dest = nullptr, *fallback = nullptr;
  GstVideoFrame output_frame{};
  bool output_mapped = false;
  int channels = 3;

public:
  ~ColorResize() {
    if (output_mapped)
      gst_video_frame_unmap(&output_frame);
    if (dest)
      gst_buffer_unref(dest);
    if (fallback)
      gst_buffer_unref(fallback);
    if (converter)
      gst_video_converter_free(converter);
  }
  void open(int w, int h, int cw, int ch, unsigned threads = 1,
            bool rgbx = false) {
    need(threads == 1, "only single-thread color conversion is validated");
    channels = rgbx ? 4 : 3;
    gst_init(nullptr, nullptr);
    need(gst_video_info_set_format(&si, GST_VIDEO_FORMAT_NV12, w, h),
         "invalid NV12 geometry");
    need(gst_video_colorimetry_from_string(&si.colorimetry, "bt709"),
         "cannot set BT709 colorimetry");
    si.chroma_site = GST_VIDEO_CHROMA_SITE_MPEG2;
    need(gst_video_info_set_format(
             &di, rgbx ? GST_VIDEO_FORMAT_RGBx : GST_VIDEO_FORMAT_RGB, cw, ch),
         "invalid RGB geometry");
    di.colorimetry = si.colorimetry;
    di.colorimetry.range = GST_VIDEO_COLOR_RANGE_0_255;
    di.colorimetry.matrix = GST_VIDEO_COLOR_MATRIX_RGB;
    auto config = gst_structure_new(
        "color-resize", GST_VIDEO_CONVERTER_OPT_THREADS, G_TYPE_UINT, threads,
        GST_VIDEO_CONVERTER_OPT_RESAMPLER_METHOD,
        GST_TYPE_VIDEO_RESAMPLER_METHOD, GST_VIDEO_RESAMPLER_METHOD_LINEAR,
        GST_VIDEO_CONVERTER_OPT_RESAMPLER_TAPS, G_TYPE_UINT, 2,
        GST_VIDEO_CONVERTER_OPT_ASYNC_TASKS, G_TYPE_BOOLEAN, FALSE, nullptr);
    converter = gst_video_converter_new(&si, &di, config);
    need(converter, "cannot create NV12 BT709 to RGB converter");
    dest = gst_buffer_new_allocate(nullptr, di.size, nullptr);
    need(dest, "cannot allocate converted RGB");
    output_mapped =
        gst_video_frame_map(&output_frame, &di, dest, GST_MAP_READWRITE);
    need(output_mapped, "cannot persistently map RGB output");
    fallback = gst_buffer_new_allocate(nullptr, si.size, nullptr);
    need(fallback, "cannot allocate padded source");
  }
  RGBView run_view(const Frame &f) {
    need(f.w == int(si.width) && f.h == int(si.height) &&
             f.nv12.size() == size_t(f.w) * f.h * 3 / 2,
         "color conversion frame mismatch");
    bool direct = si.stride[0] == f.w && si.stride[1] == f.w &&
                  si.offset[1] == size_t(f.w) * f.h && si.size == f.nv12.size();
    GstBuffer *src =
        direct
            ? gst_buffer_new_wrapped_full(GST_MEMORY_FLAG_READONLY,
                                          const_cast<uint8_t *>(f.nv12.data()),
                                          f.nv12.size(), 0, f.nv12.size(),
                                          nullptr, nullptr)
            : fallback;
    need(src, "cannot wrap NV12 source");
    GstVideoFrame input{};
    if (!gst_video_frame_map(&input, &si, src,
                             direct ? GST_MAP_READ : GST_MAP_READWRITE)) {
      if (direct)
        gst_buffer_unref(src);
      throw std::runtime_error("cannot map color source");
    }
    if (!direct)
      for (int p = 0; p < 2; p++) {
        auto d = static_cast<uint8_t *>(GST_VIDEO_FRAME_PLANE_DATA(&input, p));
        int stride = GST_VIDEO_FRAME_PLANE_STRIDE(&input, p);
        for (int y = 0; y < (p ? f.h / 2 : f.h); y++)
          memcpy(d + size_t(y) * stride,
                 f.nv12.data() + (p ? size_t(f.w) * f.h : 0) + size_t(y) * f.w,
                 f.w);
      }
    gst_video_converter_frame(converter, &input, &output_frame);
    gst_video_frame_unmap(&input);
    if (direct)
      gst_buffer_unref(src);
    return {static_cast<const uint8_t *>(
                GST_VIDEO_FRAME_PLANE_DATA(&output_frame, 0)),
            GST_VIDEO_FRAME_PLANE_STRIDE(&output_frame, 0), channels};
  }
  // Compatibility/test API. Production consumes the view without RGB copying.
  std::vector<uint8_t> run(const Frame &f) {
    auto v = run_view(f);
    std::vector<uint8_t> rgb(size_t(di.width) * di.height * 3);
    for (int y = 0; y < di.height; y++)
      for (int x = 0; x < di.width; x++)
        memcpy(rgb.data() + size_t(y) * di.width * 3 + x * 3,
               v.data + size_t(y) * v.pitch + x * v.channels, 3);
    return rgb;
  }
};
} // namespace ext
