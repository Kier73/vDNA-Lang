/*
 * vDNA-Lang Stage 4 Native Multi-Tile Zero-Import WASM / C11 Implementation (v0.4.1)
 *
 * Compiles cleanly to:
 *   1. Zero-import wasm32:
 *      clang --target=wasm32 -O2 -std=c11 -Wall -Wextra -Werror \
 *            -ffreestanding -fno-builtin -nostdlib -c vdna_multitile_v4.c -o vdna_multitile_v4.o
 *      wasm-ld --no-entry --export=vdna_mt_in_buf_ptr --export=vdna_mt_raw_buf_ptr \
 *              --export=vdna_mt_out_vec_ptr --export=vdna_mt_result_ptr \
 *              --export=vdna_mt_max_in_bytes --export=vdna_mt_rs_encode_raw_buf \
 *              --export=vdna_mt_exec_rs_buf --export=vdna_mt_rs_decode_block_check \
 *              vdna_multitile_v4.o -o vdna_multitile_v4.wasm
 *   2. Native zero-float x86_64/aarch64/riscv64 object linked into CLI/tests.
 */
#include "vdna_multitile_v4.h"

/* ================= Freestanding FIPS 180-4 SHA-256 (0 imports) ================= */
typedef struct {
    uint32_t st[8];
    uint64_t total;
    uint32_t blen;
    uint8_t  buf[64];
} mt_sha256_t;

static const uint32_t MT_SHA256_K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static inline uint32_t mt_rotr32(uint32_t x, uint32_t r) {
    return (x >> r) | (x << (32u - r));
}

static void mt_sha256_compress(uint32_t st[8], const uint8_t blk[64]) {
    uint32_t w[64];
    for (uint32_t i = 0; i < 16u; ++i) {
        w[i] = ((uint32_t)blk[i * 4u] << 24) | ((uint32_t)blk[i * 4u + 1u] << 16) |
               ((uint32_t)blk[i * 4u + 2u] << 8) | (uint32_t)blk[i * 4u + 3u];
    }
    for (uint32_t i = 16u; i < 64u; ++i) {
        uint32_t s0 = mt_rotr32(w[i - 15u], 7u) ^ mt_rotr32(w[i - 15u], 18u) ^ (w[i - 15u] >> 3);
        uint32_t s1 = mt_rotr32(w[i - 2u], 17u) ^ mt_rotr32(w[i - 2u], 19u) ^ (w[i - 2u] >> 10);
        w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
    }
    uint32_t a = st[0], b = st[1], c = st[2], d = st[3];
    uint32_t e = st[4], f = st[5], g = st[6], h = st[7];
    for (uint32_t i = 0; i < 64u; ++i) {
        uint32_t S1 = mt_rotr32(e, 6u) ^ mt_rotr32(e, 11u) ^ mt_rotr32(e, 25u);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + S1 + ch + MT_SHA256_K[i] + w[i];
        uint32_t S0 = mt_rotr32(a, 2u) ^ mt_rotr32(a, 13u) ^ mt_rotr32(a, 22u);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    st[0] += a; st[1] += b; st[2] += c; st[3] += d;
    st[4] += e; st[5] += f; st[6] += g; st[7] += h;
}

static void mt_sha256_init(mt_sha256_t *ctx) {
    ctx->st[0] = 0x6a09e667u; ctx->st[1] = 0xbb67ae85u;
    ctx->st[2] = 0x3c6ef372u; ctx->st[3] = 0xa54ff53au;
    ctx->st[4] = 0x510e527fu; ctx->st[5] = 0x9b05688cu;
    ctx->st[6] = 0x1f83d9abu; ctx->st[7] = 0x5be0cd19u;
    ctx->total = 0ULL;
    ctx->blen = 0u;
}

static void mt_sha256_update(mt_sha256_t *ctx, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        ctx->buf[ctx->blen++] = data[i];
        ctx->total += 1ULL;
        if (ctx->blen == 64u) {
            mt_sha256_compress(ctx->st, ctx->buf);
            ctx->blen = 0u;
        }
    }
}

