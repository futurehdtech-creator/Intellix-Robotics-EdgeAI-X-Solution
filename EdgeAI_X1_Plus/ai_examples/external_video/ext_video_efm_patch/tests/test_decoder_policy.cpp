#include "software_decoder.hpp"
#include <cassert>
#include <iostream>

// A locally registered high-rank hardware decoder must be rejected before
// construction. No SDK decoder or real IAV device is used by this test.
struct FakeDecoder { GstElement parent; };
struct FakeDecoderClass { GstElementClass parent; };
G_DEFINE_TYPE(FakeDecoder, fake_decoder, GST_TYPE_ELEMENT)
static void fake_decoder_init(FakeDecoder *) {}
static void fake_decoder_class_init(FakeDecoderClass *klass) {
  gst_element_class_set_static_metadata(GST_ELEMENT_CLASS(klass),
      "Fake hardware decoder", "Codec/Decoder/Video", "Selection guard fixture", "Test");
}
int main() {
  gst_init(nullptr, nullptr);
  assert(gst_element_register(nullptr, "amba_hwvdecv2_test", GST_RANK_PRIMARY+100,
                             fake_decoder_get_type()));
  auto hardware = gst_element_factory_find("amba_hwvdecv2_test");
  auto software = gst_element_factory_find("avdec_h264");
  auto parser = gst_element_factory_find("qtdemux");
  assert(hardware && software && parser);
  auto caps = gst_caps_from_string("video/x-h264");
  assert(ext::select_software_decoder(nullptr, nullptr, caps, hardware, nullptr)==2);
  assert(ext::select_software_decoder(nullptr, nullptr, caps, software, nullptr)==0);
  assert(ext::select_software_decoder(nullptr, nullptr, caps, parser, nullptr)==0);
  gst_caps_unref(caps);
  gst_object_unref(hardware);gst_object_unref(software);gst_object_unref(parser);
  std::cout << "PASS: high-rank hardware decoder rejected before construction; actual avdec_h264 and demuxer accepted\n";
}
