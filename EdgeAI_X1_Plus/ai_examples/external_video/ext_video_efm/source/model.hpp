#pragma once
#include "color_resize.hpp"
#include "common.hpp"
#include <array>
#include <core/eazyai_core.h>
#include <ea_postproc_yolo26_det.h>
#include <ea_postproc_yolo26_seg.h>
#include <iostream>
#include <sstream>
namespace ext {
inline float half_float(uint16_t b) {
  int e = (b >> 10) & 31, m = b & 1023;
  float v = e == 0    ? std::ldexp(float(m), -24)
            : e == 31 ? (m ? NAN : INFINITY)
                      : std::ldexp(1.f + m / 1024.f, e - 15);
  return b & 32768 ? -v : v;
}
inline int type(ea_tensor_t *t) {
  auto d = ea_tensor_dtype(t);
  auto f = ea_tensor_data_format(t);
  if (d == EA_U8 ||
      (d == EA_OTHER_8BIT && f && !f->sign && f->datasize == 0 &&
       !f->exp_bits && (f->exp_offset == 0 || f->exp_offset == 8)))
    return 1;
  if (d == EA_F16 || (d == EA_OTHER_16BIT && f && f->sign == 1 &&
                      f->datasize == 1 && !f->exp_offset && f->exp_bits == 4))
    return 2;
  if (d == EA_F32 || (d == EA_OTHER_32BIT && f && f->sign == 1 &&
                      f->datasize == 2 && !f->exp_offset && f->exp_bits == 7))
    return 4;
  throw std::runtime_error(
      "unsupported quantized tensor format: refuse to reinterpret bytes");
}
struct ModelConfig {
  std::string path, task, input;
  int size = 416;
  double conf = .25;
  std::vector<std::string> outputs;
  std::vector<std::array<size_t, 4>> shapes;
};
struct Result {
  std::vector<Box> boxes;
  std::vector<uint8_t> map;
  int mw = 0, mh = 0;
};
class Model {
  ModelConfig cfg;
  ea_net_t *net = nullptr;
  ea_tensor_t *in = nullptr;
  ColorResize color;
  std::vector<ea_tensor_t *> out;
  std::vector<std::vector<float>> values;
  std::vector<ea_postproc_tensor_t> desc;
  ea_postproc_input_t post{};
  ea_postproc_nn_input_info_t orig{};
  ea_postproc_detection_config_t pc{};
  std::vector<ea_postproc_detection_bbox_t> detections;
  std::vector<std::vector<uint8_t>> maps;
  void *ctx = nullptr;
  Letterbox lb{};
  int width = 0, height = 0;
  int maskw = 0, maskh = 0;
  void prepare(Frame &f) {
    need(f.w == width && f.h == height &&
             f.nv12.size() == size_t(width) * height * 3 / 2,
         "frame size changed");
    auto pixels = color.run(f);
    auto dst = static_cast<uint8_t *>(ea_tensor_data_for_write(in, EA_CPU));
    need(dst, "RGB input address missing");
    size_t dp = ea_tensor_pitch(in);
    int t = type(in);
    need(dp >= size_t(cfg.size * t) && ea_tensor_size(in) >= 3 * dp * cfg.size,
         "input pitch/size too small");
    // Compiled U8 inputs already include the converter's mean/std operation.
    // Native float ports receive unit RGB (YOLO) or ImageNet RGB (Depth
    // Anything).
    const float mean[3] = {123.675f, 116.28f, 103.53f},
                stdv[3] = {58.395f, 57.12f, 57.375f};
    memset(dst, 0, ea_tensor_size(in));
    for (int k = 0; k < 3; k++)
      for (int j = 0; j < cfg.size; j++)
        for (int i = 0; i < cfg.size; i++) {
          float v = 114;
          int x = i - lb.left, y = j - lb.top;
          if (x >= 0 && y >= 0 && x < lb.cw && y < lb.ch)
            v = pixels[(size_t(y) * lb.cw + x) * 3 + k];
          auto p = dst + k * dp * cfg.size + j * dp + i * t;
          if (t == 1)
            *p = uint8_t(v);
          else {
            v = cfg.task == "depth" ? (v - mean[k]) / stdv[k] : v / 255.f;
            if (t == 2) {
              __fp16 h = v;
              memcpy(p, &h, 2);
            } else
              memcpy(p, &v, 4);
          }
        }
    need(!ea_tensor_sync_cache(in, EA_CPU, EA_VP), "model input sync failed");
  }
  void unpack() {
    for (size_t k = 0; k < out.size(); k++) {
      auto t = out[k];
      need(!ea_tensor_sync_cache(t, EA_VP, EA_CPU), "model output sync failed");
      auto s = ea_tensor_shape(t);
      size_t pitch = ea_tensor_pitch(t);
      int bytes = type(t);
      need(bytes == 2 || bytes == 4, "expected floating point model output");
      size_t rows = s[0] * s[1] * s[2], cols = s[3];
      need(pitch >= cols * bytes && ea_tensor_size(t) >= rows * pitch,
           "invalid tensor pitch/size");
      auto src = static_cast<const uint8_t *>(ea_tensor_data(t));
      need(src, "output address missing");
      auto &v = values[k];
      for (size_t r = 0; r < rows; r++)
        for (size_t c = 0; c < cols; c++) {
          float x;
          if (bytes == 4)
            memcpy(&x, src + r * pitch + c * 4, 4);
          else {
            uint16_t h;
            memcpy(&h, src + r * pitch + c * 2, 2);
            x = half_float(h);
          }
          v[r * cols + c] = x;
        }
      desc[k].p_buffer = reinterpret_cast<uint8_t *>(v.data());
    }
  }
  Box decode_box(double x, double y, double xx, double yy, double score,
                 int cls) {
    return from_network_xyxy(lb, x, y, xx, yy, score, cls);
  }

public:
  ~Model() {
    if (ctx) {
      if (cfg.task == "seg")
        ea_postp_yolo26_seg_deinit(ctx);
      else
        ea_postp_yolo26_det_deinit(ctx);
    }
    if (net)
      ea_net_free(net);
  }
  void open(const ModelConfig &c, int w, int h) {
    cfg = c;
    width = w;
    height = h;
    need(cfg.outputs.size() == cfg.shapes.size() && !cfg.outputs.empty(),
         "missing output shape contract");
    lb = Letterbox::make(w, h, cfg.size, cfg.size, cfg.task != "depth");
    ea_net_params_t p{};
    p.nvp_affinity = 1;
    p.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
    net = ea_net_new(&p);
    need(net, "ea_net_new failed");
    need(!ea_net_config_input(net, cfg.input.c_str()),
         "configure input failed");
    for (auto &name : cfg.outputs)
      need(!ea_net_config_output(net, name.c_str()),
           "configure output failed: " + name);
    need(!ea_net_load(net, EA_NET_LOAD_FILE,
                      const_cast<char *>(cfg.path.c_str()), 1),
         "target model load failed");
    in = ea_net_input(net, cfg.input.c_str());
    need(in, "input not found");
    auto is = ea_tensor_shape(in);
    need(is[0] == 1 && is[1] == 3 && is[2] == size_t(cfg.size) &&
             is[3] == size_t(cfg.size),
         "input contract mismatch");
    int input_bytes = type(in);
    std::cout << "input=" << cfg.input << " shape=[1,3," << cfg.size << ","
              << cfg.size << "] dtype_bytes=" << input_bytes
              << " pitch=" << ea_tensor_pitch(in)
              << " NV12=BT709-limited RGB=full-range CPU-GStreamer-resize\n";
    values.resize(cfg.outputs.size());
    desc.resize(cfg.outputs.size());
    for (size_t k = 0; k < cfg.outputs.size(); k++) {
      auto t = ea_net_output(net, cfg.outputs[k].c_str());
      need(t, "output missing: " + cfg.outputs[k]);
      out.push_back(t);
      auto s = ea_tensor_shape(t);
      for (int i = 0; i < 4; i++)
        need(s[i] == cfg.shapes[k][i],
             "output shape mismatch: " + cfg.outputs[k]);
      int b = type(t);
      need(b == 2 || b == 4, "output must be float");
      values[k].resize(s[0] * s[1] * s[2] * s[3]);
      desc[k] = {};
      for (int i = 0; i < 4; i++)
        desc[k].shape[i] = s[i];
      desc[k].pitch = s[3] * 4;
      desc[k].data_format = EA_P_F32;
      desc[k].p_name = cfg.outputs[k].c_str();
      desc[k].p_buffer = reinterpret_cast<uint8_t *>(values[k].data());
      std::cout << "output=" << cfg.outputs[k] << " dtype_bytes=" << b
                << " pitch=" << ea_tensor_pitch(t) << '\n';
    }
    color.open(w, h, lb.cw, lb.ch);
    if (cfg.task == "det" || cfg.task == "seg") {
      post.num = desc.size();
      post.p_tensor = desc.data();
      for (int i = 0; i < 4; i++)
        orig.shape[i] = is[i];
      pc.postp_input = post;
      pc.p_nn_orig_input_info = &orig;
      pc.nn_orig_input_info_num = 1;
      pc.conf_threshold = cfg.conf;
      pc.topk = 200;
      pc.class_num = 80;
      pc.output_normalize = 1;
      pc.log_level = 2;
      detections.resize(cfg.task == "seg" ? 32 : 200);
      if (cfg.task == "seg") {
        need(out.size() == 2, "seg requires boxes and prototype");
        auto s = ea_tensor_shape(out[1]);
        maskh = s[1];
        maskw = s[2];
        need(s[3] == 32, "seg prototype must be NHWC32");
        maps.assign(detections.size(), std::vector<uint8_t>(maskw * maskh));
        for (size_t k = 0; k < maps.size(); k++) {
          auto &m = detections[k].map;
          m.p_buffer = maps[k].data();
          m.shape[0] = m.shape[1] = 1;
          m.shape[2] = maskh;
          m.shape[3] = maskw;
          m.pitch = maskw;
          m.data_format = EA_P_U8;
        }
        ctx = ea_postp_yolo26_seg_init(&pc, 2);
      } else
        ctx = ea_postp_yolo26_det_init(&pc);
      need(ctx, "SDK postprocess init failed");
    } else if (cfg.task == "pose")
      need(cfg.shapes[0][3] == 57, "pose must use end2end rows of 57");
    else if (cfg.task == "face")
      need(cfg.shapes[0][3] == 5, "face must use cxcywh+score rows");
    else
      need(cfg.task == "depth" && cfg.shapes[0][0] == 1 &&
               cfg.shapes[0][1] == 1,
           "unregistered task contract");
  }
  Result run(Frame &f) {
    prepare(f);
    need(!ea_net_forward(net, 1), "model inference failed");
    unpack();
    Result r;
    if (ctx) {
      uint32_t count = 0;
      int status = cfg.task == "seg"
                       ? ea_postp_yolo26_seg(ctx, &post, detections.size(),
                                             detections.data(), &count)
                       : ea_postp_yolo26_det(ctx, &post, detections.size(),
                                             detections.data(), &count);
      need(!status && count <= detections.size(), "SDK postprocess failed");
      if (cfg.task == "seg") {
        r.mw = maskw;
        r.mh = maskh;
        r.map.assign(maskw * maskh, 0);
      }
      for (uint32_t i = 0; i < count; i++) {
        auto &d = detections[i];
        if (!std::isfinite(d.score) || d.score < cfg.conf || d.id < 0 ||
            d.id >= 80 || !std::isfinite(d.box.x_start) ||
            !std::isfinite(d.box.y_start) || !std::isfinite(d.box.x_end) ||
            !std::isfinite(d.box.y_end))
          continue;
        Box b = decode_box(d.box.x_start * cfg.size, d.box.y_start * cfg.size,
                           d.box.x_end * cfg.size, d.box.y_end * cfg.size,
                           d.score, d.id);
        if (b.x1 <= b.x0 || b.y1 <= b.y0)
          continue;
        r.boxes.push_back(b);
        if (cfg.task == "seg")
          for (size_t j = 0; j < r.map.size(); j++)
            if (maps[i][j] == 1)
              r.map[j] = d.id + 1;
      }
    } else if (cfg.task == "pose" || cfg.task == "face") {
      int cols = cfg.shapes[0][3];
      auto &v = values[0];
      for (size_t i = 0; i < v.size(); i += cols) {
        if (!std::isfinite(v[i + 4]) || v[i + 4] < cfg.conf || v[i + 4] > 1)
          continue;
        bool finite = true;
        for (int j = 0; j < cols; j++)
          finite &= std::isfinite(v[i + j]);
        if (!finite)
          continue;
        if (cfg.task == "pose" && v[i + 5] != 0)
          continue;
        if (cfg.task == "face" && (v[i + 2] <= 0 || v[i + 3] <= 0))
          continue;
        auto b =
            cfg.task == "face"
                ? from_face_cxcywh(lb, v[i], v[i + 1], v[i + 2], v[i + 3],
                                   v[i + 4])
                : decode_box(v[i], v[i + 1], v[i + 2], v[i + 3], v[i + 4], 0);
        if (b.x1 <= b.x0 || b.y1 <= b.y0)
          continue;
        if (cfg.task == "pose")
          for (int k = 0; k < 17; k++) {
            b.kpt.push_back(
                std::clamp(lb.x(v[i + 6 + k * 3]), 0., double(width - 1)));
            b.kpt.push_back(
                std::clamp(lb.y(v[i + 7 + k * 3]), 0., double(height - 1)));
            b.kpt.push_back(v[i + 8 + k * 3]);
          }
        r.boxes.push_back(b);
      }
      // Face exports are dense anchor rows; class-aware NMS is also safe for
      // end2end pose.
      std::sort(r.boxes.begin(), r.boxes.end(),
                [](auto &a, auto &b) { return a.score > b.score; });
      std::vector<Box> keep;
      for (auto &b : r.boxes) {
        bool hit = false;
        for (auto &a : keep) {
          double z = std::max(0., std::min(a.x1, b.x1) - std::max(a.x0, b.x0)) *
                     std::max(0., std::min(a.y1, b.y1) - std::max(a.y0, b.y0));
          double area =
              (a.x1 - a.x0) * (a.y1 - a.y0) + (b.x1 - b.x0) * (b.y1 - b.y0) - z;
          if (a.cls == b.cls && area > 0 && z / area > .45) {
            hit = true;
            break;
          }
        }
        if (!hit)
          keep.push_back(b);
        if (keep.size() == 100)
          break;
      }
      r.boxes = std::move(keep);
    }
    if (cfg.task == "depth")
      draw_depth(f);
    else {
      if (!r.map.empty())
        mask(f, r.map, r.mw, r.mh, lb);
      for (auto &b : r.boxes) {
        if (cfg.task == "face")
          mosaic(f, b);
        box(f, b);
        if (!b.kpt.empty())
          draw_pose(f, b);
      }
    }
    return r;
  }
  void draw_pose(Frame &f, const Box &b) {
    static const int edges[][2] = {{0, 1},   {0, 2},   {1, 3},   {2, 4},
                                   {5, 6},   {5, 7},   {7, 9},   {6, 8},
                                   {8, 10},  {5, 11},  {6, 12},  {11, 12},
                                   {11, 13}, {13, 15}, {12, 14}, {14, 16}};
    for (auto &e : edges)
      if (b.kpt[e[0] * 3 + 2] > .5 && b.kpt[e[1] * 3 + 2] > .5)
        line(f, b.kpt[e[0] * 3], b.kpt[e[0] * 3 + 1], b.kpt[e[1] * 3],
             b.kpt[e[1] * 3 + 1], 3);
  }
  void draw_depth(Frame &f) {
    auto s = cfg.shapes[0];
    int h = s[2], w = s[3];
    auto v = values[0], sorted = v;
    sorted.erase(std::remove_if(sorted.begin(), sorted.end(),
                                [](float x) { return !std::isfinite(x); }),
                 sorted.end());
    need(!sorted.empty(), "non-finite depth output");
    std::sort(sorted.begin(), sorted.end());
    float lo = sorted[sorted.size() / 50], hi = sorted[sorted.size() * 49 / 50];
    for (int y = 0; y < f.h; y++)
      for (int x = 0; x < f.w; x++) {
        float z = v[size_t(y * h / f.h) * w + x * w / f.w];
        float a = std::isfinite(z) && hi > lo
                      ? std::clamp((z - lo) / (hi - lo), 0.f, 1.f)
                      : 0;
        f.nv12[size_t(y) * f.w + x] = 16 + int(219 * a);
      }
    std::fill(f.nv12.begin() + size_t(f.w) * f.h, f.nv12.end(),
              128); // Relative depth grayscale, per-frame 2/98 percentile;
                    // never metric.
  }
};
} // namespace ext
