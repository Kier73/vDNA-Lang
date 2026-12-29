/*
 * vDNA-Lang Stage 4 Native Multi-Tile Zero-Import WASM / C11 Runtime (v0.4.1)
 *
 * Breaks the legacy 32-slot single-tile ceiling by streaming arbitrarily wide
 * zero-float layers (W > 32, up to VDNA_MT_MAX_WIDTH = 2048 -> 64 tiles of 32 slots)
 * inside ONE freestanding zero-import WASM / C11 call with live RS(32,28)
 * byte-corruption decoding & bit-exact self-healing, reversible 2I-Feistel
 * tile-boundary carry state, exact Parseval-conserving Sylvester FWHT, and
 * canonical FIPS 180-4 SHA-256 output sealing.
 *
 * Strictly freestanding zero-float C11:
 *   - 0 floating-point types or instructions
 *   - 0 malloc / heap allocation
 *   - 0 libc / host imports when compiled to wasm32
 */
#ifndef VDNA_MULTITILE_V4_H
#define VDNA_MULTITILE_V4_H

#include <stddef.h>
#include <stdint.h>
#include "vdna_2i_tables.h"

#define VDNA_MT_MAGIC_0          ((uint8_t)'v')
#define VDNA_MT_MAGIC_1          ((uint8_t)'M')
#define VDNA_MT_MAGIC_2          ((uint8_t)'T')
#define VDNA_MT_MAGIC_3          ((uint8_t)'4')
#define VDNA_MT_VERSION          1u

#define VDNA_MT_TILE_WIDTH       32u
#define VDNA_MT_MAX_WIDTH        2048u
#define VDNA_MT_MAX_TILES        (VDNA_MT_MAX_WIDTH / VDNA_MT_TILE_WIDTH)
#define VDNA_MT_MAX_STAGES       16u
#define VDNA_MT_HEADER_BYTES     24u
#define VDNA_MT_STAGE_DESC_BYTES 16u

#define VDNA_MT_RS_N             32u
#define VDNA_MT_RS_K             28u
#define VDNA_MT_RS_T             2u
#define VDNA_MT_MAX_RAW_BYTES    (VDNA_MT_HEADER_BYTES + VDNA_MT_MAX_STAGES * VDNA_MT_STAGE_DESC_BYTES + VDNA_MT_MAX_WIDTH * 4u)
#define VDNA_MT_MAX_RS_BLOCKS    ((VDNA_MT_MAX_RAW_BYTES + VDNA_MT_RS_K - 1u) / VDNA_MT_RS_K)
#define VDNA_MT_MAX_RS_BYTES     (VDNA_MT_MAX_RS_BLOCKS * VDNA_MT_RS_N)

/* Multi-tile streaming transformation stage opcodes */
#define VDNA_MT_OP_Q16_AFFINE       1u /* y_i = q16_add_sat(q16_mul_te(scale_i, x_i), bias_i) across 32-slot tiles */
#define VDNA_MT_OP_SYLVESTER_FWHT   2u /* Exact in-place Sylvester FWHT (W power-of-2); Parseval: ||Hy||^2 = W ||x||^2 */
#define VDNA_MT_OP_TILE_CARRY_CONV  3u /* Cross-tile boundary-carried 2-tap Q16.16 filter: a*x_i + b*x_{i-1} */
#define VDNA_MT_OP_TERNARY_MIX      4u /* Deterministic bit-packed ternary {-1,0,+1} 32-slot tile linear mixer */
#define VDNA_MT_OP_FEISTEL_2I_SEAL  5u /* Reversible 2I-Feistel tile-carry holonomy step over every 32-slot tile */

/* Status codes (fail-closed) */
#define VDNA_MT_OK                  0u
#define VDNA_MT_ERR_BAD_MAGIC       1u
#define VDNA_MT_ERR_BAD_WIDTH       2u
#define VDNA_MT_ERR_UNHEALABLE_ECC  3u
#define VDNA_MT_ERR_BAD_OPCODE      4u
#define VDNA_MT_ERR_TRUNCATED       5u
#define VDNA_MT_ERR_BAD_STAGES      6u
#define VDNA_MT_ERR_NOT_POW2        7u

typedef struct {
    uint32_t opcode;
    int32_t  param0;
    int32_t  param1;
    uint32_t seed;
} vdna_mt_stage_t;

/* Compact little-endian result struct (96 bytes exact, all integers, JS-safe via hi32/lo32) */
typedef struct {
    uint32_t status;
    uint32_t width;
    uint32_t tile_count;
    uint32_t stages_executed;
    uint32_t rs_blocks_total;
    uint32_t rs_blocks_with_errors;
    uint32_t rs_bytes_healed;
    uint32_t rs_unhealable_blocks;
    uint32_t feistel_L;
    uint32_t feistel_R;
    uint32_t energy_in_lo;
    uint32_t energy_in_hi;
    uint32_t energy_out_lo;
    uint32_t energy_out_hi;
    uint32_t lineage_lo;
    uint32_t lineage_hi;
    uint8_t  output_sha256[32];
} vdna_mt_result_t;

