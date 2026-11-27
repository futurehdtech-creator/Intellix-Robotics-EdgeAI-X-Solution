#pragma once
#include "h264_buffer.hpp"
#include <atomic>
#include <memory>
#include <vector>
#include <gst/gst.h>
#include <iostream>
#include <mutex>
#include <cstring>
namespace ext {
// RTP packets are still compressed reference data. Never use the jitterbuffer
// as the application's low-latency frame-drop queue. Only decoded raw frames
// may be discarded under inference/output backpressure.
struct RtspInputPolicy {
  unsigned latency_ms = 500;
  std::atomic<uint64_t> packet_loss_events{0}, corrupt_raw_dropped{0},
      raw_queue_overruns{0}, nonincreasing_raw_pts_dropped{0};
  std::mutex log_mutex, tracks_mutex;
  struct Track {
    RtspInputPolicy *owner;
    H264ReferenceGuard guard;
    H264ParamSets params; // only the depay streaming thread touches this
    bool caps_ok=false;
    unsigned length_size=0;
    explicit Track(RtspInputPolicy *p):owner(p){}
  };
  // Pads are destroyed with the pipeline before these callback contexts expire.
  std::vector<std::unique_ptr<Track>> tracks;
  void invalidate_tracks() {
    std::lock_guard<std::mutex> lock(tracks_mutex);
    for(auto &track:tracks)track->guard.invalidate();
  }
  static GstPadProbeReturn rtp_probe(GstPad *pad,GstPadProbeInfo *info,gpointer data) {
    auto track=static_cast<Track *>(data);
    // This guard needs packet/AU ordering. A batched list could emit several
    // AUs after all packet probes; refuse rather than silently bypass checks.
    if(info->type & GST_PAD_PROBE_TYPE_BUFFER_LIST) {
      track->guard.invalidate();
      auto element=pad?gst_pad_get_parent_element(pad):nullptr;
      if(element) {
        GST_ELEMENT_ERROR(element,STREAM,FORMAT,
          ("H264 RTP buffer-list input is not supported by the reference guard"),
          ("Expected individual RTP buffers after the jitterbuffer"));
        gst_object_unref(element);
      }
      return GST_PAD_PROBE_DROP;
    }
    if(info->type & GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM) {
      auto event=GST_PAD_PROBE_INFO_EVENT(info);
      auto s=event?gst_event_get_structure(event):nullptr;
      if(s && gst_structure_has_name(s,"GstRTPPacketLost")) {
        ++track->owner->packet_loss_events;track->guard.invalidate();
      }
      return GST_PAD_PROBE_OK;
    }
    auto buffer=GST_PAD_PROBE_INFO_BUFFER(info);
    bool accept=track->guard.packet(inspect_rtp_buffer(buffer));
    return accept?GST_PAD_PROBE_OK:GST_PAD_PROBE_DROP;
  }
  static GstPadProbeReturn au_probe(GstPad *,GstPadProbeInfo *info,gpointer data) {
    auto track=static_cast<Track *>(data);
    if(info->type & GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM) {
      auto event=GST_PAD_PROBE_INFO_EVENT(info);
      if(event && GST_EVENT_TYPE(event)==GST_EVENT_CAPS) {
        GstCaps *caps=nullptr;gst_event_parse_caps(event,&caps);
        auto s=caps?gst_caps_get_structure(caps,0):nullptr;
        const char *alignment=s?gst_structure_get_string(s,"alignment"):nullptr;
        const char *format=s?gst_structure_get_string(s,"stream-format"):nullptr;
        track->caps_ok=alignment && !strcmp(alignment,"au") && format;
        track->length_size=0;
        track->params.reset();
        if(track->caps_ok && (!strcmp(format,"avc") || !strcmp(format,"avc3"))) {
          auto value=gst_structure_get_value(s,"codec_data");
          auto buffer=value && GST_VALUE_HOLDS_BUFFER(value)?gst_value_get_buffer(value):nullptr;
          GstMapInfo map{};track->caps_ok=false;
          if(buffer && gst_buffer_map(buffer,&map,GST_MAP_READ)) {
            track->caps_ok=map.size>=7 && map.data[0]==1;
            if(track->caps_ok)track->length_size=(map.data[4]&3)+1;
            if(track->caps_ok)track->params.parse_avc_config(map.data,map.size);
            gst_buffer_unmap(buffer,&map);
          }
        }else if(track->caps_ok && strcmp(format,"byte-stream"))track->caps_ok=false;
        track->guard.invalidate();
        std::lock_guard<std::mutex> lock(track->owner->log_mutex);
        std::cout<<"H264_GUARD active="<<track->caps_ok<<" alignment="<<(alignment?alignment:"missing")
                 <<" format="<<(format?format:"missing")<<" length_size="<<track->length_size
                 <<" recovery=IDR-without-observed-damage ref_chain=frame_num fail_closed=1"<<std::endl;
      }
      return GST_PAD_PROBE_OK;
    }
    auto buffer=GST_PAD_PROBE_INFO_BUFFER(info);
    H264Unit unit;unit.valid=false;SliceRefInfo slice;
    if(buffer && track->caps_ok)
      unit=inspect_h264_buffer(buffer,track->length_size,track->params,slice);
    bool accept=track->guard.access_unit(unit,
      buffer && GST_BUFFER_FLAG_IS_SET(buffer,GST_BUFFER_FLAG_DISCONT),
      buffer && GST_BUFFER_FLAG_IS_SET(buffer,GST_BUFFER_FLAG_CORRUPTED),slice);
    return accept?GST_PAD_PROBE_OK:GST_PAD_PROBE_DROP;
  }

