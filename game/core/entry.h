/* Generation 4, AMD64 System V. Source of truth: the eight C exports in src/direct.rt.
   These declarations are for callers lacking the declarations in the matching host. */
#ifndef PERI_RENDERER_GEN4_H
#define PERI_RENDERER_GEN4_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

int peri_rt_assets(const uint8_t *const *paths, const size_t *lengths, size_t count);
void *peri_rt_create(void);
void peri_rt_drop(void *renderer);
int peri_rt_draw(void *renderer, const uint8_t *camera, int left, int right,
                 int y0, int y1, uint8_t *rgb, int stride);
int peri_rt_weather(void *renderer, const void *packet);
int peri_rt_packets(const float *basis9, float tan_half, int width, int height,
                    int x, int y, int count, float *out);
int peri_rt_film(const float *rgb48, const uint32_t *parameters20,
                 const float *grain_table, uint8_t *out, int stage);
int peri_rt_j420(const uint8_t *rgb, int stride_bytes, uint8_t *y, int y_stride,
                 uint8_t *u, int u_stride, uint8_t *v, int v_stride,
                 int width, int height);

#ifdef __cplusplus
}
#endif
#endif
