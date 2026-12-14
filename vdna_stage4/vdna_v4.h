/*
 * vDNA-Lang Stage 4 Single-Header Zero-Float AI-Native Core (v0.4)
 * Designed for direct ingestion by autonomous AI agents, peer compilers, and multi-core swarms.
 * Strictly zero-float: 0 FP instructions, 0 SSE/AVX/x87, 0 libm, zero malloc in hot loop.
 */
#ifndef VDNA_V4_H
#define VDNA_V4_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "vdna_2i_tables.h"

#define VDNA_V4_MAGIC          "vDNA"
#define VDNA_IPC_MAGIC         "vIPC"
#define VDNA_NONE_SENTINEL     ((int64_t)0x7FFFFFFFFFFFFFFFLL)
#define VDNA_NONE_HI32         ((uint32_t)0x7FFFFFFFu)
#define VDNA_NONE_LO32         ((uint32_t)0xFFFFFFFFu)
#define VDNA_JS_MAX_SAFE_INT   ((uint64_t)9007199254740991ULL) /* 2^53 - 1 */
#define VDNA_FOLD52_MASK       ((uint64_t)0x000FFFFFFFFFFFFFULL) /* 2^52 - 1 */
#define VDNA_FAST_STACK_MAX    256
#define VDNA_FAST_SLOTS_MAX    32
#define VDNA_FAST_MEMBRANE_MAX 8
#define VDNA_FAST_FKEY_MAX     64

/* Complete Stage 1-4 Canonical Opcode Map */
#define OP_NOP_JUNK               0x00
#define OP_ORF_START              0x03
#define OP_ORF_STOP               0x0C
#define OP_IMM_32                 0x18
#define OP_IMM_64                 0x1B
#define OP_APOPTOSIS_HALT         0x1E
#define OP_REFUSE_ABSTAIN         0x1F

#define OP_SLOT_GET               0x24
#define OP_SLOT_SET               0x25
#define OP_MEMBRANE_ENTER         0x28
#define OP_MEMBRANE_EXIT          0x29
#define OP_DUP                    0x2A
#define OP_DROP                   0x2B
#define OP_SWAP                   0x2C
#define OP_SHEAF_COBOUNDARY_CHECK 0x30
#define OP_MEMBRANE_FORK_EVAL     0x34  /* Stage 4: Speculative 2-branch fork, keep flat winner, 0-residual uncompute loser */
#define OP_TRANSPORTER_INVOKE     0x38

#define OP_I32_ADD                0x40
#define OP_I32_SUB                0x41
#define OP_I32_MUL                0x42
#define OP_Q16_ADD_SAT            0x48
#define OP_Q16_SUB_SAT            0x49
#define OP_Q16_MUL_TIE_EVEN       0x4A
#define OP_Q16_MAC_TIE_EVEN       0x4B  /* pops (acc, a, b) -> q16_add_sat(acc, q16_mul_tie_even(a, b)) */
#define OP_Q16_DOT4_EXACT         0x4C  /* Stage 4: 4-lane exact Q16.16 ties-to-even dot product (pops 8 vals -> 1) */
#define OP_TERNARY_MAC_SWAR       0x4D  /* Stage 4: SWAR 16-lane bit-packed ternary {-1,0,+1} x i4/i8 exact MAC */

#define OP_GF256_MUL              0x72
#define OP_2I_MUL                 0x80
#define OP_2I_INV                 0x81
#define OP_2I_COMMUTATOR          0x83
#define OP_FEISTEL_FWD            0x88
#define OP_FEISTEL_REV            0x89
#define OP_S3_EQUATOR_GUARD       0x90
#define OP_ADE_MOLIEN_CHECK       0x94

#define OP_V5_VALUATION           0xA0
#define OP_CHI5_CHARACTER         0xA1
#define OP_TROP_MAX_ADD           0xAC
#define OP_TROP_MIN_ADD           0xAD
#define OP_LINEAGE_HASH           0xB0  /* Stage 4: Self-attest top N stack words into 64-bit domain digest */

