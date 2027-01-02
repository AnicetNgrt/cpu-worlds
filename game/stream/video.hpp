// One normal H.264 stream for one player: High profile, constant quality, no picture held back, no fixed rate assumed.
// Colours as the workers make them: full range, BT.601 matrix, BT.709 primaries.
#pragma once
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>
#include <x264.h>

class Video {
public:
  const int width, height;
  std::vector<uint8_t> avcc; // AVCDecoderConfigurationRecord

  Video(int w, int h, int threads, float quality) : width(w), height(h) {
    x264_param_t p;
    if (x264_param_default_preset(&p, "veryfast", "zerolatency") < 0) throw std::runtime_error("x264 preset");
    // Three earlier pictures to copy from, and fine detail is less often rounded away. With this a picture of the same quality takes
    // 14 to 22% fewer bytes than "superfast" and 3 ms more to code.
    p.i_frame_reference = 3;
    p.analyse.i_luma_deadzone[0] = 16;
    p.analyse.i_luma_deadzone[1] = 8;
    p.i_log_level = X264_LOG_ERROR;
    p.i_csp = X264_CSP_I420;
    p.i_width = w;
    p.i_height = h;
    p.i_threads = threads;
    p.i_fps_num = 60;
    p.i_fps_den = 1;
    // Up to 3840 x 2160 at 60 Hz when the page averages a 4 x 4 grid.
    p.i_level_idc = w > 1920 || h > 1080 ? 52 : 42;
    p.i_keyint_max = X264_KEYINT_MAX_INFINITE; // the connection loses nothing: another key picture only when the page asks
    p.i_scenecut_threshold = 0;
    p.rc.i_rc_method = X264_RC_CRF;
    p.rc.f_rf_constant = quality;
    p.b_annexb = 0;
    p.b_repeat_headers = 0;
    p.vui.b_fullrange = 1;
    p.vui.i_colorprim = p.vui.i_transfer = 1;
    p.vui.i_colmatrix = 6;
    if (x264_param_apply_profile(&p, "high") < 0 || !(x = x264_encoder_open(&p))) throw std::runtime_error("x264 open");
    x264_nal_t *nal;
    int n;
    x264_encoder_headers(x, &nal, &n);
    std::vector<uint8_t> set[2];
    for (int i = 0; i < n; i++)
      if (nal[i].i_type == NAL_SPS || nal[i].i_type == NAL_PPS)
        set[nal[i].i_type == NAL_PPS].assign(nal[i].p_payload + 4, nal[i].p_payload + nal[i].i_payload);
    avcc = {1, set[0][1], set[0][2], set[0][3], 0xff};
    for (int k = 0; k < 2; k++) { // one SPS, one PPS
      avcc.insert(avcc.end(), {uint8_t(k ? 1 : 0xe1), uint8_t(set[k].size() >> 8), uint8_t(set[k].size())});
      avcc.insert(avcc.end(), set[k].begin(), set[k].end());
    }
    avcc.insert(avcc.end(), {0xfd, 0xf8, 0xf8, 0}); // 4:2:0, 8 bits
  }
  ~Video() { x264_encoder_close(x); }
  Video(const Video &) = delete;

  // Takes effect from the next picture on, without a key picture.
  void quality(float crf) {
    x264_param_t p;
    x264_encoder_parameters(x, &p);
    p.rc.f_rf_constant = crf;
    if (x264_encoder_reconfig(x, &p) < 0) throw std::runtime_error("x264 quality");
  }
  // One picture in, planes without gaps, and exactly one out, appended as length-prefixed NAL units. True if it is a key picture.
  bool encode(uint8_t *planes, bool key, std::vector<uint8_t> &out) {
    x264_picture_t in, done;
    x264_picture_init(&in);
    in.i_type = key ? X264_TYPE_IDR : X264_TYPE_AUTO;
    in.i_pts = index++;
    in.img.i_csp = X264_CSP_I420;
    in.img.i_plane = 3;
    in.img.plane[0] = planes;
    in.img.plane[1] = planes + width * height;
    in.img.plane[2] = planes + width * height * 5 / 4;
    in.img.i_stride[0] = width;
    in.img.i_stride[1] = in.img.i_stride[2] = width / 2;
    x264_nal_t *nal;
    int n, bytes = x264_encoder_encode(x, &nal, &n, &in, &done);
    if (bytes <= 0) throw std::runtime_error("x264 gave no picture");
    out.insert(out.end(), nal[0].p_payload, nal[0].p_payload + bytes);
    return done.b_keyframe;
  }

private:
  x264_t *x = nullptr;
  int64_t index = 0;
};
