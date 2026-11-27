// Unpaced real RTP depayload/decode comparison. No NN/EFM or board FPS claim.
#include "rtsp_input.hpp"
#include <gst/app/gstappsrc.h>
#include <gst/app/gstappsink.h>
#include <sys/resource.h>
#include <chrono>
#include <iostream>
#include <vector>
#include <atomic>
static double cpu_ms() {rusage u{};getrusage(RUSAGE_SELF,&u);return 1000.0*(u.ru_utime.tv_sec+u.ru_stime.tv_sec)+(u.ru_utime.tv_usec+u.ru_stime.tv_usec)/1000.;}
static void handoff(GstElement *,GstBuffer *,GstPad *,gpointer data) {++*static_cast<std::atomic<unsigned> *>(data);}
int main(int argc,char **argv) {
 if(argc!=2)return 2;
 gst_init(nullptr,nullptr);GError *error=nullptr;
 auto capture=gst_parse_launch("filesrc name=file ! qtdemux ! rtph264pay pt=96 config-interval=-1 ! appsink name=packets sync=false max-buffers=16",&error);
 if(!capture || error){std::cerr<<(error?error->message:"capture construction failed");return 2;}
 auto file=gst_bin_get_by_name(GST_BIN(capture),"file");g_object_set(file,"location",argv[1],nullptr);gst_object_unref(file);
 auto packets=gst_bin_get_by_name(GST_BIN(capture),"packets");
 gst_element_set_state(capture,GST_STATE_PLAYING);
 std::vector<GstBuffer *> data;GstCaps *caps=nullptr;
 while(auto sample=gst_app_sink_try_pull_sample(GST_APP_SINK(packets),5*GST_SECOND)) {
   if(!caps)caps=gst_caps_ref(gst_sample_get_caps(sample));
   data.push_back(gst_buffer_ref(gst_sample_get_buffer(sample)));gst_sample_unref(sample);
 }
 bool eos=gst_app_sink_is_eos(GST_APP_SINK(packets));
 gst_element_set_state(capture,GST_STATE_NULL);gst_object_unref(packets);gst_object_unref(capture);
 if(!eos || data.empty() || !caps){std::cerr<<"RTP capture failed";return 2;}
 ext::RtspInputPolicy policy;
 auto pipeline=gst_parse_launch("appsrc name=feed is-live=true format=time block=true max-bytes=4194304 ! rtph264depay name=depay ! avdec_h264 name=decoder ! fakesink name=output sync=false signal-handoffs=true",&error);
 if(!pipeline || error){std::cerr<<(error?error->message:"decode construction failed");return 2;}
 auto feed=gst_bin_get_by_name(GST_BIN(pipeline),"feed"),depay=gst_bin_get_by_name(GST_BIN(pipeline),"depay"),decoder=gst_bin_get_by_name(GST_BIN(pipeline),"decoder"),output=gst_bin_get_by_name(GST_BIN(pipeline),"output");
 policy.element(depay);policy.element(decoder);g_object_set(feed,"caps",caps,nullptr);gst_caps_unref(caps);
 std::atomic<unsigned> frames{0};g_signal_connect(output,"handoff",G_CALLBACK(handoff),&frames);
 auto bus=gst_element_get_bus(pipeline);gst_element_set_state(pipeline,GST_STATE_PLAYING);
 auto wall=std::chrono::steady_clock::now();double cpu=cpu_ms();
 for(auto b:data) {
   if(gst_app_src_push_buffer(GST_APP_SRC(feed),b)!=GST_FLOW_OK){std::cerr<<"RTP push failed";return 2;}
 }
 gst_app_src_end_of_stream(GST_APP_SRC(feed));
 auto msg=gst_bus_timed_pop_filtered(bus,30*GST_SECOND,GstMessageType(GST_MESSAGE_ERROR|GST_MESSAGE_EOS));
 double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-wall).count();cpu=cpu_ms()-cpu;
 bool ok=msg && GST_MESSAGE_TYPE(msg)==GST_MESSAGE_EOS;
 if(msg && !ok) {GError *e=nullptr;gchar *dbg=nullptr;gst_message_parse_error(msg,&e,&dbg);std::cerr<<e->message;g_error_free(e);g_free(dbg);}
 if(msg)gst_message_unref(msg);
 gst_element_set_state(pipeline,GST_STATE_NULL);policy.print();
 for(auto e:{feed,depay,decoder,output})gst_object_unref(e);
 gst_object_unref(bus);gst_object_unref(pipeline);
 if(!ok)return 2;
 std::cout<<"BENCH {\"frames\":"<<frames.load()<<",\"packets\":"<<data.size()<<",\"wall_ms\":"<<elapsed<<",\"cpu_ms\":"<<cpu<<"}"<<std::endl;
 return 0;
}