#define OP_REACT_CONSUME          0xD0
#define OP_REACT_EMIT             0xD1
#define OP_CROSSOVER_SPLICE       0xD4  /* Stage 4: Deterministic 2I-seeded bit-level crossover of two 64-bit gene words */
#define OP_ATP_CHECK              0xD8

#define OP_HINT_I32_ADD_VEC       0xE0
#define OP_HINT_Q16_MUL_VEC       0xE1
#define OP_HINT_2I_MUL_L1         0xE4
#define OP_HINT_GF256_MUL_SIMD    0xE5
#define OP_HINT_STREAM_PREFETCH   0xE8

/* Zero-Copy Binary AI-to-AI Wire Frame Header (32 bytes exact) */
typedef struct __attribute__((packed)) {
    uint8_t  magic[4];      /* "vIPC" (legacy Stage 4 frame) */
    uint8_t  frame_type;    /* 1=STRAND, 2=QUORUM_VOTE, 3=CHECKPOINT, 4=K5_SURGERY */
    uint8_t  peer_id;       /* 0..4 in K5 quorum */
    uint16_t flags;         /* capability / gauge flags */
    uint32_t payload_len;   /* bytes following header */
    uint32_t atp_limit;     /* metabolic budget cap */
    uint64_t etag_u64;      /* strong ETag / round nonce */
    uint64_t f2_syndrome;   /* F2 affine observer syndrome over payload */
} vdna_ipc_hdr_t;

/* Canonical Unified 32-byte vIPC Header (vipc.unified-header.v1, matches SAVCE vipc_header_t) */
typedef struct __attribute__((packed)) {
    uint16_t magic;           /* 0x5649 ('V','I') */
    uint8_t  version;         /* 1 */
    uint8_t  flags;           /* capability / checkpoint flags */
    uint16_t msg_type;        /* 1=DATA/STRAND, 2=ACK/VOTE, 3=PING, 4=CHECKPOINT */
    uint16_t payload_len;     /* bytes following header (<= 65504) */
    uint64_t monotonic_nonce; /* strict monotonic frame nonce */
    uint64_t etag_pin;        /* strong ETag pin */
    uint32_t f2_syndrome;     /* F2 affine parity syndrome */
    uint32_t crc32c;          /* Castagnoli CRC32C */
} vdna_vipc_v1_hdr_t;

_Static_assert(sizeof(vdna_ipc_hdr_t) == 32u, "vdna_ipc_hdr_t must be 32 bytes");
_Static_assert(sizeof(vdna_vipc_v1_hdr_t) == 32u, "vdna_vipc_v1_hdr_t must be 32 bytes");

/* Compact Stack-Allocated Execution Result (0 malloc) */
typedef enum {
    VDNA_ST_OK = 0,
    VDNA_ST_REFUSED = 1,
    VDNA_ST_APOPTOSIS = 2,
    VDNA_ST_ABSTAIN = 3
} vdna_status_t;

typedef struct {
    vdna_status_t status;
    uint32_t fault_id;
    int64_t  stack_top;
    int32_t  stack_depth;
    uint64_t atp_used;
    uint64_t ecc_healed;
    uint8_t  feistel_L;
    uint8_t  feistel_R;
    uint32_t genes_executed;
    uint32_t rollbacks_completed;
    uint64_t lineage_digest64;
} vdna_fast_result_t;

/* ================= Exact Inline Algebraic Primitives ================= */
static inline uint32_t vdna_rd_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint64_t vdna_rd_u64(const uint8_t *p) {
    return (uint64_t)vdna_rd_u32(p) | ((uint64_t)vdna_rd_u32(p + 4) << 32);
}
static inline void vdna_wr_u32(uint8_t *p, uint32_t v) {
    p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); p[2]=(uint8_t)(v>>16); p[3]=(uint8_t)(v>>24);
}
static inline void vdna_wr_u64(uint8_t *p, uint64_t v) {
    vdna_wr_u32(p, (uint32_t)v); vdna_wr_u32(p + 4, (uint32_t)(v >> 32));
}

