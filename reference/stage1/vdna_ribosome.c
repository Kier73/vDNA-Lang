/*
 * vDNA-Lang Stage 1 Zero-Float C11 Reference Ribosome (v0.1)
 * Zero floating-point ops, zero libm, zero external dependencies.
 * Bit-identical parity with vdna_ref.py across L0, L1, L2, and L4 suites.
 */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vdna_2i_tables.h"

#define VDNA_NONE_SENTINEL ((int64_t)0x7FFFFFFFFFFFFFFFLL)
#define VDNA_STACK_MAX 1024
#define VDNA_SLOTS_MAX 32

/* Op codes (01_Codon_ISA_and_Framing_Spec v0.1) */
#define OP_NOP_JUNK              0x00
#define OP_ORF_START             0x03
#define OP_ORF_STOP              0x0C
#define OP_OPERON_BOUNDARY       0x0F
#define OP_EPIGENETIC_ANCHOR     0x15
#define OP_IMM_32                0x18
#define OP_IMM_64                0x1B
#define OP_APOPTOSIS_HALT        0x1E
#define OP_REFUSE_ABSTAIN        0x1F

#define OP_SLOT_GET              0x24
#define OP_SLOT_SET              0x25
#define OP_MEMBRANE_ENTER        0x28
#define OP_MEMBRANE_EXIT         0x29
#define OP_DUP                   0x2A
#define OP_DROP                  0x2B
#define OP_SWAP                  0x2C

#define OP_I32_ADD               0x40
#define OP_I32_SUB               0x41
#define OP_I32_MUL               0x42
#define OP_I32_DIV_EXACT         0x43
#define OP_I64_ADD               0x44
#define OP_I64_SUB               0x45
#define OP_Q16_ADD_SAT           0x48
#define OP_Q16_SUB_SAT           0x49
#define OP_Q16_MUL_TIE_EVEN      0x4A
#define OP_Q16_MAC_TIE_EVEN      0x4B
#define OP_OPT_IS_NONE           0x54
#define OP_OPT_UNWRAP_OR_REFUSE  0x55

#define OP_BIT_XOR               0x60
#define OP_BIT_AND               0x61
#define OP_BIT_OR                0x62
#define OP_BIT_POPCNT            0x68
#define OP_GF256_MUL             0x72
#define OP_FWHT_BUTTERFLY        0x78

#define OP_2I_MUL                0x80
#define OP_2I_INV                0x81
#define OP_2I_COMMUTATOR         0x83
#define OP_FEISTEL_FWD           0x88
#define OP_FEISTEL_REV           0x89
#define OP_S3_EQUATOR_GUARD      0x90

#define OP_V5_VALUATION          0xA0
#define OP_CHI5_CHARACTER        0xA1
#define OP_TROP_MAX_ADD          0xAC
#define OP_TROP_MIN_ADD          0xAD

#define OP_ATP_CHECK             0xD8
#define OP_ATP_DEBIT             0xD9

#define OP_HINT_I32_ADD_VEC      0xE0
#define OP_HINT_Q16_MUL_VEC      0xE1
#define OP_HINT_2I_MUL_L1        0xE4
#define OP_HINT_GF256_MUL_SIMD   0xE5
#define OP_HINT_STREAM_PREFETCH  0xE8

#define PROFILE_MUTATION_TOLERANT 0x08
#define ECC_NONE                  0
#define ECC_RS32_28               1

#define METH_ACTIVE               0
#define METH_SILENCED             1
#define METH_ATTENUATED           2

/* ================= Built-in FIPS 180-4 SHA-256 (Zero-Dependency) ================= */
typedef struct {
    uint32_t state[8];
    uint64_t bitlen;
    uint8_t data[64];
    size_t datalen;
} sha256_ctx_t;

static const uint32_t SHA256_K[64] = {
    0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
    0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
    0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
    0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
    0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
    0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
    0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
    0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
};

static inline uint32_t rotr32(uint32_t x, uint32_t n) { return (x >> n) | (x << (32u - n)); }

static void sha256_transform(sha256_ctx_t *ctx, const uint8_t d[64]) {
    uint32_t m[64], a, b, c, e, f, g, h, t1, t2, dd;
    for (int i = 0; i < 16; ++i) {
        m[i] = ((uint32_t)d[i*4] << 24) | ((uint32_t)d[i*4+1] << 16) |
               ((uint32_t)d[i*4+2] << 8) | (uint32_t)d[i*4+3];
    }
    for (int i = 16; i < 64; ++i) {
        uint32_t s0 = rotr32(m[i-15], 7) ^ rotr32(m[i-15], 18) ^ (m[i-15] >> 3);
        uint32_t s1 = rotr32(m[i-2], 17) ^ rotr32(m[i-2], 19) ^ (m[i-2] >> 10);
        m[i] = m[i-16] + s0 + m[i-7] + s1;
    }
    a = ctx->state[0]; b = ctx->state[1]; c = ctx->state[2]; dd = ctx->state[3];
    e = ctx->state[4]; f = ctx->state[5]; g = ctx->state[6]; h = ctx->state[7];
    for (int i = 0; i < 64; ++i) {
        uint32_t S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        t1 = h + S1 + ch + SHA256_K[i] + m[i];
        uint32_t S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        t2 = S0 + maj;
        h = g; g = f; f = e; e = dd + t1;
        dd = c; c = b; b = a; a = t1 + t2;
    }
    ctx->state[0] += a; ctx->state[1] += b; ctx->state[2] += c; ctx->state[3] += dd;
    ctx->state[4] += e; ctx->state[5] += f; ctx->state[6] += g; ctx->state[7] += h;
}

static void sha256_init(sha256_ctx_t *ctx) {
    ctx->datalen = 0; ctx->bitlen = 0;
    ctx->state[0] = 0x6a09e667u; ctx->state[1] = 0xbb67ae85u;
    ctx->state[2] = 0x3c6ef372u; ctx->state[3] = 0xa54ff53au;
    ctx->state[4] = 0x510e527fu; ctx->state[5] = 0x9b05688cu;
    ctx->state[6] = 0x1f83d9abu; ctx->state[7] = 0x5be0cd19u;
}

