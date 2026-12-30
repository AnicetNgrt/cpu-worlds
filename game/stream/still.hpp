// One picture as a JPEG that stands alone, for the wide coarse picture behind the sharp one and for pages without H.264.
// The workers' planes have the colours of a JPEG already: they go in as they are.
#pragma once
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <jpeglib.h>

// planes: w x h, 4:2:0 without gaps, both even.
inline void still(const uint8_t *planes, unsigned w, unsigned h, int quality, std::vector<uint8_t> &out) {
  jpeg_compress_struct j{};
  jpeg_error_mgr err{};
  j.err = jpeg_std_error(&err);
  jpeg_create_compress(&j);
  unsigned char *to = nullptr;
  unsigned long size = 0;
  jpeg_mem_dest(&j, &to, &size);
  j.image_width = w, j.image_height = h, j.input_components = 3, j.in_color_space = JCS_YCbCr;
  jpeg_set_defaults(&j); // 4:2:0
  jpeg_set_quality(&j, quality, TRUE);
  j.raw_data_in = TRUE;
  jpeg_start_compress(&j, TRUE);
  // Blocks are 16 x 16: the last column and row go on beyond the picture.
  const unsigned wide = (w + 15) / 16 * 16;
  std::vector<uint8_t> row[3];
  JSAMPROW at[3][16];
  JSAMPARRAY rows[3] = {at[0], at[1], at[2]};
  for (int k = 0; k < 3; k++) {
    const unsigned d = k ? 2 : 1;
    row[k].resize(size_t(wide / d) * 16 / d);
    for (unsigned r = 0; r < 16 / d; r++) at[k][r] = &row[k][size_t(wide / d) * r];
  }
  for (unsigned y = 0; y < h; y += 16) {
    const uint8_t *from = planes;
    for (int k = 0; k < 3; k++) {
      const unsigned d = k ? 2 : 1, n = w / d;
      for (unsigned r = 0; r < 16 / d; r++) {
        const uint8_t *line = from + size_t(n) * std::min(y / d + r, h / d - 1);
        std::memcpy(at[k][r], line, n);
        std::memset(at[k][r] + n, line[n - 1], (wide - w) / d);
      }
      from += size_t(n) * (h / d);
    }
    jpeg_write_raw_data(&j, rows, 16);
  }
  jpeg_finish_compress(&j);
  out.insert(out.end(), to, to + size);
  jpeg_destroy_compress(&j);
  free(to);
}