static void mt_sha256_final(mt_sha256_t *ctx, uint8_t out[32]) {
    uint64_t bits = ctx->total * 8ULL;
    uint8_t pad = 0x80u;
    mt_sha256_update(ctx, &pad, 1u);
    uint8_t z = 0u;
    while (ctx->blen != 56u) {
        mt_sha256_update(ctx, &z, 1u);
    }
    uint8_t len_be[8];
    vdna_mt_wr_be32(len_be, (uint32_t)(bits >> 32));
    vdna_mt_wr_be32(len_be + 4, (uint32_t)(bits & 0xFFFFFFFFULL));
    mt_sha256_update(ctx, len_be, 8u);
    for (uint32_t i = 0; i < 8u; ++i) {
        vdna_mt_wr_be32(out + i * 4u, ctx->st[i]);
    }
}

/* ================= Reed-Solomon RS(32,28) over GF(2^8) ================= */
void vdna_mt_rs32_28_encode_block(const uint8_t msg[28], uint8_t out32[32]) {
    uint8_t g[5] = {1u, 0u, 0u, 0u, 0u};
    for (int j = 0; j < 4; ++j) {
        uint8_t aj = VDNA_GF_EXP[j];
        for (int k = j + 1; k >= 1; --k) {
            g[k] = (uint8_t)(g[k] ^ vdna_mt_gf256_mul(g[k - 1], aj));
        }
    }
    uint8_t rem[4] = {0u, 0u, 0u, 0u};
    for (int i = 0; i < 28; ++i) {
        uint8_t fb = (uint8_t)(msg[i] ^ rem[0]);
        rem[0] = (uint8_t)(rem[1] ^ vdna_mt_gf256_mul(g[1], fb));
        rem[1] = (uint8_t)(rem[2] ^ vdna_mt_gf256_mul(g[2], fb));
        rem[2] = (uint8_t)(rem[3] ^ vdna_mt_gf256_mul(g[3], fb));
        rem[3] = vdna_mt_gf256_mul(g[4], fb);
    }
    vdna_mt_copy(out32, msg, 28u);
    vdna_mt_copy(out32 + 28u, rem, 4u);
}

int32_t vdna_mt_rs32_28_decode_block(const uint8_t in32[32], uint8_t out28[28]) {
    uint8_t r[32];
    vdna_mt_copy(r, in32, 32u);
    uint8_t synd[4] = {0u, 0u, 0u, 0u};
    for (int j = 0; j < 4; ++j) {
        uint8_t aj = VDNA_GF_EXP[j], val = 0u;
        for (int k = 0; k < 32; ++k) {
            val = (uint8_t)(vdna_mt_gf256_mul(val, aj) ^ r[k]);
        }
        synd[j] = val;
    }
    if ((synd[0] | synd[1] | synd[2] | synd[3]) == 0u) {
        vdna_mt_copy(out28, r, 28u);
        return 0;
    }
    /* Single-byte error path */
    if (synd[0] != 0u) {
        uint8_t x1 = vdna_mt_gf256_mul(synd[1], vdna_mt_gf256_inv(synd[0]));
        if (x1 != 0u &&
            vdna_mt_gf256_mul(synd[1], x1) == synd[2] &&
            vdna_mt_gf256_mul(synd[2], x1) == synd[3]) {
            uint8_t p = VDNA_GF_LOG[x1];
            if (p < 32u) {
                r[31u - p] = (uint8_t)(r[31u - p] ^ synd[0]);
                vdna_mt_copy(out28, r, 28u);
                return 1;
            }
        }
    }
    /* Two-byte error path (PGZ exact 2x2 determinant) */
    uint8_t det = (uint8_t)(vdna_mt_gf256_mul(synd[0], synd[2]) ^ vdna_mt_gf256_mul(synd[1], synd[1]));
    if (det == 0u) return -1;
    uint8_t inv_det = vdna_mt_gf256_inv(det);
    uint8_t l2 = vdna_mt_gf256_mul(
        (uint8_t)(vdna_mt_gf256_mul(synd[2], synd[2]) ^ vdna_mt_gf256_mul(synd[1], synd[3])),
        inv_det
    );
    uint8_t l1 = vdna_mt_gf256_mul(
        (uint8_t)(vdna_mt_gf256_mul(synd[0], synd[3]) ^ vdna_mt_gf256_mul(synd[1], synd[2])),
        inv_det
    );
    if (l2 == 0u) return -1;
    int roots[4];
    int nr = 0;
    for (int p = 0; p < 32; ++p) {
        uint8_t xi = VDNA_GF_EXP[(255 - p) % 255];
        uint8_t ev = (uint8_t)(1u ^ vdna_mt_gf256_mul(l1, xi) ^ vdna_mt_gf256_mul(l2, vdna_mt_gf256_mul(xi, xi)));
        if (ev == 0u && nr < 4) roots[nr++] = p;
    }
    if (nr != 2) return -1;
    uint8_t X1 = VDNA_GF_EXP[roots[0]];
    uint8_t X2 = VDNA_GF_EXP[roots[1]];
    uint8_t denom = (uint8_t)(X1 ^ X2);
    if (denom == 0u) return -1;
    uint8_t Y2 = vdna_mt_gf256_mul((uint8_t)(vdna_mt_gf256_mul(synd[0], X1) ^ synd[1]), vdna_mt_gf256_inv(denom));
    uint8_t Y1 = (uint8_t)(synd[0] ^ Y2);
    r[31 - roots[0]] = (uint8_t)(r[31 - roots[0]] ^ Y1);
    r[31 - roots[1]] = (uint8_t)(r[31 - roots[1]] ^ Y2);
    /* Fail-closed re-verification of all 4 syndromes */
    for (int j = 0; j < 4; ++j) {
        uint8_t aj = VDNA_GF_EXP[j], val = 0u;
        for (int k = 0; k < 32; ++k) {
            val = (uint8_t)(vdna_mt_gf256_mul(val, aj) ^ r[k]);
        }
        if (val != 0u) return -1;
    }
    vdna_mt_copy(out28, r, 28u);
    return 2;
}