static inline int64_t vdna_q16_add_sat(int64_t a, int64_t b) {
    if (a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) return VDNA_NONE_SENTINEL;
    int64_t s = a + b;
    if (s > 2147483647LL) return 2147483647LL;
    if (s < -2147483648LL) return -2147483648LL;
    return s;
}

static inline int64_t vdna_q16_sub_sat(int64_t a, int64_t b) {
    if (a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) return VDNA_NONE_SENTINEL;
    int64_t s = a - b;
    if (s > 2147483647LL) return 2147483647LL;
    if (s < -2147483648LL) return -2147483648LL;
    return s;
}

/* Pure 64-bit Q16.16 ties-to-even multiply (zero __int128 libgcc spills!) */
static inline int64_t vdna_q16_mul_tie_even(int64_t a, int64_t b) {
    if (a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) return VDNA_NONE_SENTINEL;
    int neg = (a < 0) ^ (b < 0);
    uint64_t ua = (a < 0) ? (uint64_t)(-(a + 1)) + 1ULL : (uint64_t)a;
    uint64_t ub = (b < 0) ? (uint64_t)(-(b + 1)) + 1ULL : (uint64_t)b;
    /* 32x32->64 split for exact 64x64->128 without libgcc helpers */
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
        if (q_hi > 0ULL || q_lo >= 2147483648ULL) return -2147483648LL;
        return -(int64_t)q_lo;
    }
    if (q_hi > 0ULL || q_lo >= 2147483647ULL) return 2147483647LL;
    return (int64_t)q_lo;
}

/* SWAR 8-lane bit-packed ternary {-1,0,+1} (2-bit code: 00=0, 01=+1, 11=-1) x 8-lane signed i8 exact MAC */
static inline int64_t vdna_ternary_mac_swar(uint64_t packed_w8, uint64_t packed_x8) {
    int64_t acc = 0;
    for (int i = 0; i < 8; ++i) {
        uint32_t code = (uint32_t)((packed_w8 >> (i * 2)) & 3u);
        int8_t xv = (int8_t)((packed_x8 >> (i * 8)) & 0xFFu);
        if (code == 1u) acc += (int64_t)xv;
        else if (code == 3u) acc -= (int64_t)xv;
    }
    return acc;
}

static inline uint8_t vdna_gf256_mul(uint8_t a, uint8_t b) {
    if (a == 0 || b == 0) return 0;
    return VDNA_GF_EXP[(int)VDNA_GF_LOG[a] + (int)VDNA_GF_LOG[b]];
}

static inline uint8_t vdna_gf256_inv(uint8_t a) {
    return VDNA_GF_EXP[255 - VDNA_GF_LOG[a]];
}

static inline int vdna_mod120(int64_t x) {
    int64_t r = x % 120;
    return (int)(r < 0 ? r + 120 : r);
}

static inline uint8_t vdna_2i_mul(uint8_t a, uint8_t b) {
    return VDNA_2I_CAYLEY[a % 120u][b % 120u];
}

static inline uint8_t vdna_2i_inv(uint8_t a) {
    return VDNA_2I_INV[a % 120u];
}

static inline void vdna_feistel_fwd(uint8_t *L, uint8_t *R, uint32_t key) {
    uint32_t f_idx = (((uint32_t)(*R) * 37u) ^ key ^ ((key >> 13) * 17u)) % 120u;
    uint8_t nL = *R;
    uint8_t nR = VDNA_2I_CAYLEY[*L][f_idx];
    *L = nL; *R = nR;
}

static inline void vdna_feistel_rev(uint8_t *L, uint8_t *R, uint32_t key) {
    uint8_t pR = *L;
    uint32_t f_idx = (((uint32_t)pR * 37u) ^ key ^ ((key >> 13) * 17u)) % 120u;
    uint8_t pL = VDNA_2I_CAYLEY[*R][VDNA_2I_INV[f_idx]];
    *L = pL; *R = pR;
}

