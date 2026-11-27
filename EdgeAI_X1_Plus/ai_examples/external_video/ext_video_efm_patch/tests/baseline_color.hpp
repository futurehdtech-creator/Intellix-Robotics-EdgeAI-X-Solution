#pragma once
#include "common.hpp"
#include <gst/gst.h>
#include <gst/video/video.h>
namespace baseline {
using ext::Frame;using ext::need;
// Explicit SDR color contract: output NV12 is BT.709 limited; model RGB is full
// range. Keep gamma/primaries unchanged. Unlike the SDK's default VPROC matrix
// this respects decoded video range/matrix. CPU conversion/resizing is shared
// by host and target.
class ColorResize {
  GstVideoInfo si{}, di{};
  GstVideoConverter *converter = nullptr;
  GstBuffer *dest = nullptr;

public:
  ~ColorResize() {
    if (dest)
      gst_buffer_unref(dest);
    if (converter)
      gst_video_converter_free(converter);
  }
  void open(int w, int h, int cw, int ch) {
    gst_init(nullptr, nullptr);
    need(gst_video_info_set_format(&si, GST_VIDEO_FORMAT_NV12, w, h),
         "invalid NV12 geometry");
    need(gst_video_colorimetry_from_string(&si.colorimetry, "bt709"),
         "cannot set BT709 colorimetry");
    si.chroma_site = GST_VIDEO_CHROMA_SITE_MPEG2;
    need(gst_video_info_set_format(&di, GST_VIDEO_FORMAT_RGB, cw, ch),
         "invalid RGB geometry");
    di.colorimetry = si.colorimetry;
    di.colorimetry.range = GST_VIDEO_COLOR_RANGE_0_255;
    di.colorimetry.matrix = GST_VIDEO_COLOR_MATRIX_RGB;
    auto config = gst_structure_new(
        "color-resize", GST_VIDEO_CONVERTER_OPT_RESAMPLER_METHOD,
        GST_TYPE_VIDEO_RESAMPLER_METHOD, GST_VIDEO_RESAMPLER_METHOD_LINEAR,
        GST_VIDEO_CONVERTER_OPT_RESAMPLER_TAPS, G_TYPE_UINT, 2,
        GST_VIDEO_CONVERTER_OPT_ASYNC_TASKS, G_TYPE_BOOLEAN, FALSE, nullptr);
    converter = gst_video_converter_new(&si, &di, config);
    need(converter, "cannot create NV12 BT709 to RGB converter");
    dest = gst_buffer_new_allocate(nullptr, di.size, nullptr);
    need(dest, "cannot allocate converted RGB");
  }
  std::vector<uint8_t> run(const Frame &f) {
    need(f.w == int(si.width) && f.h == int(si.height) &&
             f.nv12.size() == size_t(f.w) * f.h * 3 / 2,
         "color conversion frame mismatch");
    // GstVideoInfo may align plane stride/offset. Copy to that declared layout.
    GstBuffer *src = gst_buffer_new_allocate(nullptr, si.size, nullptr);
    need(src, "cannot allocate converter source");
    GstVideoFrame sv{}, dv{};
    if (!gst_video_frame_map(&sv, &si, src, GST_MAP_READWRITE)) {
      gst_buffer_unref(src);
      throw std::runtime_error("cannot map converter source");
    }
    for (int p = 0; p < 2; p++) {
      auto ptr = static_cast<uint8_t *>(GST_VIDEO_FRAME_PLANE_DATA(&sv, p));
      int pitch = GST_VIDEO_FRAME_PLANE_STRIDE(&sv, p),
          rows = p ? f.h / 2 : f.h;
      for (int y = 0; y < rows; y++)
        memcpy(ptr + size_t(y) * pitch,
               f.nv12.data() + (p ? size_t(f.w) * f.h : 0) + size_t(y) * f.w,
               f.w);
    }
    if (!gst_video_frame_map(&dv, &di, dest, GST_MAP_WRITE)) {
      gst_video_frame_unmap(&sv);
      gst_buffer_unref(src);
      throw std::runtime_error("cannot map converter destination");
    }
    gst_video_converter_frame(converter, &sv, &dv);
    std::vector<uint8_t> rgb(size_t(di.width) * di.height * 3);
    auto ptr = static_cast<uint8_t *>(GST_VIDEO_FRAME_PLANE_DATA(&dv, 0));
    int pitch = GST_VIDEO_FRAME_PLANE_STRIDE(&dv, 0);
    for (int y = 0; y < di.height; y++)
      memcpy(rgb.data() + size_t(y) * di.width * 3, ptr + size_t(y) * pitch,
             di.width * 3);
    gst_video_frame_unmap(&dv);
    gst_video_frame_unmap(&sv);
    gst_buffer_unref(src);
    return rgb;
  }
};
} // namespace ext
