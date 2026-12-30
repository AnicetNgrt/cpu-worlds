// One normal H.264 stream for one player: High profile, BT.709, no delay pictures, constant quality.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct x264_t;

class Video {
public:
  Video(int width, int height, int threads);
  ~Video();
  Video(const Video &) = delete;
  Video &operator=(const Video &) = delete;
  // One I420 picture in, exactly one picture out, appended to `out` as length-prefixed NAL units. True if it is a key picture.
  bool encode(const uint8_t *i420, int64_t index, bool key, std::vector<uint8_t> &out);
  const std::vector<uint8_t> &avcc() const { return config; } // AVCDecoderConfigurationRecord
  std::string codec() const;                                  // avc1.PPCCLL

private:
  x264_t *x;
  int width, height;
  std::vector<uint8_t> config;
};