static inline int64_t vdna_v5(int64_t x) {
    if (x == 0) return 64;
    uint64_t ax = (x < 0) ? (uint64_t)(-(x + 1)) + 1ULL : (uint64_t)x;
    int64_t k = 0;
    while ((ax % 5ULL) == 0ULL) { ax /= 5ULL; ++k; }
    return k;
}

static inline int64_t vdna_chi5(int64_t x) {
    int64_t e = x % 3125; if (e < 0) e += 3125;
    uint64_t res = 1, base = 6, ue = (uint64_t)e;
    while (ue > 0) {
        if (ue & 1ULL) res = (res * base) % 15625ULL;
        base = (base * base) % 15625ULL;
        ue >>= 1;
    }
    return (int64_t)res;
}

/* Fast F2 affine observer syndrome (bit-identical with Stage 1-3 Python/C11) */
static inline uint8_t vdna_popcnt8(uint8_t x) {
    x = (uint8_t)((x & 0x55u) + ((x >> 1) & 0x55u));
    x = (uint8_t)((x & 0x33u) + ((x >> 2) & 0x33u));
    return (uint8_t)((x + (x >> 4)) & 0x0Fu);
}
static inline uint8_t vdna_gf2_affine8(uint8_t x, const uint8_t rows[8], uint8_t bias) {
    uint8_t out = 0;
    for (int i = 0; i < 8; ++i) out |= (uint8_t)((vdna_popcnt8(rows[i] & x) & 1u) << i);
    return out ^ bias;
}
static inline uint64_t vdna_f2_syndrome_u64(const uint8_t *payload, size_t n) {
    static const uint8_t MAT[8] = {0x8F, 0x1F, 0x3E, 0x7C, 0xF8, 0xF1, 0xE3, 0xC7};
    uint8_t lanes[8] = {0x5A, 0xC3, 0x96, 0x69, 0x3C, 0xA5, 0xF0, 0x0F};
    for (size_t i = 0; i < n; ++i) {
        size_t idx = i & 7u;
        uint8_t t = vdna_gf2_affine8((uint8_t)(payload[i] ^ ((i * 13u) & 0xFFu)), MAT, 0xA5u);
        lanes[idx] = vdna_gf2_affine8((uint8_t)(lanes[idx] ^ t), MAT, (uint8_t)((i * 29u) & 0xFFu));
    }
    uint64_t out = 0;
    for (int i = 0; i < 8; ++i) out |= ((uint64_t)lanes[i] << (8 * i));
    return out;
}

/* Fast deterministic 64-bit ARX commitment (fmix64, used for in-strand lineage attestation) */
static inline uint64_t vdna_fmix64(uint64_t k) {
    k ^= k >> 33;
    k *= 0xff51afd7ed558ccdULL;
    k ^= k >> 33;
    k *= 0xc4ceb9fe1a85ec53ULL;
    k ^= k >> 33;
    return k;
}

/* ================= Canonical JS/JSON-Safe Integer Folding (hi32, lo32 < 2^32 << 2^53) ================= */
/* Resolves canonical-metadata-v1 MAX_SAFE_INTEGER boundary losslessly with zero floats. */
typedef struct {
    uint32_t hi32;
    uint32_t lo32;
} vdna_fold64_t;

static inline vdna_fold64_t vdna_fold_u64(uint64_t x) {
    vdna_fold64_t f;
    f.hi32 = (uint32_t)(x >> 32);
    f.lo32 = (uint32_t)(x & 0xFFFFFFFFULL);
    return f;
}

static inline uint64_t vdna_unfold_u64(vdna_fold64_t f) {
    return ((uint64_t)f.hi32 << 32) | (uint64_t)f.lo32;
}

static inline vdna_fold64_t vdna_fold_i64(int64_t x) {
    return vdna_fold_u64((uint64_t)x);
}

static inline int64_t vdna_unfold_i64(vdna_fold64_t f) {
    return (int64_t)vdna_unfold_u64(f);
}

static inline int vdna_is_none_folded(vdna_fold64_t f) {
    return (f.hi32 == VDNA_NONE_HI32 && f.lo32 == VDNA_NONE_LO32) ? 1 : 0;
}

