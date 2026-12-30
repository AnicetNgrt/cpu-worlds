#pragma once
// The five OpenSSL calls that game/places/controls/places.cpp uses, for SHA-256 only, under names of their own.
#include <cstdint>
#include <cstring>
struct ftl_EVP_MD_CTX { uint32_t h[8]; uint64_t size; unsigned held; uint8_t part[64]; };
inline ftl_EVP_MD_CTX* ftl_EVP_MD_CTX_new() { return new ftl_EVP_MD_CTX(); }
inline void ftl_EVP_MD_CTX_free(ftl_EVP_MD_CTX* c) { delete c; }
inline int ftl_EVP_sha256() { return 0; }
inline int ftl_EVP_DigestInit_ex(ftl_EVP_MD_CTX* c, int, void*) {
    static const uint32_t first[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::memcpy(c->h, first, 32), c->size = c->held = 0;
    return 1;
}
inline void ftl_evp_block(ftl_EVP_MD_CTX* c, const uint8_t* p) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    const auto turn = [](uint32_t v, int n) { return v >> n | v << (32 - n); };
    uint32_t w[64], s[8];
    for (int i = 0; i < 16; ++i) std::memcpy(&w[i], p + 4 * i, 4), w[i] = __builtin_bswap32(w[i]);
    for (int i = 16; i < 64; ++i)
        w[i] = w[i - 16] + w[i - 7] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
    std::memcpy(s, c->h, 32);
    for (int i = 0; i < 64; ++i) {
        const uint32_t a = s[7] + (turn(s[4], 6) ^ turn(s[4], 11) ^ turn(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + k[i] + w[i];
        const uint32_t b = (turn(s[0], 2) ^ turn(s[0], 13) ^ turn(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        for (int j = 7; j > 0; --j) s[j] = s[j - 1];
        s[4] += a, s[0] = a + b;
    }
    for (int i = 0; i < 8; ++i) c->h[i] += s[i];
}
inline int ftl_EVP_DigestUpdate(ftl_EVP_MD_CTX* c, const void* data, size_t n) {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    c->size += n;
    if (c->held) {
        const size_t m = n < 64 - c->held ? n : 64 - c->held;
        std::memcpy(c->part + c->held, p, m), c->held += unsigned(m), p += m, n -= m;
        if (c->held < 64) return 1;
        ftl_evp_block(c, c->part), c->held = 0;
    }
    for (; n >= 64; p += 64, n -= 64) ftl_evp_block(c, p);
    std::memcpy(c->part, p, n), c->held = unsigned(n);
    return 1;
}
inline int ftl_EVP_DigestFinal_ex(ftl_EVP_MD_CTX* c, unsigned char* out, unsigned* n) {
    const uint64_t bits = __builtin_bswap64(c->size * 8);
    static const uint8_t pad[64] = {0x80};
    ftl_EVP_DigestUpdate(c, pad, c->held < 56 ? 56 - c->held : 120 - c->held);
    ftl_EVP_DigestUpdate(c, &bits, 8);
    for (int i = 0; i < 8; ++i) { const uint32_t v = __builtin_bswap32(c->h[i]); std::memcpy(out + 4 * i, &v, 4); }
    *n = 32;
    return 1;
}
