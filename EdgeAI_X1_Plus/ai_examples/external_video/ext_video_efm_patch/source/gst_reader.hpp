#pragma once
#include "common.hpp"
#include "perf.hpp"
#include "software_decoder.hpp"
#include "rtsp_input.hpp"
#include <atomic>
#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>
namespace ext {
class Reader {
  GstElement *pipeline = nullptr, *sink = nullptr;
  GstBus *bus = nullptr;
  int w, h;
  uint64_t seq = 0;
  uint64_t last_raw_pts = 0;
  bool have_raw_pts = false;
  bool live, reported = false, row_copy = true;
  const std::atomic<bool> *cancel = nullptr, *external_cancel = nullptr;
  RtspInputPolicy rtsp;
  static void setup(GstElement *, GstElement *src, gpointer data) {
    static_cast<Reader *>(data)->rtsp.source(src);
  }
  static void element_added(GstBin *, GstBin *, GstElement *element, gpointer data) {
    auto self=static_cast<Reader *>(data);
    if(self->live) self->rtsp.element(element);
  }
  static void raw_overrun(GstElement *, gpointer data) {
    ++static_cast<Reader *>(data)->rtsp.raw_queue_overruns;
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

  void verify_software_decoder() {
    GstIterator *it = gst_bin_iterate_recurse(GST_BIN(pipeline));
    GValue v = G_VALUE_INIT;
    bool done = false, video = false, bad = false;
    while (!done) {
      switch (gst_iterator_next(it, &v)) {
      case GST_ITERATOR_OK: {
        auto e = GST_ELEMENT(g_value_get_object(&v));
        auto f = gst_element_get_factory(e);
        auto k =
            f ? gst_element_factory_get_metadata(f, GST_ELEMENT_METADATA_KLASS)
              : nullptr;
        if (k && strstr(k, "Decoder") && !GST_IS_BIN(e)) {
          auto p = gst_element_get_static_pad(e, "src");
          auto c = p ? gst_pad_get_current_caps(p) : nullptr;
          if (c && g_str_has_prefix(
                       gst_structure_get_name(gst_caps_get_structure(c, 0)),
                       "video/x-raw")) {
            const char *n = gst_plugin_feature_get_name(GST_PLUGIN_FEATURE(f));
            video = true;
            bad |= !software_decoder_allowed(n);
            auto txt = gst_caps_to_string(c);
            std::cout << "GST_DECODER factory=" << n << " src_caps=" << txt
                      << std::endl;
            g_free(txt);
          }
          if (c)
            gst_caps_unref(c);
          if (p)
            gst_object_unref(p);
        }
        g_value_reset(&v);
        break;
      }
      case GST_ITERATOR_RESYNC:
        gst_iterator_resync(it);
        break;
      default:
        done = true;
        break;
      }
    }
    if (G_VALUE_TYPE(&v))
      g_value_unset(&v);
    gst_iterator_free(it);
    need(video && !bad,
         "Actual video decoder is not in the validated CPU factory allowlist");
  }

  void describe(GstCaps *caps, const GstVideoInfo &info) {
    verify_software_decoder();
    gchar *text = gst_caps_to_string(caps);
    std::cout << "GST_SAMPLE caps=" << (text ? text : "unknown")
              << " y_stride=" << info.stride[0]
              << " uv_stride=" << info.stride[1] << std::endl;
    g_free(text);
    // Describe instantiated decoder elements with their currently negotiated
    // src caps. A factory name alone is not proof of hardware acceleration.
    GstIterator *it = gst_bin_iterate_recurse(GST_BIN(pipeline));
    GValue value = G_VALUE_INIT;
    bool done = false;
    while (!done) {
      switch (gst_iterator_next(it, &value)) {
      case GST_ITERATOR_OK: {
        auto element = GST_ELEMENT(g_value_get_object(&value));
        auto factory = gst_element_get_factory(element);
        auto klass = factory ? gst_element_factory_get_metadata(
                                   factory, GST_ELEMENT_METADATA_KLASS)
                             : nullptr;
        if (live && factory && (strstr(gst_plugin_feature_get_name(GST_PLUGIN_FEATURE(factory)),"rtph264depay") || strstr(gst_plugin_feature_get_name(GST_PLUGIN_FEATURE(factory)),"rtph265depay"))) {
          auto pad=gst_element_get_static_pad(element,"src");
          auto caps=pad?gst_pad_get_current_caps(pad):nullptr;
          auto text=caps?gst_caps_to_string(caps):nullptr;
          std::cout<<"RTSP_DEPAY factory="<<gst_plugin_feature_get_name(GST_PLUGIN_FEATURE(factory))
                   <<" src_caps="<<(text?text:"not-negotiated")<<std::endl;
          g_free(text);if(caps)gst_caps_unref(caps);if(pad)gst_object_unref(pad);
        }
        if (klass && strstr(klass, "Decoder")) {
          GstPad *src = gst_element_get_static_pad(element, "src");
          GstCaps *current = src ? gst_pad_get_current_caps(src) : nullptr;
          gchar *desc = current ? gst_caps_to_string(current) : nullptr;
          std::cout << "GST_DECODER factory="
                    << gst_plugin_feature_get_name(GST_PLUGIN_FEATURE(factory))
                    << " name=" << GST_ELEMENT_NAME(element)
                    << " src_caps=" << (desc ? desc : "not-negotiated")
                    << std::endl;
          g_free(desc);
          if (current)
            gst_caps_unref(current);
          if (src)
            gst_object_unref(src);
        }
        g_value_reset(&value);
        break;
      }
      case GST_ITERATOR_RESYNC:
        gst_iterator_resync(it);
        break;
      default:
        done = true;
        break;
      }
    }
    if (G_VALUE_TYPE(&value))
      g_value_unset(&value);
    gst_iterator_free(it);
  }

public:
  Reader(const std::string &uri, int width, int height, bool is_live,
         const std::atomic<bool> *stop_flag = nullptr, bool use_row_copy = true,
         const std::atomic<bool> *external_stop = nullptr,
         unsigned rtsp_latency_ms = 500)
      : w(width), h(height), live(is_live), row_copy(use_row_copy),
        cancel(stop_flag), external_cancel(external_stop) {
    rtsp.latency_ms=rtsp_latency_ms;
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
    GstElement *raw_queue=nullptr;
    if (live) {
      raw_queue=gst_element_factory_make("queue", "decoded_raw_queue");
      need(raw_queue, "GStreamer queue plugin is required for decoded-frame isolation");
      g_object_set(raw_queue, "max-size-buffers", 2U, "max-size-bytes", 0U,
                   "max-size-time", guint64(0), "leaky", 2, nullptr);
      gst_bin_add(GST_BIN(pipeline),raw_queue);
      need(gst_element_link(raw_queue,conv), "cannot link decoded raw queue");
      g_signal_connect(raw_queue,"overrun",G_CALLBACK(raw_overrun),this);
    }
    // Observe depayloaders/decoders before they begin processing, including
    // elements dynamically created inside uridecodebin/decodebin/rtspsrc.
    g_signal_connect(pipeline,"deep-element-added",G_CALLBACK(element_added),this);
    need(gst_element_link_many(conv, scale, capsf, sink, nullptr),
         "cannot link NV12 reader");
    g_signal_connect(dec, "autoplug-select", G_CALLBACK(select_software_decoder), nullptr);
    std::cout << "DECODE_PATH requested=software policy=cpu-whitelist hardware_decode=disabled" << std::endl;
    g_signal_connect(dec, "source-setup", G_CALLBACK(setup), this);
    g_signal_connect(dec, "pad-added", G_CALLBACK(pad), raw_queue ? raw_queue : conv);
    bus = gst_element_get_bus(pipeline);
    need(gst_element_set_state(pipeline, GST_STATE_PLAYING) !=
             GST_STATE_CHANGE_FAILURE,
         "decoder cannot start");
  }
  ~Reader() {
    if (pipeline)
      gst_element_set_state(pipeline, GST_STATE_NULL);
    if (live)
      rtsp.print();
    if (bus)
      gst_object_unref(bus);
    if (pipeline)
      gst_object_unref(pipeline);
  }
  bool next(Frame &f, Timings *timings = nullptr) {
    const auto entry = PerfClock::now();
    const auto cpu = perf_cpu_now_ms();
    while (perf_ms(entry) < 30000.0) {
      if ((cancel && cancel->load()) ||
          (external_cancel && external_cancel->load()))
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
      const auto acquired = PerfClock::now();
      if (timings)
        (*timings)["decode_pull_wait_ms"] = perf_ms(entry);
      try {
        GstBuffer *b = gst_sample_get_buffer(s);
        const GstSegment *segment = gst_sample_get_segment(s);
        need(b && segment && segment->format == GST_FORMAT_TIME,
             "missing decoded buffer/time segment");
        if (live && GST_BUFFER_FLAG_IS_SET(b, GST_BUFFER_FLAG_CORRUPTED)) {
          ++rtsp.corrupt_raw_dropped;
          gst_sample_unref(s);
          continue;
        }
        need(GST_BUFFER_PTS_IS_VALID(b),
             "decoded frame has no PTS; timestamp synthesis is not enabled");
        auto pts = gst_segment_to_running_time(segment, GST_FORMAT_TIME,
                                               GST_BUFFER_PTS(b));
        need(pts != GST_CLOCK_TIME_NONE, "invalid decoded running time");
        // After a TCP delivery stall the RTP clock can clamp two decoded
        // samples to the same running time. Discard only that raw sample;
        // never invent timestamps or feed a nonmonotonic EFM/statistics clock.
        if (live && have_raw_pts && pts <= last_raw_pts) {
          ++rtsp.nonincreasing_raw_pts_dropped;
          gst_sample_unref(s);
          continue;
        }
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
        if (!reported) {
          const auto report_tick = PerfClock::now();
          describe(gst_sample_get_caps(s), info);
          if (timings)
            (*timings)["decode_info_ms"] = perf_ms(report_tick);
          reported = true;
        }
        const auto map_tick = PerfClock::now();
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
        const auto copy_tick = PerfClock::now();
        for (int plane = 0; plane < 2; plane++) {
          auto ptr =
              static_cast<uint8_t *>(GST_VIDEO_FRAME_PLANE_DATA(&v, plane));
          int stride = GST_VIDEO_FRAME_PLANE_STRIDE(&v, plane),
              rows = plane ? h / 2 : h;
          if (stride < w) {
            gst_video_frame_unmap(&v);
            throw std::runtime_error("unsupported negative/short NV12 stride");
          }
          auto dst = f.nv12.data() + (plane ? size_t(w) * h : 0);
          if (stride == w && !row_copy)
            std::memcpy(dst, ptr, size_t(w) * rows);
          else
            for (int j = 0; j < rows; j++)
              std::memcpy(dst + size_t(j) * w, ptr + size_t(j) * stride, w);
        }
        if (timings)
          (*timings)["decode_nv12_copy_ms"] = perf_ms(copy_tick);
        gst_video_frame_unmap(&v);
        gst_sample_unref(s);
        last_raw_pts=pts;
        have_raw_pts=true;
        if (timings) {
          (*timings)["decode_map_copy_ms"] = perf_ms(map_tick);
          (*timings)["decode_sample_handle_ms"] = perf_ms(acquired);
          perf_record_cpu(*timings, "decode_cpu_ms", cpu);
        }
        if (live && seq % 300 == 0) rtsp.print();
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
