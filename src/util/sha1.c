#include "util.h"

#include <string.h>

#define RL_SHA1_ROTL(x, n) (((x) << (n)) | ((x) >> (32u - (n))))

typedef struct {
    uint32_t a, b, c, d, e;
} rl_sha1_work;

static void rl_sha1_block(uint32_t state[5], const unsigned char block[64]) {
    uint32_t w[80];
    uint32_t a, b, c, d, e, f, k, temp;
    size_t i;
    for (i = 0u; i < 16u; ++i)
        w[i] = (uint32_t)block[i * 4u] << 24 | (uint32_t)block[i * 4u + 1u] << 16
             | (uint32_t)block[i * 4u + 2u] << 8 | (uint32_t)block[i * 4u + 3u];
    for (i = 16u; i < 80u; ++i)
        w[i] = RL_SHA1_ROTL(w[i - 3u] ^ w[i - 8u] ^ w[i - 14u] ^ w[i - 16u], 1u);
    a = state[0]; b = state[1]; c = state[2]; d = state[3]; e = state[4];
    for (i = 0u; i < 80u; ++i) {
        if (i < 20u) { f = (b & c) | ((~b) & d); k = 0x5a827999u; }
        else if (i < 40u) { f = b ^ c ^ d; k = 0x6ed9eba1u; }
        else if (i < 60u) { f = (b & c) | (b & d) | (c & d); k = 0x8f1bbcdcu; }
        else { f = b ^ c ^ d; k = 0xca62c1d6u; }
        temp = RL_SHA1_ROTL(a, 5u) + f + e + k + w[i];
        e = d; d = c; c = RL_SHA1_ROTL(b, 30u); b = a; a = temp;
    }
    state[0] += a; state[1] += b; state[2] += c; state[3] += d; state[4] += e;
}

void rl_sha1_init(rl_sha1_ctx *ctx) {
    if (!ctx) return;
    ctx->state[0] = 0x67452301u; ctx->state[1] = 0xefcdab89u;
    ctx->state[2] = 0x98badcfeu; ctx->state[3] = 0x10325476u;
    ctx->state[4] = 0xc3d2e1f0u;
    ctx->bits = 0u;
    ctx->used = 0u;
}

void rl_sha1_update(rl_sha1_ctx *ctx, const void *data, size_t length) {
    const unsigned char *input = (const unsigned char *)data;
    if (!ctx || (!input && length)) return;
    ctx->bits += (uint64_t)length * 8u;
    while (length > 0u) {
        size_t take = 64u - ctx->used;
        if (take > length) take = length;
        memcpy(ctx->block + ctx->used, input, take);
        ctx->used += take;
        input += take;
        length -= take;
        if (ctx->used == 64u) {
            rl_sha1_block(ctx->state, ctx->block);
            ctx->used = 0u;
        }
    }
}

void rl_sha1_final(rl_sha1_ctx *ctx, char out[41]) {
    static const char hex[] = "0123456789abcdef";
    unsigned char pad = 0x80u, zero = 0u;
    uint64_t bits;
    unsigned char length_bytes[8];
    size_t i;
    if (!ctx || !out) return;
    bits = ctx->bits;
    for (i = 0u; i < 8u; ++i)
        length_bytes[i] = (unsigned char)(bits >> (56u - 8u * i));
    rl_sha1_update(ctx, &pad, 1u);
    while (ctx->used != 56u) rl_sha1_update(ctx, &zero, 1u);
    ctx->bits = bits; /* the padding must not change the recorded length */
    rl_sha1_update(ctx, length_bytes, 8u);
    for (i = 0u; i < 5u; ++i) {
        uint32_t value = ctx->state[i];
        size_t k;
        for (k = 0u; k < 4u; ++k) {
            out[i * 8u + k * 2u] = hex[(value >> (28u - 8u * k)) & 0xFu];
            out[i * 8u + k * 2u + 1u] = hex[(value >> (24u - 8u * k)) & 0xFu];
        }
    }
    out[40] = '\0';
}