/* ================= Static Zero-Malloc Multi-Tile Scratch Arenas ================= */
static uint8_t          g_rs_in_buf[VDNA_MT_MAX_RS_BYTES];
static uint8_t          g_raw_decoded_buf[VDNA_MT_MAX_RS_BLOCKS * VDNA_MT_RS_K];
static int32_t          g_out_vec[VDNA_MT_MAX_WIDTH];
static vdna_mt_result_t g_last_result;

static uint64_t mt_compute_energy_u64(const int32_t *vec, uint32_t width) {
    uint64_t acc = 0ULL;
    for (uint32_t i = 0; i < width; ++i) {
        int64_t v = (int64_t)vec[i];
        acc += (uint64_t)(v * v);
    }
    return acc;
}

static uint32_t mt_is_power_of_two(uint32_t w) {
    return (w > 0u) && ((w & (w - 1u)) == 0u);
}

/* Deterministic zero-float per-slot weight/bias generator for Q16 affine streaming tiles */
static int32_t mt_slot_weight_q16(uint32_t seed, uint32_t slot_idx, int32_t base_scale) {
    uint64_t h = vdna_mt_fmix64(((uint64_t)seed << 32) ^ (uint64_t)slot_idx ^ 0x51A7E2026ULL);
    int32_t jitter = (int32_t)((int64_t)(h & 0x1FFFULL) - 4096LL); /* [-4096, +4095] in Q16.16 */
    return vdna_mt_q16_add_sat((int64_t)base_scale, (int64_t)jitter);
}

static int32_t mt_slot_bias_q16(uint32_t seed, uint32_t slot_idx, int32_t base_bias) {
    uint64_t h = vdna_mt_fmix64(((uint64_t)seed << 32) ^ ((uint64_t)slot_idx * 0x9E3779B9ULL) ^ 0xB1A52026ULL);
    int32_t jitter = (int32_t)((int64_t)(h & 0x7FFULL) - 1024LL);
    return vdna_mt_q16_add_sat((int64_t)base_bias, (int64_t)jitter);
}