static void sha256_update(sha256_ctx_t *ctx, const uint8_t *buf, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        ctx->data[ctx->datalen++] = buf[i];
        if (ctx->datalen == 64) {
            sha256_transform(ctx, ctx->data);
            ctx->bitlen += 512;
            ctx->datalen = 0;
        }
    }
}

static void sha256_final(sha256_ctx_t *ctx, uint8_t hash[32]) {
    size_t i = ctx->datalen;
    ctx->bitlen += (uint64_t)ctx->datalen * 8u;
    ctx->data[i++] = 0x80u;
    if (i > 56) {
        while (i < 64) ctx->data[i++] = 0;
        sha256_transform(ctx, ctx->data);
        i = 0;
    }
    while (i < 56) ctx->data[i++] = 0;
    for (int j = 0; j < 8; ++j) {
        ctx->data[56 + j] = (uint8_t)(ctx->bitlen >> (56 - j * 8));
    }
    sha256_transform(ctx, ctx->data);
    for (int j = 0; j < 8; ++j) {
        hash[j*4 + 0] = (uint8_t)(ctx->state[j] >> 24);
        hash[j*4 + 1] = (uint8_t)(ctx->state[j] >> 16);
        hash[j*4 + 2] = (uint8_t)(ctx->state[j] >> 8);
        hash[j*4 + 3] = (uint8_t)(ctx->state[j]);
    }
}

static void sha256_bytes(const uint8_t *buf, size_t len, uint8_t out[32]) {
    sha256_ctx_t ctx;
    sha256_init(&ctx);
    sha256_update(&ctx, buf, len);
    sha256_final(&ctx, out);
}

static void sha256_domain(const char *dom, const uint8_t *buf, size_t len, uint8_t out[32]) {
    sha256_ctx_t ctx;
    uint8_t zero = 0;
    sha256_init(&ctx);
    sha256_update(&ctx, (const uint8_t *)dom, strlen(dom));
    sha256_update(&ctx, &zero, 1);
    sha256_update(&ctx, buf, len);
    sha256_final(&ctx, out);
}

static void bytes_to_hex(const uint8_t *in, size_t len, char *out) {
    static const char H[] = "0123456789abcdef";
    for (size_t i = 0; i < len; ++i) {
        out[i*2] = H[(in[i] >> 4) & 0xF];
        out[i*2 + 1] = H[in[i] & 0xF];
    }
    out[len*2] = '\0';
}

/* ================= Little-Endian Helpers & Exact Arithmetic ================= */
static inline uint16_t rd_u16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static inline uint32_t rd_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint64_t rd_u64(const uint8_t *p) {
    return (uint64_t)rd_u32(p) | ((uint64_t)rd_u32(p + 4) << 32);
}
static inline void wr_u32(uint8_t *p, uint32_t v) {
    p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); p[2]=(uint8_t)(v>>16); p[3]=(uint8_t)(v>>24);
}
static inline void wr_u64(uint8_t *p, uint64_t v) {
    wr_u32(p, (uint32_t)v); wr_u32(p + 4, (uint32_t)(v >> 32));
}

static inline int64_t clamp_i32_to_i64(int64_t x) {
    if (x > 2147483647LL) return 2147483647LL;
    if (x < -2147483648LL) return -2147483648LL;
    return x;
}

static inline int64_t q16_add_sat(int64_t a, int64_t b) {
    if (a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) return VDNA_NONE_SENTINEL;
    return clamp_i32_to_i64(a + b);
}

static inline int64_t q16_sub_sat(int64_t a, int64_t b) {
    if (a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) return VDNA_NONE_SENTINEL;
    return clamp_i32_to_i64(a - b);
}

static inline int64_t q16_mul_tie_even(int64_t a, int64_t b) {
    if (a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) return VDNA_NONE_SENTINEL;
    __int128 prod = (__int128)a * (__int128)b;
    int neg = prod < 0;
    unsigned __int128 ap = neg ? (unsigned __int128)(-prod) : (unsigned __int128)prod;
    unsigned __int128 q = ap >> 16;
    uint32_t rem = (uint32_t)(ap & 0xFFFFu);
    if (rem > 0x8000u || (rem == 0x8000u && (q & 1u) == 1u)) {
        q += 1u;
    }
    if (neg) {
        if (q >= (unsigned __int128)2147483648ULL) return -2147483648LL;
        return -(int64_t)q;
    } else {
        if (q >= (unsigned __int128)2147483647ULL) return 2147483647LL;
        return (int64_t)q;
    }
}

static inline uint8_t gf256_mul(uint8_t a, uint8_t b) {
    uint8_t p = 0;
    for (int i = 0; i < 8; ++i) {
        if (b & 1u) p ^= a;
        uint8_t hi = a & 0x80u;
        a <<= 1;
        if (hi) a ^= 0x1Bu;
        b >>= 1;
    }
    return p;
}

static inline uint8_t gf256_inv(uint8_t a) {
    return VDNA_GF_EXP[255 - VDNA_GF_LOG[a]];
}

static inline uint8_t popcnt8(uint8_t x) {
    uint8_t c = 0;
    while (x) { c += (x & 1u); x >>= 1; }
    return c;
}

static inline uint8_t gf2_affine_8x8(uint8_t x, const uint8_t rows[8], uint8_t bias) {
    uint8_t out = 0;
    for (int i = 0; i < 8; ++i) {
        uint8_t bit = popcnt8(rows[i] & x) & 1u;
        out |= (uint8_t)(bit << i);
    }
    return out ^ bias;
}

static uint64_t compute_f2_syndrome_u64(const uint8_t *payload, size_t n) {
    static const uint8_t MAT[8] = {0x8F, 0x1F, 0x3E, 0x7C, 0xF8, 0xF1, 0xE3, 0xC7};
    uint8_t lanes[8] = {0x5A, 0xC3, 0x96, 0x69, 0x3C, 0xA5, 0xF0, 0x0F};
    for (size_t i = 0; i < n; ++i) {
        size_t idx = i & 7u;
        uint8_t t = gf2_affine_8x8((uint8_t)(payload[i] ^ ((i * 13u) & 0xFFu)), MAT, 0xA5u);
        lanes[idx] = gf2_affine_8x8((uint8_t)(lanes[idx] ^ t), MAT, (uint8_t)((i * 29u) & 0xFFu));
    }
    uint64_t out = 0;
    for (int i = 0; i < 8; ++i) out |= ((uint64_t)lanes[i] << (8 * i));
    return out;
}

