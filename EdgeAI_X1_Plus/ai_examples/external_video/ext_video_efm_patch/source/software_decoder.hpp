#pragma once
#include <gst/gst.h>
#include <cstring>
namespace ext {
inline bool software_decoder_allowed(const char *name) {
    return g_str_has_prefix(name, "avdec_") || !strcmp(name, "openh264dec") ||
           !strcmp(name, "jpegdec") || !strcmp(name, "pngdec") ||
           !strcmp(name, "vp8dec") || !strcmp(name, "vp9dec") ||
           !strcmp(name, "theoradec") || !strcmp(name, "dav1ddec") ||
           !strcmp(name, "av1dec");
  }
inline gint select_software_decoder(GstElement *, GstPad *, GstCaps *caps,
                            GstElementFactory *f, gpointer) {
    const char *k =
        gst_element_factory_get_metadata(f, GST_ELEMENT_METADATA_KLASS);
    if (!k || !strstr(k, "Decoder"))
      return 0;
    const char *media = gst_structure_get_name(gst_caps_get_structure(caps, 0));
    if (!g_str_has_prefix(media, "video/") && strcmp(media, "image/jpeg") &&
        strcmp(media, "image/png"))
      return 0;
    return software_decoder_allowed(gst_plugin_feature_get_name(GST_PLUGIN_FEATURE(f))) ? 0 : 2;
  }

} // namespace ext