/* Exact multi-tile streaming stage execution (explicit 32-slot tile registers + cross-tile carry) */
static uint32_t mt_run_stage(
    int32_t *vec,
    uint32_t width,
    const vdna_mt_stage_t *st,
    uint8_t *fL,
    uint8_t *fR,
    uint64_t *lineage
) {
    uint32_t tiles = (width + VDNA_MT_TILE_WIDTH - 1u) / VDNA_MT_TILE_WIDTH;

    if (st->opcode == VDNA_MT_OP_Q16_AFFINE) {
        int32_t tile_reg[VDNA_MT_TILE_WIDTH];
        for (uint32_t t = 0; t < tiles; ++t) {
            uint32_t base = t * VDNA_MT_TILE_WIDTH;
            uint32_t tlen = (base + VDNA_MT_TILE_WIDTH <= width) ? VDNA_MT_TILE_WIDTH : (width - base);
            for (uint32_t s = 0; s < tlen; ++s) {
                tile_reg[s] = vec[base + s];
            }
            for (uint32_t s = 0; s < tlen; ++s) {
                uint32_t idx = base + s;
                int32_t w = mt_slot_weight_q16(st->seed, idx, st->param0);
                int32_t b = mt_slot_bias_q16(st->seed, idx, st->param1);
                int32_t prod = vdna_mt_q16_mul_tie_even((int64_t)w, (int64_t)tile_reg[s]);
                tile_reg[s] = vdna_mt_q16_add_sat((int64_t)prod, (int64_t)b);
            }
            for (uint32_t s = 0; s < tlen; ++s) {
                vec[base + s] = tile_reg[s];
            }
            *lineage = vdna_mt_fmix64(*lineage ^ ((uint64_t)t << 32) ^ (uint64_t)(uint32_t)tile_reg[0] ^ (uint64_t)(uint32_t)tile_reg[tlen - 1u]);
        }
        return VDNA_MT_OK;
    }

    if (st->opcode == VDNA_MT_OP_SYLVESTER_FWHT) {
        if (!mt_is_power_of_two(width)) {
            return VDNA_MT_ERR_NOT_POW2;
        }
        /* Intra-tile butterflies (stride < 32) then inter-tile streaming butterflies (stride >= 32) */
        for (uint32_t len = 1u; len < width; len <<= 1) {
            uint32_t step = len << 1;
            for (uint32_t i = 0; i < width; i += step) {
                for (uint32_t j = 0; j < len; ++j) {
                    int64_t u = (int64_t)vec[i + j];
                    int64_t v = (int64_t)vec[i + j + len];
                    vec[i + j]       = vdna_mt_q16_add_sat(u, v);
                    vec[i + j + len] = vdna_mt_q16_add_sat(u, -v);
                }
            }
        }
        if (st->param0 > 0) {
            /* Optional exact arithmetic shift normalization (e.g. shift by log2(W)/2) */
            uint32_t sh = (uint32_t)st->param0;
            if (sh > 30u) sh = 30u;
            for (uint32_t i = 0; i < width; ++i) {
                vec[i] = (int32_t)((int64_t)vec[i] >> sh);
            }
        }
        *lineage = vdna_mt_fmix64(*lineage ^ 0xF007F007ULL ^ (uint64_t)width ^ (uint64_t)(uint32_t)vec[0]);
        return VDNA_MT_OK;
    }

    if (st->opcode == VDNA_MT_OP_TILE_CARRY_CONV) {
        /* Exact cross-tile carry register: carry_prev starts at vec[width - 1] (circular wrap) */
        int32_t tile_reg[VDNA_MT_TILE_WIDTH];
        int32_t carry_prev = vec[width - 1u];
        int32_t alpha = st->param0;
        int32_t beta  = st->param1;
        for (uint32_t t = 0; t < tiles; ++t) {
            uint32_t base = t * VDNA_MT_TILE_WIDTH;
            uint32_t tlen = (base + VDNA_MT_TILE_WIDTH <= width) ? VDNA_MT_TILE_WIDTH : (width - base);
            int32_t prev_val = carry_prev;
            int32_t next_carry = vec[base + tlen - 1u];
            for (uint32_t s = 0; s < tlen; ++s) {
                int32_t cur = vec[base + s];
                int32_t p0 = vdna_mt_q16_mul_tie_even((int64_t)alpha, (int64_t)cur);
                int32_t p1 = vdna_mt_q16_mul_tie_even((int64_t)beta, (int64_t)prev_val);
                tile_reg[s] = vdna_mt_q16_add_sat((int64_t)p0, (int64_t)p1);
                prev_val = cur;
            }
            for (uint32_t s = 0; s < tlen; ++s) {
                vec[base + s] = tile_reg[s];
            }
            carry_prev = next_carry;
            *lineage = vdna_mt_fmix64(*lineage ^ ((uint64_t)t << 16) ^ (uint64_t)(uint32_t)carry_prev);
        }
        return VDNA_MT_OK;
    }

    if (st->opcode == VDNA_MT_OP_TERNARY_MIX) {
        /* 32-slot tiled ternary {-1,0,+1} mixer with cross-tile accumulation carry */
        int32_t tile_reg[VDNA_MT_TILE_WIDTH];
        int64_t cross_carry = (int64_t)st->param1;
        for (uint32_t t = 0; t < tiles; ++t) {
            uint32_t base = t * VDNA_MT_TILE_WIDTH;
            uint32_t tlen = (base + VDNA_MT_TILE_WIDTH <= width) ? VDNA_MT_TILE_WIDTH : (width - base);
            for (uint32_t s = 0; s < tlen; ++s) {
                uint64_t h = vdna_mt_fmix64(((uint64_t)st->seed << 32) ^ ((uint64_t)t << 8) ^ (uint64_t)s);
                int64_t acc = cross_carry;
                for (uint32_t k = 0; k < 4u; ++k) {
                    uint32_t code = (uint32_t)((h >> (k * 2u)) & 3u);
                    uint32_t src_s = (s + k) % tlen;
                    int64_t xv = (int64_t)vec[base + src_s];
                    if (code == 1u) acc += xv;
                    else if (code == 3u) acc -= xv;
                }
                if (st->param0 > 0) {
                    uint32_t sh = (uint32_t)st->param0;
                    if (sh > 16u) sh = 16u;
                    acc >>= sh;
                }
                tile_reg[s] = vdna_mt_q16_add_sat(acc, 0LL);
            }
            for (uint32_t s = 0; s < tlen; ++s) {
                vec[base + s] = tile_reg[s];
            }
            cross_carry = (int64_t)(tile_reg[tlen - 1u] >> 4);
            *lineage = vdna_mt_fmix64(*lineage ^ 0x7E124A11ULL ^ (uint64_t)(uint32_t)tile_reg[0]);
        }
        return VDNA_MT_OK;
    }

    if (st->opcode == VDNA_MT_OP_FEISTEL_2I_SEAL) {
        /* Reversible 2I-Feistel tile-carry holonomy seal over every 32-slot tile */
        for (uint32_t t = 0; t < tiles; ++t) {
            uint32_t base = t * VDNA_MT_TILE_WIDTH;
            uint32_t tlen = (base + VDNA_MT_TILE_WIDTH <= width) ? VDNA_MT_TILE_WIDTH : (width - base);
            uint32_t tile_fold = st->seed ^ (t * 0x9E3779B9u) ^ (uint32_t)st->param0;
            for (uint32_t s = 0; s < tlen; ++s) {
                tile_fold ^= (uint32_t)vec[base + s] + 0x9E3779B9u + (tile_fold << 6) + (tile_fold >> 2);
            }
            vdna_mt_feistel_fwd(fL, fR, tile_fold);
            *lineage = vdna_mt_fmix64(*lineage ^ ((uint64_t)(*fL) << 8) ^ (uint64_t)(*fR) ^ (uint64_t)tile_fold);
        }
        return VDNA_MT_OK;
    }

    return VDNA_MT_ERR_BAD_OPCODE;
}