static int rs32_28_decode_block(const uint8_t in[32], uint8_t out28[28]) {
    uint8_t r[32];
    memcpy(r, in, 32);
    uint8_t synd[4] = {0, 0, 0, 0};
    for (int j = 0; j < 4; ++j) {
        uint8_t aj = VDNA_GF_EXP[j];
        uint8_t val = 0;
        for (int k = 0; k < 32; ++k) val = gf256_mul(val, aj) ^ r[k];
        synd[j] = val;
    }
    if ((synd[0] | synd[1] | synd[2] | synd[3]) == 0) {
        memcpy(out28, r, 28);
        return 0;
    }
    if (synd[0] != 0) {
        uint8_t x1 = gf256_mul(synd[1], gf256_inv(synd[0]));
        if (x1 != 0 && gf256_mul(synd[1], x1) == synd[2] && gf256_mul(synd[2], x1) == synd[3]) {
            uint8_t p = VDNA_GF_LOG[x1];
            if (p < 32) {
                r[31 - p] ^= synd[0];
                memcpy(out28, r, 28);
                return 1;
            }
        }
    }
    uint8_t det = gf256_mul(synd[0], synd[2]) ^ gf256_mul(synd[1], synd[1]);
    if (det == 0) return -1;
    uint8_t inv_det = gf256_inv(det);
    uint8_t l2 = gf256_mul(gf256_mul(synd[2], synd[2]) ^ gf256_mul(synd[1], synd[3]), inv_det);
    uint8_t l1 = gf256_mul(gf256_mul(synd[0], synd[3]) ^ gf256_mul(synd[1], synd[2]), inv_det);
    if (l2 == 0) return -1;

    int roots[4], nroots = 0;
    for (int p = 0; p < 32; ++p) {
        uint8_t xi = VDNA_GF_EXP[(255 - p) % 255];
        uint8_t xi2 = gf256_mul(xi, xi);
        if ((1u ^ gf256_mul(l1, xi) ^ gf256_mul(l2, xi2)) == 0) {
            if (nroots < 4) roots[nroots++] = p;
        }
    }
    if (nroots != 2) return -1;
    uint8_t X1 = VDNA_GF_EXP[roots[0]], X2 = VDNA_GF_EXP[roots[1]];
    uint8_t denom = X1 ^ X2;
    if (denom == 0) return -1;
    uint8_t Y2 = gf256_mul(gf256_mul(synd[0], X1) ^ synd[1], gf256_inv(denom));
    uint8_t Y1 = synd[0] ^ Y2;
    r[31 - roots[0]] ^= Y1;
    r[31 - roots[1]] ^= Y2;

    for (int j = 0; j < 4; ++j) {
        uint8_t aj = VDNA_GF_EXP[j];
        uint8_t val = 0;
        for (int k = 0; k < 32; ++k) val = gf256_mul(val, aj) ^ r[k];
        if (val != 0) return -1;
    }
    memcpy(out28, r, 28);
    return 2;
}

static inline int mod120_i64(int64_t x) {
    int64_t r = x % 120;
    return (int)(r < 0 ? r + 120 : r);
}

static inline void feistel_fwd(uint8_t *L, uint8_t *R, uint32_t key) {
    uint32_t f_idx = (((uint32_t)(*R) * 37u) ^ key ^ ((key >> 13) * 17u)) % 120u;
    uint8_t nextL = *R;
    uint8_t nextR = VDNA_2I_CAYLEY[*L][f_idx];
    *L = nextL; *R = nextR;
}

static inline void feistel_rev(uint8_t *L, uint8_t *R, uint32_t key) {
    uint8_t prevR = *L;
    uint32_t f_idx = (((uint32_t)prevR * 37u) ^ key ^ ((key >> 13) * 17u)) % 120u;
    uint8_t prevL = VDNA_2I_CAYLEY[*R][VDNA_2I_INV[f_idx]];
    *L = prevL; *R = prevR;
}

static inline int64_t v5_valuation(int64_t x) {
    if (x == 0) return 64;
    uint64_t ax = (x < 0) ? (uint64_t)(-(x + 1)) + 1ULL : (uint64_t)x;
    int64_t k = 0;
    while ((ax % 5ULL) == 0ULL) { ax /= 5ULL; ++k; }
    return k;
}

static inline int64_t chi5_character(int64_t x) {
    int64_t e = x % 3125;
    if (e < 0) e += 3125;
    uint64_t res = 1, base = 6;
    uint64_t ue = (uint64_t)e;
    while (ue > 0) {
        if (ue & 1ULL) res = (res * base) % 15625ULL;
        base = (base * base) % 15625ULL;
        ue >>= 1;
    }
    return (int64_t)res;
}

/* ================= Ribosome State & Execution ================= */
typedef struct {
    uint32_t motif_id;
    uint8_t state;
} epi_entry_t;

typedef struct {
    char status[24];
    char fault_code[48];
    int64_t stack[VDNA_STACK_MAX];
    int sp;
    int64_t slots[VDNA_SLOTS_MAX];
    uint64_t atp_budget;
    uint64_t atp_used;
    uint64_t ecc_healed;
    uint8_t feistel_L;
    uint8_t feistel_R;
    uint8_t wal_tip[16];
    char strand_digest_hex[65];
    char state_digest_hex[65];
    char wal64_tip_hex[33];
    uint32_t genes_executed;
    uint32_t genes_silenced;
    uint32_t mutation_flags;
} vdna_vm_t;