/* Deterministic compact 52-bit XOR-fold scalar (< 2^52 < 2^53) for single-integer JS-safe tags */
static inline uint64_t vdna_fold52_u64(uint64_t x) {
    return (x & VDNA_FOLD52_MASK) ^ (x >> 52);
}

typedef struct {
    uint8_t       magic[4];
    uint8_t       frame_type;
    uint8_t       peer_id;
    uint16_t      flags;
    uint32_t      payload_len;
    uint32_t      atp_limit;
    vdna_fold64_t etag;
    vdna_fold64_t f2_syndrome;
} vdna_ipc_hdr_folded_t;

static inline vdna_ipc_hdr_folded_t vdna_fold_ipc_hdr(const vdna_ipc_hdr_t *in) {
    vdna_ipc_hdr_folded_t out;
    memcpy(out.magic, in->magic, 4);
    out.frame_type  = in->frame_type;
    out.peer_id     = in->peer_id;
    out.flags       = in->flags;
    out.payload_len = in->payload_len;
    out.atp_limit   = in->atp_limit;
    out.etag        = vdna_fold_u64(in->etag_u64);
    out.f2_syndrome = vdna_fold_u64(in->f2_syndrome);
    return out;
}

static inline vdna_ipc_hdr_t vdna_unfold_ipc_hdr(const vdna_ipc_hdr_folded_t *in) {
    vdna_ipc_hdr_t out;
    memcpy(out.magic, in->magic, 4);
    out.frame_type  = in->frame_type;
    out.peer_id     = in->peer_id;
    out.flags       = in->flags;
    out.payload_len = in->payload_len;
    out.atp_limit   = in->atp_limit;
    out.etag_u64    = vdna_unfold_u64(in->etag);
    out.f2_syndrome = vdna_unfold_u64(in->f2_syndrome);
    return out;
}

typedef struct {
    vdna_status_t status;
    uint32_t      fault_id;
    vdna_fold64_t stack_top;
    int32_t       stack_depth;
    vdna_fold64_t atp_used;
    vdna_fold64_t ecc_healed;
    uint8_t       feistel_L;
    uint8_t       feistel_R;
    uint32_t      genes_executed;
    uint32_t      rollbacks_completed;
    vdna_fold64_t lineage_digest;
} vdna_fast_result_folded_t;

static inline vdna_fast_result_folded_t vdna_fold_fast_result(const vdna_fast_result_t *in) {
    vdna_fast_result_folded_t out;
    out.status              = in->status;
    out.fault_id            = in->fault_id;
    out.stack_top           = vdna_fold_i64(in->stack_top);
    out.stack_depth         = in->stack_depth;
    out.atp_used            = vdna_fold_u64(in->atp_used);
    out.ecc_healed          = vdna_fold_u64(in->ecc_healed);
    out.feistel_L           = in->feistel_L;
    out.feistel_R           = in->feistel_R;
    out.genes_executed      = in->genes_executed;
    out.rollbacks_completed = in->rollbacks_completed;
    out.lineage_digest      = vdna_fold_u64(in->lineage_digest64);
    return out;
}

static inline vdna_fast_result_t vdna_unfold_fast_result(const vdna_fast_result_folded_t *in) {
    vdna_fast_result_t out;
    out.status              = in->status;
    out.fault_id            = in->fault_id;
    out.stack_top           = vdna_unfold_i64(in->stack_top);
    out.stack_depth         = in->stack_depth;
    out.atp_used            = vdna_unfold_u64(in->atp_used);
    out.ecc_healed          = vdna_unfold_u64(in->ecc_healed);
    out.feistel_L           = in->feistel_L;
    out.feistel_R           = in->feistel_R;
    out.genes_executed      = in->genes_executed;
    out.rollbacks_completed = in->rollbacks_completed;
    out.lineage_digest64    = vdna_unfold_u64(in->lineage_digest);
    return out;
}

#endif /* VDNA_V4_H */