uint32_t vdna_mt_execute_rs_stream(
    const uint8_t *rs_stream,
    uint32_t rs_stream_bytes,
    uint32_t raw_len,
    int32_t *out_vec,
    uint32_t out_capacity,
    vdna_mt_result_t *res
) {
    vdna_mt_zero((uint8_t *)res, sizeof(*res));

    if (raw_len < VDNA_MT_HEADER_BYTES || raw_len > VDNA_MT_MAX_RAW_BYTES) {
        res->status = VDNA_MT_ERR_TRUNCATED;
        return res->status;
    }
    uint32_t expected_blocks = (raw_len + VDNA_MT_RS_K - 1u) / VDNA_MT_RS_K;
    if (expected_blocks == 0u || expected_blocks > VDNA_MT_MAX_RS_BLOCKS ||
        rs_stream_bytes < expected_blocks * VDNA_MT_RS_N) {
        res->status = VDNA_MT_ERR_TRUNCATED;
        return res->status;
    }

    res->rs_blocks_total = expected_blocks;
    uint32_t blocks_with_errs = 0u;
    uint32_t bytes_healed = 0u;
    uint32_t unhealable = 0u;

    /* 1. Live RS(32,28) decoding & bit-exact self-healing across every codeword block */
    for (uint32_t b = 0; b < expected_blocks; ++b) {
        int32_t healed = vdna_mt_rs32_28_decode_block(
            rs_stream + b * VDNA_MT_RS_N,
            g_raw_decoded_buf + b * VDNA_MT_RS_K
        );
        if (healed < 0) {
            unhealable += 1u;
        } else if (healed > 0) {
            blocks_with_errs += 1u;
            bytes_healed += (uint32_t)healed;
        }
    }
    res->rs_blocks_with_errors = blocks_with_errs;
    res->rs_bytes_healed = bytes_healed;
    res->rs_unhealable_blocks = unhealable;

    if (unhealable > 0u) {
        res->status = VDNA_MT_ERR_UNHEALABLE_ECC;
        return res->status;
    }

    /* 2. Parse healed header (24 bytes) */
    const uint8_t *hdr = g_raw_decoded_buf;
    if (hdr[0] != VDNA_MT_MAGIC_0 || hdr[1] != VDNA_MT_MAGIC_1 ||
        hdr[2] != VDNA_MT_MAGIC_2 || hdr[3] != VDNA_MT_MAGIC_3 ||
        vdna_mt_rd_u16(hdr + 4) != VDNA_MT_VERSION) {
        res->status = VDNA_MT_ERR_BAD_MAGIC;
        return res->status;
    }
    uint32_t width = vdna_mt_rd_u32(hdr + 8);
    uint32_t num_stages = vdna_mt_rd_u32(hdr + 12);
    uint32_t payload_bytes = vdna_mt_rd_u32(hdr + 16);
    uint8_t fL = (uint8_t)(hdr[20] % 120u);
    uint8_t fR = (uint8_t)(hdr[21] % 120u);

    if (width == 0u || width > VDNA_MT_MAX_WIDTH || width > out_capacity) {
        res->status = VDNA_MT_ERR_BAD_WIDTH;
        return res->status;
    }
    if (num_stages == 0u || num_stages > VDNA_MT_MAX_STAGES) {
        res->status = VDNA_MT_ERR_BAD_STAGES;
        return res->status;
    }
    uint32_t needed_bytes = VDNA_MT_HEADER_BYTES + num_stages * VDNA_MT_STAGE_DESC_BYTES + width * 4u;
    if (payload_bytes != needed_bytes || needed_bytes > raw_len) {
        res->status = VDNA_MT_ERR_TRUNCATED;
        return res->status;
    }

    /* 3. Unpack stage table and input vector */
    vdna_mt_stage_t stages[VDNA_MT_MAX_STAGES];
    uint32_t off = VDNA_MT_HEADER_BYTES;
    for (uint32_t s = 0; s < num_stages; ++s) {
        stages[s].opcode = vdna_mt_rd_u32(g_raw_decoded_buf + off);
        stages[s].param0 = (int32_t)vdna_mt_rd_u32(g_raw_decoded_buf + off + 4u);
        stages[s].param1 = (int32_t)vdna_mt_rd_u32(g_raw_decoded_buf + off + 8u);
        stages[s].seed   = vdna_mt_rd_u32(g_raw_decoded_buf + off + 12u);
        off += VDNA_MT_STAGE_DESC_BYTES;
    }
    for (uint32_t i = 0; i < width; ++i) {
        out_vec[i] = (int32_t)vdna_mt_rd_u32(g_raw_decoded_buf + off + i * 4u);
    }

    uint64_t energy_in = mt_compute_energy_u64(out_vec, width);
    uint64_t lineage = 0x564D543430343156ULL; /* "VMT4041V" */
    uint32_t tile_count = (width + VDNA_MT_TILE_WIDTH - 1u) / VDNA_MT_TILE_WIDTH;

    /* 4. Execute all multi-tile stages in one streaming pass */
    for (uint32_t s = 0; s < num_stages; ++s) {
        uint32_t rc = mt_run_stage(out_vec, width, &stages[s], &fL, &fR, &lineage);
        if (rc != VDNA_MT_OK) {
            res->status = rc;
            res->width = width;
            res->tile_count = tile_count;
            res->stages_executed = s;
            return rc;
        }
    }

    uint64_t energy_out = mt_compute_energy_u64(out_vec, width);
    lineage = vdna_mt_fmix64(lineage ^ energy_in ^ energy_out ^ ((uint64_t)fL << 8) ^ (uint64_t)fR);

    /* 5. Domain-separated canonical SHA-256 seal */
    static const uint8_t DOMAIN_TAG[18] = {
        'v','d','n','a','.','m','u','l','t','i','t','i','l','e','.','v','4',0u
    };
    mt_sha256_t sha;
    mt_sha256_init(&sha);
    mt_sha256_update(&sha, DOMAIN_TAG, 18u);
    uint8_t meta[14];
    vdna_mt_wr_u32(meta, width);
    vdna_mt_wr_u32(meta + 4u, tile_count);
    vdna_mt_wr_u32(meta + 8u, num_stages);
    meta[12] = fL;
    meta[13] = fR;
    mt_sha256_update(&sha, meta, 14u);
    uint8_t lane_le[4];
    for (uint32_t i = 0; i < width; ++i) {
        vdna_mt_wr_u32(lane_le, (uint32_t)out_vec[i]);
        mt_sha256_update(&sha, lane_le, 4u);
    }
    mt_sha256_final(&sha, res->output_sha256);

    res->status = VDNA_MT_OK;
    res->width = width;
    res->tile_count = tile_count;
    res->stages_executed = num_stages;
    res->feistel_L = (uint32_t)fL;
    res->feistel_R = (uint32_t)fR;
    res->energy_in_lo = (uint32_t)(energy_in & 0xFFFFFFFFULL);
    res->energy_in_hi = (uint32_t)(energy_in >> 32);
    res->energy_out_lo = (uint32_t)(energy_out & 0xFFFFFFFFULL);
    res->energy_out_hi = (uint32_t)(energy_out >> 32);
    res->lineage_lo = (uint32_t)(lineage & 0xFFFFFFFFULL);
    res->lineage_hi = (uint32_t)(lineage >> 32);
    return VDNA_MT_OK;
}