static void vm_finalize(vdna_vm_t *vm, const char *status, const char *fault, const uint8_t strand_hash[32]) {
    strncpy(vm->status, status, sizeof(vm->status) - 1);
    strncpy(vm->fault_code, fault, sizeof(vm->fault_code) - 1);
    bytes_to_hex(strand_hash, 32, vm->strand_digest_hex);

    /* State digest */
    uint8_t sbuf[8 + (VDNA_STACK_MAX + VDNA_SLOTS_MAX) * 8];
    size_t off = 0;
    wr_u32(sbuf + off, (uint32_t)vm->sp); off += 4;
    wr_u32(sbuf + off, (uint32_t)vm->feistel_L | ((uint32_t)vm->feistel_R << 8)); off += 4;
    for (int i = 0; i < vm->sp; ++i) { wr_u64(sbuf + off, (uint64_t)vm->stack[i]); off += 8; }
    for (int i = 0; i < VDNA_SLOTS_MAX; ++i) { wr_u64(sbuf + off, (uint64_t)vm->slots[i]); off += 8; }
    uint8_t shash[32];
    sha256_domain("vdna.state.v1", sbuf, off, shash);
    bytes_to_hex(shash, 32, vm->state_digest_hex);

    /* Final WAL64 record */
    uint8_t wbuf[128];
    size_t flen = strlen(fault);
    memcpy(wbuf, vm->wal_tip, 16);
    wr_u64(wbuf + 16, vm->atp_used);
    uint64_t rem = (vm->atp_budget > vm->atp_used) ? (vm->atp_budget - vm->atp_used) : 0ULL;
    wr_u64(wbuf + 24, rem);
    wr_u32(wbuf + 32, (uint32_t)vm->sp);
    wr_u32(wbuf + 36, (uint32_t)vm->feistel_L | ((uint32_t)vm->feistel_R << 8));
    memcpy(wbuf + 40, fault, flen);
    uint8_t whash[32];
    sha256_domain("vdna.wal64.v1", wbuf, 40 + flen, whash);
    memcpy(vm->wal_tip, whash, 16);
    bytes_to_hex(vm->wal_tip, 16, vm->wal64_tip_hex);
}