_Static_assert(sizeof(vdna_mt_result_t) == 96u, "vdna_mt_result_t must be 96 bytes");

/* ================= Freestanding Zero-Import Helpers ================= */
static inline void vdna_mt_zero(uint8_t *dst, size_t n) {
    for (size_t i = 0; i < n; ++i) dst[i] = 0u;
}

static inline void vdna_mt_copy(uint8_t *dst, const uint8_t *src, size_t n) {
    for (size_t i = 0; i < n; ++i) dst[i] = src[i];
}

static inline uint16_t vdna_mt_rd_u16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline uint32_t vdna_mt_rd_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline void vdna_mt_wr_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static inline void vdna_mt_wr_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8) & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

static inline uint64_t vdna_mt_fmix64(uint64_t k) {
    k ^= k >> 33;
    k *= 0xff51afd7ed558ccdULL;
    k ^= k >> 33;
    k *= 0xc4ceb9fe1a85ec53ULL;
    k ^= k >> 33;
    return k;
}

/* Exact Q16.16 saturating add & ties-to-even multiply (bit-identical to vdna_v4.h) */
static inline int32_t vdna_mt_q16_add_sat(int64_t a, int64_t b) {
    int64_t s = a + b;
    if (s > 2147483647LL) return 2147483647;
    if (s < -2147483648LL) return (-2147483647 - 1);
    return (int32_t)s;
}

static inline int32_t vdna_mt_q16_mul_tie_even(int64_t a, int64_t b) {
    int neg = (a < 0) ^ (b < 0);
    uint64_t ua = (a < 0) ? (uint64_t)(-(a + 1)) + 1ULL : (uint64_t)a;
    uint64_t ub = (b < 0) ? (uint64_t)(-(b + 1)) + 1ULL : (uint64_t)b;
    uint64_t a0 = ua & 0xFFFFFFFFULL, a1 = ua >> 32;
    uint64_t b0 = ub & 0xFFFFFFFFULL, b1 = ub >> 32;
    uint64_t p00 = a0 * b0;
    uint64_t p01 = a0 * b1;
    uint64_t p10 = a1 * b0;
    uint64_t p11 = a1 * b1;
    uint64_t mid = (p00 >> 32) + (p01 & 0xFFFFFFFFULL) + (p10 & 0xFFFFFFFFULL);
    uint64_t lo = (p00 & 0xFFFFFFFFULL) | (mid << 32);
    uint64_t hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);

    uint64_t q_hi = hi >> 16;
    uint64_t q_lo = (lo >> 16) | (hi << 48);
    uint32_t rem = (uint32_t)(lo & 0xFFFFu);
    if (rem > 0x8000u || (rem == 0x8000u && (q_lo & 1ULL) == 1ULL)) {
        q_lo += 1ULL;
        if (q_lo == 0ULL) q_hi += 1ULL;
    }
    if (neg) {
        if (q_hi > 0ULL || q_lo >= 2147483648ULL) return (-2147483647 - 1);
        return (int32_t)(-(int64_t)q_lo);
    }
    if (q_hi > 0ULL || q_lo >= 2147483647ULL) return 2147483647;
    return (int32_t)q_lo;
}

/* Exact GF(2^8) and 2I-Feistel operations */
static inline uint8_t vdna_mt_gf256_mul(uint8_t a, uint8_t b) {
    if (a == 0u || b == 0u) return 0u;
    return VDNA_GF_EXP[(int)VDNA_GF_LOG[a] + (int)VDNA_GF_LOG[b]];
}

static inline uint8_t vdna_mt_gf256_inv(uint8_t a) {
    return VDNA_GF_EXP[255 - VDNA_GF_LOG[a]];
}

static inline void vdna_mt_feistel_fwd(uint8_t *L, uint8_t *R, uint32_t key) {
    uint32_t f_idx = (((uint32_t)(*R) * 37u) ^ key ^ ((key >> 13) * 17u)) % 120u;
    uint8_t nL = *R;
    uint8_t nR = VDNA_2I_CAYLEY[*L][f_idx];
    *L = nL;
    *R = nR;
}

static inline void vdna_mt_feistel_rev(uint8_t *L, uint8_t *R, uint32_t key) {
    uint8_t pR = *L;
    uint32_t f_idx = (((uint32_t)pR * 37u) ^ key ^ ((key >> 13) * 17u)) % 120u;
    uint8_t pL = VDNA_2I_CAYLEY[*R][VDNA_2I_INV[f_idx]];
    *L = pL;
    *R = pR;
}

/* Core C API (shared identically between native C11 and zero-import wasm32) */
void     vdna_mt_rs32_28_encode_block(const uint8_t msg[28], uint8_t out32[32]);
int32_t  vdna_mt_rs32_28_decode_block(const uint8_t in32[32], uint8_t out28[28]);
uint32_t vdna_mt_execute_rs_stream(
    const uint8_t *rs_stream,
    uint32_t rs_stream_bytes,
    uint32_t raw_len,
    int32_t *out_vec,
    uint32_t out_capacity,
    vdna_mt_result_t *res
);

#endif /* VDNA_MULTITILE_V4_H */