/* ================= Zero-Import WASM Linear-Memory Exports ================= */
#ifdef __wasm__
#define VDNA_WASM_EXPORT(name) __attribute__((export_name(name)))
#else
#define VDNA_WASM_EXPORT(name)
#endif

VDNA_WASM_EXPORT("vdna_mt_in_buf_ptr")
uint32_t vdna_mt_in_buf_ptr(void) {
    return (uint32_t)(uintptr_t)&g_rs_in_buf[0];
}

VDNA_WASM_EXPORT("vdna_mt_raw_buf_ptr")
uint32_t vdna_mt_raw_buf_ptr(void) {
    return (uint32_t)(uintptr_t)&g_raw_decoded_buf[0];
}

VDNA_WASM_EXPORT("vdna_mt_out_vec_ptr")
uint32_t vdna_mt_out_vec_ptr(void) {
    return (uint32_t)(uintptr_t)&g_out_vec[0];
}

VDNA_WASM_EXPORT("vdna_mt_result_ptr")
uint32_t vdna_mt_result_ptr(void) {
    return (uint32_t)(uintptr_t)&g_last_result;
}

VDNA_WASM_EXPORT("vdna_mt_max_in_bytes")
uint32_t vdna_mt_max_in_bytes(void) {
    return (uint32_t)VDNA_MT_MAX_RS_BYTES;
}

