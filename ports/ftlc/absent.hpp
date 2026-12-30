// FTLC links no ready-made libraries. These functions of theirs are named by the worker's network side, which the player does
// not use: drawing a flight never gets here.
#define ABSENT { std::fputs("a library that FTLC does not have was called\n", stderr); std::abort(); }
extern "C" {
void x264_encoder_close(x264_t*) ABSENT
void x264_picture_clean(x264_picture_t*) ABSENT
int x264_encoder_encode(x264_t*, x264_nal_t**, int*, x264_picture_t*, x264_picture_t*) ABSENT
int SSL_pending(const SSL*) ABSENT
int SSL_get_fd(const SSL*) ABSENT
long SSL_ctrl(SSL*, int, long, void*) ABSENT
int SSL_read(SSL*, void*, int) ABSENT
int SSL_write(SSL*, const void*, int) ABSENT
int SSL_get_error(const SSL*, int) ABSENT
void SSL_get0_alpn_selected(const SSL*, const unsigned char**, unsigned*) ABSENT
void SSL_free(SSL*) ABSENT
SSL* SSL_new(SSL_CTX*) ABSENT
int SSL_set_fd(SSL*, int) ABSENT
int SSL_set1_host(SSL*, const char*) ABSENT
int SSL_connect(SSL*) ABSENT
long SSL_get_verify_result(const SSL*) ABSENT
int SSL_set_alpn_protos(SSL*, const unsigned char*, unsigned) ABSENT
jpeg_error_mgr* jpeg_std_error(jpeg_error_mgr*) ABSENT
void jpeg_CreateCompress(j_compress_ptr, int, size_t) ABSENT
void jpeg_set_defaults(j_compress_ptr) ABSENT
void jpeg_set_quality(j_compress_ptr, int, boolean) ABSENT
void jpeg_start_compress(j_compress_ptr, boolean) ABSENT
JDIMENSION jpeg_write_scanlines(j_compress_ptr, JSAMPARRAY, JDIMENSION) ABSENT
void jpeg_finish_compress(j_compress_ptr) ABSENT
void jpeg_destroy_compress(j_compress_ptr) ABSENT
}
namespace libyuv {
int RAWToJ420(const uint8_t*, int, uint8_t*, int, uint8_t*, int, uint8_t*, int, int, int) ABSENT
}