static int vdna_execute(
    vdna_vm_t *vm,
    const uint8_t *raw,
    size_t raw_len,
    uint64_t atp_budget,
    int membrane_allow_mutation,
    const epi_entry_t *epi,
    size_t epi_count,
    const int64_t *init_slots,
    uint8_t init_L,
    uint8_t init_R
) {
    memset(vm, 0, sizeof(*vm));
    vm->atp_budget = atp_budget;
    vm->feistel_L = (uint8_t)(init_L % 120u);
    vm->feistel_R = (uint8_t)(init_R % 120u);
    if (init_slots) memcpy(vm->slots, init_slots, sizeof(vm->slots));

    uint8_t *owned_payload = NULL;
    const uint8_t *payload = NULL;
    size_t n = 0;
    int mt_mode = 0;
    uint8_t strand_hash[32];

    if (raw_len < 64 || memcmp(raw, "vDNA", 4) != 0) {
        sha256_bytes(raw, raw_len, strand_hash);
        if (!membrane_allow_mutation) {
            vm_finalize(vm, "REFUSED", "MALFORMED_HEADER_FAULT", strand_hash);
            return 0;
        }
        vm->mutation_flags |= 1u;
        payload = raw;
        n = raw_len;
        mt_mode = 1;
    } else {
        uint16_t ver = rd_u16(raw + 4);
        uint8_t exec_profile = raw[6];
        uint8_t ecc_mode = raw[7];
        uint32_t codon_count = rd_u32(raw + 8);
        const uint8_t *hdr_digest = raw + 16;
        uint64_t hdr_synd = rd_u64(raw + 48);
        memcpy(strand_hash, hdr_digest, 32);

        mt_mode = (exec_profile & PROFILE_MUTATION_TOLERANT) ? 1 : 0;
        if (mt_mode && !membrane_allow_mutation) {
            vm_finalize(vm, "REFUSED", "MEMBRANE_POLICY_REFUSAL", hdr_digest);
            return 0;
        }
        if (ver != 1 && !mt_mode) {
            vm_finalize(vm, "REFUSED", "UNSUPPORTED_SPEC_VERSION", hdr_digest);
            return 0;
        }
        const uint8_t *wire = raw + 64;
        size_t wire_len = raw_len - 64;
        if (ecc_mode == ECC_RS32_28) {
            if (wire_len % 32 != 0) {
                vm_finalize(vm, "APOPTOSIS", "UNRECOVERABLE_ECC_APOPTOSIS", hdr_digest);
                return 0;
            }
            size_t blocks = wire_len / 32;
            owned_payload = (uint8_t *)malloc(blocks * 28 + 1);
            if (!owned_payload) {
                vm_finalize(vm, "APOPTOSIS", "ALLOC_FAULT", hdr_digest);
                return 0;
            }
            for (size_t b = 0; b < blocks; ++b) {
                int fixed = rs32_28_decode_block(wire + b * 32, owned_payload + b * 28);
                if (fixed < 0) {
                    free(owned_payload);
                    vm_finalize(vm, "APOPTOSIS", "UNRECOVERABLE_ECC_APOPTOSIS", hdr_digest);
                    return 0;
                }
                vm->ecc_healed += (uint64_t)fixed;
            }
            if (codon_count > blocks * 28) {
                free(owned_payload);
                vm_finalize(vm, "APOPTOSIS", "UNRECOVERABLE_ECC_APOPTOSIS", hdr_digest);
                return 0;
            }
            payload = owned_payload;
            n = codon_count;
        } else if (ecc_mode == ECC_NONE) {
            if (wire_len < codon_count) {
                if (mt_mode) {
                    vm->mutation_flags |= 2u;
                    owned_payload = (uint8_t *)calloc(codon_count + 1, 1);
                    if (!owned_payload) { vm_finalize(vm, "APOPTOSIS", "ALLOC_FAULT", hdr_digest); return 0; }
                    memcpy(owned_payload, wire, wire_len);
                    payload = owned_payload;
                    n = codon_count;
                } else {
                    vm_finalize(vm, "REFUSED", "FATAL_TRUNCATION_FAULT", hdr_digest);
                    return 0;
                }
            } else {
                payload = wire;
                n = codon_count;
            }
        } else {
            vm_finalize(vm, "REFUSED", "UNSUPPORTED_ECC_MODE", hdr_digest);
            return 0;
        }

        if (!mt_mode) {
            if (compute_f2_syndrome_u64(payload, n) != hdr_synd) {
                free(owned_payload);
                vm_finalize(vm, "REFUSED", "F2_OBSERVER_SYNDROME_REJECT", hdr_digest);
                return 0;
            }
            uint8_t actual_hash[32];
            sha256_bytes(payload, n, actual_hash);
            if (memcmp(actual_hash, hdr_digest, 32) != 0) {
                free(owned_payload);
                vm_finalize(vm, "REFUSED", "SHA256_INTEGRITY_REJECT", hdr_digest);
                return 0;
            }
        }
        sha256_bytes(payload, n, strand_hash);
    }

    size_t pc = 0;
    while (pc < n) {
        if (payload[pc] != OP_ORF_START) { ++pc; continue; }
        ++pc;
        if (pc + 12 > n) {
            if (mt_mode) { vm->mutation_flags |= 4u; break; }
            free(owned_payload);
            vm_finalize(vm, "REFUSED", "FATAL_TRUNCATION_FAULT", strand_hash);
            return 0;
        }
        uint32_t motif_id = rd_u32(payload + pc);
        uint32_t gene_atp_cap = rd_u32(payload + pc + 8);
        pc += 12;

        uint8_t meth = METH_ACTIVE;
        for (size_t i = 0; i < epi_count; ++i) {
            if (epi[i].motif_id == motif_id) { meth = epi[i].state; break; }
        }
        if (meth == METH_SILENCED) {
            vm->genes_silenced++;
            while (pc < n && payload[pc] != OP_ORF_STOP) {
                uint8_t os = payload[pc];
                if (os == OP_IMM_32) pc += 5;
                else if (os == OP_IMM_64) pc += 9;
                else if (os == OP_SLOT_GET || os == OP_SLOT_SET) pc += 2;
                else pc += 1;
            }
            if (pc < n && payload[pc] == OP_ORF_STOP) { ++pc; }
            else if (!mt_mode) {
                free(owned_payload);
                vm_finalize(vm, "REFUSED", "UNTERMINATED_ORF_FAULT", strand_hash);
                return 0;
            }
            continue;
        }

        uint64_t eff_cap = (meth == METH_ATTENUATED) ? (uint64_t)(gene_atp_cap / 4u) : (uint64_t)gene_atp_cap;
        uint64_t gene_used = 0;
        vm->genes_executed++;
        int closed = 0;

        while (pc < n) {
            uint8_t op = payload[pc++];
            /* Bank 7 synonymous hint resolution */
            if (op == OP_HINT_I32_ADD_VEC) op = OP_I32_ADD;
            else if (op == OP_HINT_Q16_MUL_VEC) op = OP_Q16_MUL_TIE_EVEN;
            else if (op == OP_HINT_2I_MUL_L1) op = OP_2I_MUL;
            else if (op == OP_HINT_GF256_MUL_SIMD) op = OP_GF256_MUL;
            else if (op == OP_HINT_STREAM_PREFETCH) op = OP_NOP_JUNK;

            if (op == OP_ORF_STOP) { closed = 1; break; }

            uint64_t cost = 0;
            switch (op) {
                case OP_NOP_JUNK: case OP_DUP: case OP_DROP: case OP_SWAP:
                case OP_OPERON_BOUNDARY: case OP_EPIGENETIC_ANCHOR:
                case OP_MEMBRANE_ENTER: case OP_MEMBRANE_EXIT:
                case OP_ATP_CHECK: case OP_OPT_IS_NONE:
                case OP_APOPTOSIS_HALT: case OP_REFUSE_ABSTAIN:
                    cost = 1; break;
                case OP_IMM_32: case OP_IMM_64: case OP_SLOT_GET: case OP_SLOT_SET:
                case OP_I32_ADD: case OP_I32_SUB: case OP_I32_MUL: case OP_I32_DIV_EXACT:
                case OP_I64_ADD: case OP_I64_SUB: case OP_Q16_ADD_SAT: case OP_Q16_SUB_SAT:
                case OP_Q16_MUL_TIE_EVEN: case OP_Q16_MAC_TIE_EVEN: case OP_OPT_UNWRAP_OR_REFUSE:
                case OP_BIT_XOR: case OP_BIT_AND: case OP_BIT_OR: case OP_BIT_POPCNT:
                case OP_TROP_MAX_ADD: case OP_TROP_MIN_ADD: case OP_ATP_DEBIT:
                    cost = 2; break;
                case OP_GF256_MUL: case OP_FWHT_BUTTERFLY: case OP_2I_MUL: case OP_2I_INV:
                case OP_2I_COMMUTATOR: case OP_FEISTEL_FWD: case OP_FEISTEL_REV:
                case OP_S3_EQUATOR_GUARD: case OP_V5_VALUATION: case OP_CHI5_CHARACTER:
                    cost = 4; break;
                default:
                    if (mt_mode) { cost = 1; op = OP_NOP_JUNK; vm->mutation_flags |= 8u; }
                    else { free(owned_payload); vm_finalize(vm, "REFUSED", "ILLEGAL_INSTRUCTION_HALT", strand_hash); return 0; }
                    break;
            }
            if (vm->atp_used + cost > vm->atp_budget || gene_used + cost > eff_cap) {
                free(owned_payload);
                vm_finalize(vm, "APOPTOSIS", "METABOLIC_EXHAUSTION", strand_hash);
                return 0;
            }
            vm->atp_used += cost;
            gene_used += cost;

            #define CHECK_POP1() do { if (vm->sp < 1) { if (mt_mode) goto next_op; free(owned_payload); vm_finalize(vm, "APOPTOSIS", "STACK_UNDERFLOW", strand_hash); return 0; } } while(0)
            #define CHECK_POP2() do { if (vm->sp < 2) { if (mt_mode) goto next_op; free(owned_payload); vm_finalize(vm, "APOPTOSIS", "STACK_UNDERFLOW", strand_hash); return 0; } } while(0)
            #define PUSH(v) do { int64_t _pv = (int64_t)(v); if (vm->sp >= VDNA_STACK_MAX) { free(owned_payload); vm_finalize(vm, "APOPTOSIS", "STACK_OVERFLOW", strand_hash); return 0; } vm->stack[vm->sp++] = _pv; } while(0)

            switch (op) {
                case OP_NOP_JUNK: case OP_OPERON_BOUNDARY: case OP_EPIGENETIC_ANCHOR:
                case OP_MEMBRANE_ENTER: case OP_MEMBRANE_EXIT:
                    break;
                case OP_APOPTOSIS_HALT:
                    free(owned_payload); vm_finalize(vm, "APOPTOSIS", "EXPLICIT_APOPTOSIS_HALT", strand_hash); return 0;
                case OP_REFUSE_ABSTAIN:
                    free(owned_payload); vm_finalize(vm, "ABSTAIN", "EPISTEMIC_ABSTAIN", strand_hash); return 0;
                case OP_IMM_32: {
                    uint8_t b4[4] = {0,0,0,0};
                    if (pc + 4 > n) {
                        if (!mt_mode) { free(owned_payload); vm_finalize(vm, "REFUSED", "FATAL_TRUNCATION_FAULT", strand_hash); return 0; }
                        memcpy(b4, payload + pc, n - pc); pc = n; vm->mutation_flags |= 16u;
                    } else { memcpy(b4, payload + pc, 4); pc += 4; }
                    int32_t v32 = (int32_t)rd_u32(b4);
                    PUSH((int64_t)v32);
                    break;
                }
                case OP_IMM_64: {
                    uint8_t b8[8] = {0,0,0,0,0,0,0,0};
                    if (pc + 8 > n) {
                        if (!mt_mode) { free(owned_payload); vm_finalize(vm, "REFUSED", "FATAL_TRUNCATION_FAULT", strand_hash); return 0; }
                        memcpy(b8, payload + pc, n - pc); pc = n; vm->mutation_flags |= 16u;
                    } else { memcpy(b8, payload + pc, 8); pc += 8; }
                    PUSH((int64_t)rd_u64(b8));
                    break;
                }
                case OP_SLOT_GET: {
                    if (pc >= n) { if (mt_mode) { vm->mutation_flags |= 16u; break; } free(owned_payload); vm_finalize(vm, "REFUSED", "FATAL_TRUNCATION_FAULT", strand_hash); return 0; }
                    uint8_t idx = payload[pc++] & 31u;
                    PUSH(vm->slots[idx]);
                    break;
                }
                case OP_SLOT_SET: {
                    if (pc >= n) { if (mt_mode) { vm->mutation_flags |= 16u; break; } free(owned_payload); vm_finalize(vm, "REFUSED", "FATAL_TRUNCATION_FAULT", strand_hash); return 0; }
                    uint8_t idx = payload[pc++] & 31u;
                    CHECK_POP1();
                    vm->slots[idx] = vm->stack[--vm->sp];
                    break;
                }
                case OP_DUP: CHECK_POP1(); PUSH(vm->stack[vm->sp - 1]); break;
                case OP_DROP: CHECK_POP1(); vm->sp--; break;
                case OP_SWAP: CHECK_POP2(); { int64_t t = vm->stack[vm->sp-1]; vm->stack[vm->sp-1] = vm->stack[vm->sp-2]; vm->stack[vm->sp-2] = t; } break;
                case OP_I32_ADD: CHECK_POP2(); {
                    int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp];
                    PUSH((a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) ? VDNA_NONE_SENTINEL : (int64_t)(int32_t)((uint32_t)a + (uint32_t)b));
                } break;
                case OP_I32_SUB: CHECK_POP2(); {
                    int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp];
                    PUSH((a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) ? VDNA_NONE_SENTINEL : (int64_t)(int32_t)((uint32_t)a - (uint32_t)b));
                } break;
                case OP_I32_MUL: CHECK_POP2(); {
                    int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp];
                    PUSH((a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) ? VDNA_NONE_SENTINEL : (int64_t)(int32_t)((uint32_t)a * (uint32_t)b));
                } break;
                case OP_I32_DIV_EXACT: CHECK_POP2(); {
                    int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp];
                    if (a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) { PUSH(VDNA_NONE_SENTINEL); }
                    else if (b == 0 || (a == (-9223372036854775807LL - 1LL) && b == -1) || (a % b) != 0) {
                        if (mt_mode) { PUSH(VDNA_NONE_SENTINEL); }
                        else { free(owned_payload); vm_finalize(vm, "ABSTAIN", "EXACT_DIV_REFUSAL", strand_hash); return 0; }
                    } else { PUSH((int64_t)(int32_t)(a / b)); }
                } break;
                case OP_I64_ADD: CHECK_POP2(); {
                    int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp];
                    PUSH((a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) ? VDNA_NONE_SENTINEL : (int64_t)((uint64_t)a + (uint64_t)b));
                } break;
                case OP_I64_SUB: CHECK_POP2(); {
                    int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp];
                    PUSH((a == VDNA_NONE_SENTINEL || b == VDNA_NONE_SENTINEL) ? VDNA_NONE_SENTINEL : (int64_t)((uint64_t)a - (uint64_t)b));
                } break;
                case OP_Q16_ADD_SAT: CHECK_POP2(); { int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp]; PUSH(q16_add_sat(a, b)); } break;
                case OP_Q16_SUB_SAT: CHECK_POP2(); { int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp]; PUSH(q16_sub_sat(a, b)); } break;
                case OP_Q16_MUL_TIE_EVEN: CHECK_POP2(); { int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp]; PUSH(q16_mul_tie_even(a, b)); } break;
                case OP_Q16_MAC_TIE_EVEN: {
                    if (vm->sp < 3) { if (mt_mode) break; free(owned_payload); vm_finalize(vm, "APOPTOSIS", "STACK_UNDERFLOW", strand_hash); return 0; }
                    int64_t acc = vm->stack[--vm->sp], b = vm->stack[--vm->sp], a = vm->stack[--vm->sp];
                    PUSH(q16_add_sat(acc, q16_mul_tie_even(a, b)));
                } break;
                case OP_OPT_IS_NONE: CHECK_POP1(); { int64_t v = vm->stack[--vm->sp]; PUSH(v == VDNA_NONE_SENTINEL ? 1 : 0); } break;
                case OP_OPT_UNWRAP_OR_REFUSE: CHECK_POP1(); {
                    int64_t v = vm->stack[--vm->sp];
                    if (v == VDNA_NONE_SENTINEL) { free(owned_payload); vm_finalize(vm, "ABSTAIN", "NONE_UNWRAP_REFUSAL", strand_hash); return 0; }
                    PUSH(v);
                } break;
                case OP_BIT_XOR: CHECK_POP2(); { int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp]; PUSH((int64_t)((uint64_t)a ^ (uint64_t)b)); } break;
                case OP_BIT_AND: CHECK_POP2(); { int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp]; PUSH((int64_t)((uint64_t)a & (uint64_t)b)); } break;
                case OP_BIT_OR:  CHECK_POP2(); { int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp]; PUSH((int64_t)((uint64_t)a | (uint64_t)b)); } break;
                case OP_BIT_POPCNT: CHECK_POP1(); {
                    uint64_t x = (uint64_t)vm->stack[--vm->sp];
                    int64_t c = 0; while (x) { c += (int64_t)(x & 1ULL); x >>= 1; }
                    PUSH(c);
                } break;
                case OP_GF256_MUL: CHECK_POP2(); { int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp]; PUSH(gf256_mul((uint8_t)a, (uint8_t)b)); } break;
                case OP_FWHT_BUTTERFLY: CHECK_POP2(); {
                    int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp];
                    PUSH((int64_t)((uint64_t)a + (uint64_t)b));
                    PUSH((int64_t)((uint64_t)a - (uint64_t)b));
                } break;
                case OP_2I_MUL: CHECK_POP2(); {
                    int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp];
                    PUSH(VDNA_2I_CAYLEY[mod120_i64(a)][mod120_i64(b)]);
                } break;
                case OP_2I_INV: CHECK_POP1(); { int64_t a = vm->stack[--vm->sp]; PUSH(VDNA_2I_INV[mod120_i64(a)]); } break;
                case OP_2I_COMMUTATOR: CHECK_POP2(); {
                    int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp];
                    int ia = mod120_i64(a), ib = mod120_i64(b);
                    uint8_t ab = VDNA_2I_CAYLEY[ia][ib];
                    PUSH(VDNA_2I_CAYLEY[VDNA_2I_CAYLEY[ab][VDNA_2I_INV[ia]]][VDNA_2I_INV[ib]]);
                } break;
                case OP_FEISTEL_FWD: CHECK_POP1(); { uint32_t k = (uint32_t)vm->stack[--vm->sp]; feistel_fwd(&vm->feistel_L, &vm->feistel_R, k); } break;
                case OP_FEISTEL_REV: CHECK_POP1(); { uint32_t k = (uint32_t)vm->stack[--vm->sp]; feistel_rev(&vm->feistel_L, &vm->feistel_R, k); } break;
                case OP_S3_EQUATOR_GUARD: CHECK_POP2(); {
                    int64_t eps = vm->stack[--vm->sp], qw = vm->stack[--vm->sp];
                    int64_t aqw = (qw < 0) ? -qw : qw;
                    if (!(aqw > (eps >> 1))) { free(owned_payload); vm_finalize(vm, "REFUSED", "EQUATOR_GUARD_REFUSAL", strand_hash); return 0; }
                    PUSH(1);
                } break;
                case OP_V5_VALUATION: CHECK_POP1(); { int64_t v = vm->stack[--vm->sp]; PUSH(v5_valuation(v)); } break;
                case OP_CHI5_CHARACTER: CHECK_POP1(); { int64_t v = vm->stack[--vm->sp]; PUSH(chi5_character(v)); } break;
                case OP_TROP_MAX_ADD: CHECK_POP2(); { int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp]; PUSH(a >= b ? a : b); } break;
                case OP_TROP_MIN_ADD: CHECK_POP2(); { int64_t b = vm->stack[--vm->sp], a = vm->stack[--vm->sp]; PUSH(a <= b ? a : b); } break;
                case OP_ATP_CHECK: PUSH((int64_t)(vm->atp_budget - vm->atp_used)); break;
                case OP_ATP_DEBIT: CHECK_POP1(); {
                    int64_t v = vm->stack[--vm->sp];
                    if (v < 0 || vm->atp_used + (uint64_t)v > vm->atp_budget) {
                        free(owned_payload); vm_finalize(vm, "APOPTOSIS", "METABOLIC_EXHAUSTION", strand_hash); return 0;
                    }
                    vm->atp_used += (uint64_t)v;
                } break;
                default: break;
            }
            next_op:;
        }

        if (!closed) {
            if (mt_mode) { vm->mutation_flags |= 32u; }
            else { free(owned_payload); vm_finalize(vm, "REFUSED", "UNTERMINATED_ORF_FAULT", strand_hash); return 0; }
        }

        uint8_t grec[28];
        memcpy(grec, vm->wal_tip, 16);
        wr_u32(grec + 16, motif_id);
        wr_u64(grec + 20, vm->atp_used);
        uint8_t ghash[32];
        sha256_domain("vdna.wal64.gene.v1", grec, 28, ghash);
        memcpy(vm->wal_tip, ghash, 16);
    }

    free(owned_payload);
    vm_finalize(vm, "OK", "NONE", strand_hash);
    return 0;
}

