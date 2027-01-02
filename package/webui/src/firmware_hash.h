// Internal digest routines for FIT payloads, fwtool trailers and UBI readback.
#pragma once
typedef unsigned char byte;
static uint32_t be32(const byte *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
static void put32(byte *p, uint32_t x) {
    for (int i = 3; i >= 0; i--) {
        p[i] = x;
        x >>= 8;
    }
}

// fwtool stores the running remainder. FIT crc32 applies the final complement.
static uint32_t crc_running(const byte *p, size_t len) {
    uint32_t table[256], crc = UINT32_MAX;
    for (unsigned i = 0; i < 256; i++) {
        uint32_t r = i;
        for (int j = 0; j < 8; j++)
            r = (r >> 1) ^ ((r & 1) ? 0xedb88320u : 0);
        table[i] = r;
    }
    while (len--)
        crc = (crc >> 8) ^ table[(crc ^ *p++) & 255];
    return crc;
}
static uint32_t ror(uint32_t x, unsigned n) { return x >> n | x << (32 - n); }
static void sha1_block(uint32_t *h, const byte *p) {
    uint32_t w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 16; i++)
        w[i] = be32(p + 4 * i);
    for (int i = 16; i < 80; i++)
        w[i] = ror(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 31);
    for (int i = 0; i < 80; i++) {
        uint32_t f;
        if (i < 20)
            f = ((b & c) | (~b & d)) + 0x5a827999;
        else if (i < 40)
            f = (b ^ c ^ d) + 0x6ed9eba1;
        else if (i < 60)
            f = ((b & c) | (b & d) | (c & d)) + 0x8f1bbcdc;
        else
            f = (b ^ c ^ d) + 0xca62c1d6;
        uint32_t t = ror(a, 27) + f + e + w[i];
        e = d;
        d = c;
        c = ror(b, 2);
        b = a;
        a = t;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
}
static void sha256_block(uint32_t *state, const byte *p) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
        0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
        0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
        0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
        0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
        0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
        0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
        0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
        0xc67178f2};
    uint32_t w[64], a = state[0], b = state[1], c = state[2], d = state[3], e = state[4],
                    f = state[5], g = state[6], h = state[7];
    for (int i = 0; i < 16; i++)
        w[i] = be32(p + 4 * i);
    for (int i = 16; i < 64; i++) {
        uint32_t x = w[i - 15], y = w[i - 2];
        w[i] = w[i - 16] + (ror(x, 7) ^ ror(x, 18) ^ (x >> 3)) + w[i - 7] +
               (ror(y, 17) ^ ror(y, 19) ^ (y >> 10));
    }
    for (int i = 0; i < 64; i++) {
        uint32_t t = h + (ror(e, 6) ^ ror(e, 11) ^ ror(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
        uint32_t u = (ror(a, 2) ^ ror(a, 13) ^ ror(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g;
        g = f;
        f = e;
        e = d + t;
        d = c;
        c = b;
        b = a;
        a = t + u;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

// Both algorithms use the same padding. Every caller supplies the whole image.
static void digest(const byte *p, size_t len, bool sha1, byte *out) {
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                     0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    if (sha1)
        memcpy(h, (uint32_t[]){0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0}, 20);
    void (*block)(uint32_t *, const byte *) = sha1 ? sha1_block : sha256_block;
    size_t rem = len % 64;
    for (size_t i = 0; i < len - rem; i += 64)
        block(h, p + i);
    byte tail[128] = {0};
    memcpy(tail, p + len - rem, rem);
    tail[rem] = 128;
    size_t end = rem < 56 ? 64 : 128;
    uint64_t bits = (uint64_t)len * 8;
    put32(tail + end - 8, bits >> 32);
    put32(tail + end - 4, bits);
    block(h, tail);
    if (end == 128)
        block(h, tail + 64);
    for (int i = 0; i < (sha1 ? 5 : 8); i++)
        put32(out + i * 4, h[i]);
}
static void sha_hex(const byte *p, size_t len, char out[65]) {
    byte hash[32];
    digest(p, len, false, hash);
    for (int i = 0; i < 32; i++)
        snprintf(out + i * 2, 3, "%02x", hash[i]);
}

struct sha256_ctx {
    uint32_t h[8];
    byte buf[64];
    size_t used;
    uint64_t total;
};

static void sha256_init(struct sha256_ctx *c) {
    static const uint32_t iv[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                   0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(c->h, iv, sizeof(iv));
    c->used = 0;
    c->total = 0;
}

static void sha256_update(struct sha256_ctx *c, const byte *p, size_t len) {
    c->total += len;
    if (c->used) {
        size_t take = 64 - c->used;
        if (take > len)
            take = len;
        memcpy(c->buf + c->used, p, take);
        c->used += take;
        p += take;
        len -= take;
        if (c->used == 64) {
            sha256_block(c->h, c->buf);
            c->used = 0;
        }
    }
    while (len >= 64) {
        sha256_block(c->h, p);
        p += 64;
        len -= 64;
    }
    if (len) {
        memcpy(c->buf, p, len);
        c->used = len;
    }
}

static void sha256_final_hex(struct sha256_ctx *c, char out[65]) {
    byte tail[128] = {0};
    memcpy(tail, c->buf, c->used);
    tail[c->used] = 128;
    size_t end = c->used < 56 ? 64 : 128;
    uint64_t bits = c->total * 8;
    put32(tail + end - 8, bits >> 32);
    put32(tail + end - 4, bits);
    sha256_block(c->h, tail);
    if (end == 128)
        sha256_block(c->h, tail + 64);
    byte hash[32];
    for (int i = 0; i < 8; i++)
        put32(hash + i * 4, c->h[i]);
    for (int i = 0; i < 32; i++)
        snprintf(out + i * 2, 3, "%02x", hash[i]);
}