VDNA_WASM_EXPORT("vdna_mt_rs_encode_raw_buf")
uint32_t vdna_mt_rs_encode_raw_buf(uint32_t raw_len) {
    if (raw_len == 0u || raw_len > VDNA_MT_MAX_RAW_BYTES) return 0u;
    uint32_t blocks = (raw_len + VDNA_MT_RS_K - 1u) / VDNA_MT_RS_K;
    uint32_t padded = blocks * VDNA_MT_RS_K;
    for (uint32_t i = raw_len; i < padded; ++i) {
        g_raw_decoded_buf[i] = 0u;
    }
    for (uint32_t b = 0; b < blocks; ++b) {
        vdna_mt_rs32_28_encode_block(
            g_raw_decoded_buf + b * VDNA_MT_RS_K,
            g_rs_in_buf + b * VDNA_MT_RS_N
        );
    }
    return blocks * VDNA_MT_RS_N;
}

VDNA_WASM_EXPORT("vdna_mt_exec_rs_buf")
uint32_t vdna_mt_exec_rs_buf(uint32_t rs_stream_bytes, uint32_t raw_len) {
    return vdna_mt_execute_rs_stream(
        g_rs_in_buf,
        rs_stream_bytes,
        raw_len,
        g_out_vec,
        VDNA_MT_MAX_WIDTH,
        &g_last_result
    );
}

VDNA_WASM_EXPORT("vdna_mt_rs_decode_block_check")
int32_t vdna_mt_rs_decode_block_check(uint32_t block_index) {
    if (block_index >= VDNA_MT_MAX_RS_BLOCKS) return -1;
    uint8_t tmp[28];
    return vdna_mt_rs32_28_decode_block(g_rs_in_buf + block_index * VDNA_MT_RS_N, tmp);
}