  static bool boolean(GstElement *element, const char *key, bool value) {
    auto property = g_object_class_find_property(G_OBJECT_GET_CLASS(element), key);
    if (!property || !(property->flags & G_PARAM_WRITABLE) ||
        G_PARAM_SPEC_VALUE_TYPE(property) != G_TYPE_BOOLEAN)
      return false;
    g_object_set(element, key, value ? TRUE : FALSE, nullptr);
    return true;
  }
  void source(GstElement *element) {
    auto klass = G_OBJECT_GET_CLASS(element);
    if (g_object_class_find_property(klass, "latency"))
      g_object_set(element, "latency", latency_ms, nullptr);
    const bool guarded = boolean(element, "drop-on-latency", false);
    if (g_object_class_find_property(klass, "protocols"))
      g_object_set(element, "protocols", 4, nullptr); // RTSP/RTP TCP
    if (guarded) {
      std::lock_guard<std::mutex> guard(log_mutex);
      std::cout << "RTSP_INPUT transport=tcp latency_ms=" << latency_ms
                << " drop_on_latency=0 drop_stage=decoded-raw"
                << std::endl;
    }
  }
  static GstPadProbeReturn loss_probe(GstPad *, GstPadProbeInfo *info, gpointer data) {
    auto self = static_cast<RtspInputPolicy *>(data);
    auto event = GST_PAD_PROBE_INFO_EVENT(info);
    auto structure = event ? gst_event_get_structure(event) : nullptr;
    if (structure && gst_structure_has_name(structure, "GstRTPPacketLost"))
      {++self->packet_loss_events;self->invalidate_tracks();}
    return GST_PAD_PROBE_OK;
  }
  static GstPadProbeReturn raw_probe(GstPad *, GstPadProbeInfo *info, gpointer data) {
    auto self = static_cast<RtspInputPolicy *>(data);
    auto buffer = GST_PAD_PROBE_INFO_BUFFER(info);
    if (buffer && GST_BUFFER_FLAG_IS_SET(buffer, GST_BUFFER_FLAG_CORRUPTED)) {
      ++self->corrupt_raw_dropped;
      self->invalidate_tracks();
      return GST_PAD_PROBE_DROP;
    }
    return GST_PAD_PROBE_OK;
  }
  void element(GstElement *element) {
    auto factory = gst_element_get_factory(element);
    if (!factory)
      return;
    const char *name = gst_plugin_feature_get_name(GST_PLUGIN_FEATURE(factory));
    if (!strcmp(name,"rtpjitterbuffer"))
      boolean(element,"do-lost",true);
    if (!strcmp(name, "rtph264depay") || !strcmp(name, "rtph265depay")) {
      const bool request = boolean(element, "request-keyframe", true);
      const bool wait = boolean(element, "wait-for-keyframe", true);
      auto pad = gst_element_get_static_pad(element, "sink");
      if (!strcmp(name,"rtph264depay")) {
        auto context=std::make_unique<Track>(this);auto track=context.get();
        {std::lock_guard<std::mutex> lock(tracks_mutex);tracks.push_back(std::move(context));}
        if(pad)gst_pad_add_probe(pad,GstPadProbeType(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_BUFFER_LIST | GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM),rtp_probe,track,nullptr);
        auto src=gst_element_get_static_pad(element,"src");
        if(src) {
          gst_pad_add_probe(src,GstPadProbeType(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM),au_probe,track,nullptr);
          gst_object_unref(src);
        }
      }else if(pad)gst_pad_add_probe(pad,GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM,loss_probe,this,nullptr);
      if(pad)gst_object_unref(pad);
      std::lock_guard<std::mutex> guard(log_mutex);
      std::cout << "RTSP_RECOVERY factory=" << name
                << " request_keyframe=" << request << " wait_for_keyframe=" << wait
                << " note=wait-requires-AU-negotiation-and-server-support"
                << std::endl;
    }
    const char *klass = gst_element_factory_get_metadata(factory, GST_ELEMENT_METADATA_KLASS);
    if (klass && strstr(klass, "Decoder") && !GST_IS_BIN(element)) {
      const bool no_corrupt=boolean(element, "output-corrupt", false);
      const bool discard=boolean(element, "discard-corrupted-frames", true);
      const bool sync=boolean(element, "automatic-request-sync-points", true);
      {
        std::lock_guard<std::mutex> guard(log_mutex);
        std::cout<<"DECODER_RECOVERY factory="<<name<<" output_corrupt_disabled="<<no_corrupt
          <<" discard_corrupted_frames="<<discard<<" automatic_sync="<<sync<<std::endl;
      }
      auto pad = gst_element_get_static_pad(element, "src");
      if (pad) {
        gst_pad_add_probe(pad, GST_PAD_PROBE_TYPE_BUFFER, raw_probe, this, nullptr);
        gst_object_unref(pad);
      }
    }
  }
  void print() {
    uint64_t gaps=0,resets=0,dropped=0,idrs=0,malformed=0;
    uint64_t ref_gaps=0,ref_checked=0,ref_unchecked=0;
    {std::lock_guard<std::mutex> lock(tracks_mutex);
      for(auto &track:tracks) {
        uint64_t g,r,d,i,m;track->guard.counts(g,r,d,i,m);
        gaps+=g;resets+=r;dropped+=d;idrs+=i;malformed+=m;
        uint64_t rg,rc,ru;track->guard.reference_counts(rg,rc,ru);
        ref_gaps+=rg;ref_checked+=rc;ref_unchecked+=ru;
      }
    }
    std::lock_guard<std::mutex> guard(log_mutex);
    std::cout << "RTSP_HEALTH packet_loss_events=" << packet_loss_events.load()
              << " corrupt_raw_dropped=" << corrupt_raw_dropped.load()
              << " raw_queue_overruns=" << raw_queue_overruns.load()
              << " nonincreasing_raw_pts_dropped=" << nonincreasing_raw_pts_dropped.load()
              << " h264_rtp_missing="<<gaps<<" h264_resets="<<resets
              << " h264_au_dropped="<<dropped<<" h264_idrs="<<idrs
              << " h264_malformed_or_damaged="<<malformed
              << " h264_ref_missing="<<ref_gaps<<" h264_ref_checked="<<ref_checked
              << " h264_ref_unchecked="<<ref_unchecked
              << " counters=local-observations-not-total-network-loss"
              << std::endl;
  }
};
} // namespace ext