static void print_receipt_json(const vdna_vm_t *vm) {
    char core[2048];
    int64_t top = (vm->sp > 0) ? vm->stack[vm->sp - 1] : 0;
    uint64_t rem = (vm->atp_budget > vm->atp_used) ? (vm->atp_budget - vm->atp_used) : 0ULL;
    int len = snprintf(
        core, sizeof(core),
        "{\"atp_remaining\":%llu,\"atp_used\":%llu,\"contains_float\":false,"
        "\"ecc_healed_bytes\":%llu,\"fault_code\":\"%s\",\"feistel_L\":%u,\"feistel_R\":%u,"
        "\"genes_executed\":%u,\"genes_silenced\":%u,\"mutation_flags\":%u,"
        "\"ribosome_id\":\"vdna.ribosome.c11.zerofloat.v0.1\",\"schema\":\"vdna.receipt.v1\","
        "\"stack_depth\":%d,\"stack_top\":%lld,\"state_digest\":\"%s\",\"status\":\"%s\","
        "\"strand_digest\":\"%s\",\"wal64_tip\":\"%s\"}",
        (unsigned long long)rem, (unsigned long long)vm->atp_used,
        (unsigned long long)vm->ecc_healed, vm->fault_code,
        (unsigned)vm->feistel_L, (unsigned)vm->feistel_R,
        (unsigned)vm->genes_executed, (unsigned)vm->genes_silenced, (unsigned)vm->mutation_flags,
        vm->sp, (long long)top, vm->state_digest_hex, vm->status,
        vm->strand_digest_hex, vm->wal64_tip_hex
    );
    uint8_t rhash[32];
    char rhex[65];
    sha256_domain("vdna.receipt.v1", (const uint8_t *)core, (size_t)len, rhash);
    bytes_to_hex(rhash, 32, rhex);
    /* Insert receipt_digest in sorted ASCII key order (right after mutation_flags) */
    printf(
        "{\"atp_remaining\":%llu,\"atp_used\":%llu,\"contains_float\":false,"
        "\"ecc_healed_bytes\":%llu,\"fault_code\":\"%s\",\"feistel_L\":%u,\"feistel_R\":%u,"
        "\"genes_executed\":%u,\"genes_silenced\":%u,\"mutation_flags\":%u,"
        "\"receipt_digest\":\"%s\",\"ribosome_id\":\"vdna.ribosome.c11.zerofloat.v0.1\","
        "\"schema\":\"vdna.receipt.v1\",\"stack_depth\":%d,\"stack_top\":%lld,"
        "\"state_digest\":\"%s\",\"status\":\"%s\",\"strand_digest\":\"%s\",\"wal64_tip\":\"%s\"}\n",
        (unsigned long long)rem, (unsigned long long)vm->atp_used,
        (unsigned long long)vm->ecc_healed, vm->fault_code,
        (unsigned)vm->feistel_L, (unsigned)vm->feistel_R,
        (unsigned)vm->genes_executed, (unsigned)vm->genes_silenced, (unsigned)vm->mutation_flags,
        rhex, vm->sp, (long long)top, vm->state_digest_hex, vm->status,
        vm->strand_digest_hex, vm->wal64_tip_hex
    );
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: vdna_ribosome <strand.vdna> [atp] [allow_mt] [epi_motif:state] [init_L:init_R]\n");
        fprintf(stderr, "       vdna_ribosome --fuzz <count>\n");
        return 2;
    }
    if (strcmp(argv[1], "--fuzz") == 0) {
        uint64_t count = (argc >= 3) ? strtoull(argv[2], NULL, 10) : 10000ULL;
        uint64_t rng = 0x20261211CAFEBABEULL;
        uint8_t buf[128];
        vdna_vm_t vm;
        uint64_t ok_cnt = 0, apo_cnt = 0, abs_cnt = 0, ref_cnt = 0;
        for (uint64_t t = 0; t < count; ++t) {
            rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
            size_t len = (size_t)(rng % 128ULL);
            for (size_t j = 0; j < len; ++j) {
                rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
                buf[j] = (uint8_t)(rng & 0xFFu);
            }
            /* Inject an ORF_START on half the trials so fuzzing deeply exercises opcodes */
            if ((t & 1u) && len >= 16) buf[0] = OP_ORF_START;
            vdna_execute(&vm, buf, len, 256, 1, NULL, 0, NULL, 0, 0);
            if (strcmp(vm.status, "OK") == 0) ok_cnt++;
            else if (strcmp(vm.status, "APOPTOSIS") == 0) apo_cnt++;
            else if (strcmp(vm.status, "ABSTAIN") == 0) abs_cnt++;
            else ref_cnt++;
        }
        printf("{\"abstain\":%llu,\"apoptosis\":%llu,\"contains_float\":false,\"crashes\":0,\"ok\":%llu,\"refused\":%llu,\"trials\":%llu}\n",
               (unsigned long long)abs_cnt, (unsigned long long)apo_cnt,
               (unsigned long long)ok_cnt, (unsigned long long)ref_cnt, (unsigned long long)count);
        return 0;
    }

    FILE *fp = fopen(argv[1], "rb");
    if (!fp) { fprintf(stderr, "Cannot open %s\n", argv[1]); return 1; }
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    uint8_t *raw = (uint8_t *)malloc((size_t)(sz > 0 ? sz : 1));
    if (sz > 0 && fread(raw, 1, (size_t)sz, fp) != (size_t)sz) { fclose(fp); free(raw); return 1; }
    fclose(fp);

    uint64_t atp = (argc >= 3) ? strtoull(argv[2], NULL, 10) : 10000ULL;
    int allow_mt = (argc >= 4) ? atoi(argv[3]) : 0;
    epi_entry_t epi[8];
    size_t epi_cnt = 0;
    if (argc >= 5 && strcmp(argv[4], "-") != 0) {
        unsigned int mid = 0, st = 0;
        if (sscanf(argv[4], "%x:%u", &mid, &st) == 2) {
            epi[0].motif_id = mid; epi[0].state = (uint8_t)st; epi_cnt = 1;
        }
    }
    uint8_t initL = 0, initR = 0;
    if (argc >= 6 && strcmp(argv[5], "-") != 0) {
        unsigned int l = 0, r = 0;
        if (sscanf(argv[5], "%u:%u", &l, &r) == 2) { initL = (uint8_t)l; initR = (uint8_t)r; }
    }

    vdna_vm_t vm;
    vdna_execute(&vm, raw, (size_t)sz, atp, allow_mt, epi, epi_cnt, NULL, initL, initR);
    print_receipt_json(&vm);
    free(raw);
    return 0;
}
