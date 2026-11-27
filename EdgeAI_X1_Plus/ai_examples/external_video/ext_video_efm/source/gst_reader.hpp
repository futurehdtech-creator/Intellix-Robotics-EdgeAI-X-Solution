#pragma once
#include "common.hpp"
#include <csignal>
#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>
namespace ext {
class Reader {
  GstElement *pipeline = nullptr, *sink = nullptr;
  GstBus *bus = nullptr;
  int w, h;
  uint64_t seq = 0;
  bool live;
  const volatile std::sig_atomic_t *cancel = nullptr;
  static void setup(GstElement *, GstElement *src, gpointer) {
    auto cls = G_OBJECT_GET_CLASS(src);
    if (g_object_class_find_property(cls, "latency"))
      g_object_set(src, "latency", 200, nullptr);
    if (g_object_class_find_property(cls, "drop-on-latency"))
      g_object_set(src, "drop-on-latency", TRUE, nullptr);
    if (g_object_class_find_property(cls, "protocols"))
      g_object_set(src, "protocols", 4, nullptr); // RTSP TCP
  }
  static void pad(GstElement *, GstPad *p, gpointer target) {
    GstCaps *c = gst_pad_get_current_caps(p);
    if (!c)
      return;
    bool video = g_str_has_prefix(
        gst_structure_get_name(gst_caps_get_structure(c, 0)), "video/x-raw");
    gst_caps_unref(c);
    if (!video)
      return;
    GstPad *s =
        gst_element_get_static_pad(static_cast<GstElement *>(target), "sink");
    if (!gst_pad_is_linked(s))
      gst_pad_link(p, s);
    gst_object_unref(s);
  }

public:
  Reader(const std::string &uri, int width, int height, bool is_live,
         const volatile std::sig_atomic_t *stop_flag = nullptr)
      : w(width), h(height), live(is_live), cancel(stop_flag) {
    gst_init(nullptr, nullptr);
    pipeline = gst_pipeline_new("external-same-frame");
    auto dec = gst_element_factory_make("uridecodebin", "decode"),
         conv = gst_element_factory_make("videoconvert", "convert"),
         scale = gst_element_factory_make("videoscale", "scale"),
         capsf = gst_element_factory_make("capsfilter", "caps");
    sink = gst_element_factory_make("appsink", "frames");
    need(pipeline && dec && conv && scale && capsf && sink,
         "GStreamer missing required decode/base/app plugins");
    GstCaps *c = gst_caps_new_simple(
        "video/x-raw", "format", G_TYPE_STRING, "NV12", "width", G_TYPE_INT, w,
        "height", G_TYPE_INT, h, "colorimetry", G_TYPE_STRING, "bt709",
        "chroma-site", G_TYPE_STRING, "mpeg2", "interlace-mode", G_TYPE_STRING,
        "progressive", "pixel-aspect-ratio", GST_TYPE_FRACTION, 1, 1, nullptr);
    g_object_set(capsf, "caps", c, nullptr);
    gst_caps_unref(c);
    g_object_set(scale, "add-borders", TRUE, nullptr);
    g_object_set(dec, "uri", uri.c_str(), nullptr);
    g_object_set(sink, "sync", FALSE, "max-buffers", 2, "drop",
                 live ? TRUE : FALSE, "wait-on-eos", FALSE, nullptr);
    gst_bin_add_many(GST_BIN(pipeline), dec, conv, scale, capsf, sink, nullptr);
    need(gst_element_link_many(conv, scale, capsf, sink, nullptr),
         "cannot link NV12 reader");
    g_signal_connect(dec, "source-setup", G_CALLBACK(setup), nullptr);
    g_signal_connect(dec, "pad-added", G_CALLBACK(pad), conv);
    bus = gst_element_get_bus(pipeline);
    need(gst_element_set_state(pipeline, GST_STATE_PLAYING) !=
             GST_STATE_CHANGE_FAILURE,
         "decoder cannot start");
  }
  ~Reader() {
    if (pipeline)
      gst_element_set_state(pipeline, GST_STATE_NULL);
    if (bus)
      gst_object_unref(bus);
    if (pipeline)
      gst_object_unref(pipeline);
  }
  bool next(Frame &f) {
    for (int wait = 0; wait < 300; wait++) {
      if (cancel && *cancel)
        return false;
      if (auto msg = gst_bus_pop_filtered(bus, GST_MESSAGE_ERROR)) {
        GError *e = nullptr;
        gchar *d = nullptr;
        gst_message_parse_error(msg, &e, &d);
        std::string text = e ? e->message : "decode error";
        if (e)
          g_error_free(e);
        g_free(d);
        gst_message_unref(msg);
        throw std::runtime_error(text);
      }
      GstSample *s =
          gst_app_sink_try_pull_sample(GST_APP_SINK(sink), GST_SECOND / 10);
      if (!s) {
        if (gst_app_sink_is_eos(GST_APP_SINK(sink)))
          return false;
        continue;
      }
      try {
        GstBuffer *b = gst_sample_get_buffer(s);
        const GstSegment *segment = gst_sample_get_segment(s);
        need(b && segment && segment->format == GST_FORMAT_TIME,
             "missing decoded buffer/time segment");
        need(GST_BUFFER_PTS_IS_VALID(b),
             "decoded frame has no PTS; timestamp synthesis is not enabled");
        auto pts = gst_segment_to_running_time(segment, GST_FORMAT_TIME,
                                               GST_BUFFER_PTS(b));
        need(pts != GST_CLOCK_TIME_NONE, "invalid decoded running time");
        GstVideoInfo info;
        need(gst_video_info_from_caps(&info, gst_sample_get_caps(s)),
             "invalid decoded video caps");
        need(int(GST_VIDEO_INFO_WIDTH(&info)) == w &&
                 int(GST_VIDEO_INFO_HEIGHT(&info)) == h &&
                 GST_VIDEO_INFO_FORMAT(&info) == GST_VIDEO_FORMAT_NV12,
             "decoded NV12 contract mismatch");
        need(info.colorimetry.range == GST_VIDEO_COLOR_RANGE_16_235 &&
                 info.colorimetry.matrix == GST_VIDEO_COLOR_MATRIX_BT709,
             "decoded colorimetry must be BT709 limited");
        need(info.chroma_site == GST_VIDEO_CHROMA_SITE_MPEG2 &&
                 info.interlace_mode == GST_VIDEO_INTERLACE_MODE_PROGRESSIVE,
             "expected MPEG2 chroma siting and progressive NV12");
        GstVideoFrame v;
        need(gst_video_frame_map(&v, &info, b, GST_MAP_READ),
             "cannot map decoded frame");
        f.w = w;
        f.h = h;
        f.seq = seq++;
        f.pts_ns = pts;
        f.duration_ns =
            GST_BUFFER_DURATION_IS_VALID(b) ? GST_BUFFER_DURATION(b) : 0;
        f.nv12.resize(size_t(w) * h * 3 / 2);
        for (int plane = 0; plane < 2; plane++) {
          auto ptr =
              static_cast<uint8_t *>(GST_VIDEO_FRAME_PLANE_DATA(&v, plane));
          int stride = GST_VIDEO_FRAME_PLANE_STRIDE(&v, plane),
              rows = plane ? h / 2 : h;
          if (stride < w) {
            gst_video_frame_unmap(&v);
            throw std::runtime_error("unsupported negative/short NV12 stride");
          }
          for (int j = 0; j < rows; j++)
            std::memcpy(f.nv12.data() + (plane ? size_t(w) * h : 0) +
                            size_t(j) * w,
                        ptr + size_t(j) * stride, w);
        }
        gst_video_frame_unmap(&v);
        gst_sample_unref(s);
        return true;
      } catch (...) {
        gst_sample_unref(s);
        throw;
      }
    }
    throw std::runtime_error("decoder timeout: no frames for 30 seconds");
  }
};
} // namespace ext
