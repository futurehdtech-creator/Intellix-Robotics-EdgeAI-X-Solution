#include "rtsp_input.hpp"
#include <cassert>
int main() {
  gst_init(nullptr,nullptr);
  ext::RtspInputPolicy policy;
  auto source=gst_element_factory_make("rtspsrc",nullptr);
  auto depay=gst_element_factory_make("rtph264depay",nullptr);
  auto decoder=gst_element_factory_make("avdec_h264",nullptr);
  assert(source && depay && decoder);
  policy.source(source);
  policy.element(depay);
  policy.element(decoder);
  guint latency=0;gboolean drop=TRUE,request=FALSE,wait=FALSE,corrupt=TRUE;
  g_object_get(source,"latency",&latency,"drop-on-latency",&drop,nullptr);
  g_object_get(depay,"request-keyframe",&request,"wait-for-keyframe",&wait,nullptr);
  g_object_get(decoder,"output-corrupt",&corrupt,nullptr);
  assert(latency==500 && !drop && request && wait && !corrupt);
  GstPadProbeInfo probe{};probe.type=GST_PAD_PROBE_TYPE_BUFFER;
  auto buffer=gst_buffer_new();probe.data=buffer;
  assert(ext::RtspInputPolicy::raw_probe(nullptr,&probe,&policy)==GST_PAD_PROBE_OK);
  GST_BUFFER_FLAG_SET(buffer,GST_BUFFER_FLAG_CORRUPTED);
  assert(ext::RtspInputPolicy::raw_probe(nullptr,&probe,&policy)==GST_PAD_PROBE_DROP);
  assert(policy.corrupt_raw_dropped==1);gst_buffer_unref(buffer);
  auto event=gst_event_new_custom(GST_EVENT_CUSTOM_DOWNSTREAM,
                                 gst_structure_new_empty("GstRTPPacketLost"));
  probe.type=GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM;probe.data=event;
  assert(ext::RtspInputPolicy::loss_probe(nullptr,&probe,&policy)==GST_PAD_PROBE_OK);
  assert(policy.packet_loss_events==1);gst_event_unref(event);
  // Exercise the real callback wiring with AVC caps and no loss event flags.
  auto track=policy.tracks.front().get();
  auto codec=gst_buffer_new_allocate(nullptr,7,nullptr);
  const guint8 avcc[]={1,66,0,40,255,225,0};gst_buffer_fill(codec,0,avcc,7);
  auto caps=gst_caps_new_simple("video/x-h264","stream-format",G_TYPE_STRING,"avc",
    "alignment",G_TYPE_STRING,"au","codec_data",GST_TYPE_BUFFER,codec,nullptr);
  event=gst_event_new_caps(caps);probe.type=GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM;probe.data=event;
  ext::RtspInputPolicy::au_probe(nullptr,&probe,track);assert(track->caps_ok && track->length_size==4);
  gst_event_unref(event);gst_caps_unref(caps);gst_buffer_unref(codec);
  auto send_packet=[&](guint8 seq,guint8 stamp) {
    guint8 bytes[]={128,96,0,seq,0,0,0,stamp,0,0,0,1,0x41,0x88};
    auto b=gst_buffer_new_allocate(nullptr,sizeof(bytes),nullptr);gst_buffer_fill(b,0,bytes,sizeof(bytes));
    probe.type=GST_PAD_PROBE_TYPE_BUFFER;probe.data=b;
    auto result=ext::RtspInputPolicy::rtp_probe(nullptr,&probe,track);gst_buffer_unref(b);return result;
  };
  auto send_au=[&](bool idr) {
    guint8 bytes[]={0,0,0,2,guint8(idr?0x65:0x41),0x88};
    auto b=gst_buffer_new_allocate(nullptr,sizeof(bytes),nullptr);gst_buffer_fill(b,0,bytes,sizeof(bytes));
    probe.type=GST_PAD_PROBE_TYPE_BUFFER;probe.data=b;
    auto result=ext::RtspInputPolicy::au_probe(nullptr,&probe,track);gst_buffer_unref(b);return result;
  };
  send_packet(1,1);assert(send_au(false)==GST_PAD_PROBE_DROP);
  send_packet(2,2);assert(send_au(true)==GST_PAD_PROBE_OK);
  send_packet(4,3);assert(send_au(false)==GST_PAD_PROBE_DROP);
  send_packet(5,4);assert(send_au(false)==GST_PAD_PROBE_DROP);
  send_packet(6,5);assert(send_au(true)==GST_PAD_PROBE_OK);
  assert(policy.packet_loss_events==1); // no additional GstRTPPacketLost was needed
  auto list=gst_buffer_list_new();probe.type=GST_PAD_PROBE_TYPE_BUFFER_LIST;probe.data=list;
  assert(ext::RtspInputPolicy::rtp_probe(nullptr,&probe,track)==GST_PAD_PROBE_DROP);
  gst_buffer_list_unref(list);
  policy.print();
  // Element destruction removes pad probes before the stack policy expires.
  gst_object_unref(source);gst_object_unref(depay);gst_object_unref(decoder);
  std::cout<<"PASS: actual rtspsrc/depay/decoder policy and corrupted-buffer/loss-event guards\n";
}
