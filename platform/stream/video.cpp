#include "video.h"
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <x264.h>

Video::Video(int w, int h, int threads) : width(w), height(h) {
  x264_param_t p;
  if (x264_param_default_preset(&p, "superfast", "zerolatency") < 0) throw std::runtime_error("x264 preset");
  p.i_log_level = X264_LOG_WARNING;
  p.i_csp = X264_CSP_I420;
  p.i_width = w;
  p.i_height = h;
  p.i_threads = threads;
  p.i_fps_num = 60;
  p.i_fps_den = 1;
  p.i_level_idc = 42;
  p.i_keyint_max = X264_KEYINT_MAX_INFINITE; // a reliable connection never needs another one, unless the page asks
  p.i_scenecut_threshold = 0;
  p.rc.i_rc_method = X264_RC_CRF;
  p.rc.f_rf_constant = 16;
  p.b_annexb = 0;
  p.b_repeat_headers = 0;
  p.b_aud = 0;
  p.vui.b_fullrange = 0;
  p.vui.i_colorprim = p.vui.i_transfer = p.vui.i_colmatrix = 1; // BT.709
  if (x264_param_apply_profile(&p, "high") < 0) throw std::runtime_error("x264 profile");
  x = x264_encoder_open(&p);
  if (!x) throw std::runtime_error("x264 open");
  x264_nal_t *nal;
  int n;
  x264_encoder_headers(x, &nal, &n);
  std::vector<uint8_t> sps, pps;
  for (int i = 0; i < n; i++) {
    std::vector<uint8_t> body(nal[i].p_payload + 4, nal[i].p_payload + nal[i].i_payload);
    if (nal[i].i_type == NAL_SPS) sps = body;
    if (nal[i].i_type == NAL_PPS) pps = body;
  }
  auto put = [&](const std::vector<uint8_t> &v) {
    config.push_back(uint8_t(v.size() >> 8));
    config.push_back(uint8_t(v.size()));
    config.insert(config.end(), v.begin(), v.end());
  };
  config = {1, sps[1], sps[2], sps[3], 0xff, 0xe1};
  put(sps);
  config.push_back(1);
  put(pps);
  for (uint8_t b : {0xfd, 0xf8, 0xf8, 0}) config.push_back(b); // High profile: 4:2:0, 8 bits
}

Video::~Video() { x264_encoder_close(x); }

std::string Video::codec() const {
  char s[16];
  snprintf(s, sizeof s, "avc1.%02x%02x%02x", config[1], config[2], config[3]);
  return s;
}

bool Video::encode(const uint8_t *i420, int64_t index, bool key, std::vector<uint8_t> &out) {
  x264_picture_t in, done;
  x264_picture_init(&in);
  in.i_type = key ? X264_TYPE_IDR : X264_TYPE_AUTO;
  in.i_pts = index;
  in.img.i_csp = X264_CSP_I420;
  in.img.i_plane = 3;
  uint8_t *y = const_cast<uint8_t *>(i420);
  in.img.plane[0] = y;
  in.img.plane[1] = y + width * height;
  in.img.plane[2] = y + width * height * 5 / 4;
  in.img.i_stride[0] = width;
  in.img.i_stride[1] = in.img.i_stride[2] = width / 2;
  x264_nal_t *nal;
  int n, bytes = x264_encoder_encode(x, &nal, &n, &in, &done);
  if (bytes <= 0) throw std::runtime_error("x264 gave no picture");
  out.insert(out.end(), nal[0].p_payload, nal[0].p_payload + bytes);
  return done.b_keyframe;
}
