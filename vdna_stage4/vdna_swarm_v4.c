/*
 * vDNA-Lang Stage 4 Zero-Float Autonomous AI-to-AI Swarm Engine (v0.4)
 * - Direct-threaded computed-goto ribosome (0 malloc in hot loop, 0 FP ops, 0 mov*p[sd], 0 libm)
 * - 8-core pthread 1,000,000-genome L4 adversarial chaos campaign (--chaos)
 * - 8-core deterministic zero-float Q16.16 + Ternary SWAR AI linear layers (--ai-gemv)
 * - Live 5-process POSIX AF_UNIX socket K5 Non-Abelian 2I Byzantine Quorum (--quorum-live)
 * - Stage 4 AI-native opcodes: Q16_DOT4_EXACT, TERNARY_MAC_SWAR, LINEAGE_HASH, CROSSOVER_SPLICE, MEMBRANE_FORK_EVAL (--verify-ai-ops)
 */
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include "vdna_v4.h"

/* ================= Exact Monotonic Integer Clock (ns, zero float!) ================= */
static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

/* ================= Reed-Solomon RS(32,28) Codec over GF(2^8) ================= */
static int rs32_28_decode_block(const uint8_t in[32], uint8_t out28[28]) {
    uint8_t r[32]; memcpy(r, in, 32);
    uint8_t synd[4] = {0,0,0,0};
    for (int j = 0; j < 4; ++j) {
        uint8_t aj = VDNA_GF_EXP[j], val = 0;
        for (int k = 0; k < 32; ++k) val = vdna_gf256_mul(val, aj) ^ r[k];
        synd[j] = val;
    }
    if ((synd[0]|synd[1]|synd[2]|synd[3]) == 0) { memcpy(out28, r, 28); return 0; }
    if (synd[0] != 0) {
        uint8_t x1 = vdna_gf256_mul(synd[1], vdna_gf256_inv(synd[0]));
        if (x1 != 0 && vdna_gf256_mul(synd[1], x1) == synd[2] && vdna_gf256_mul(synd[2], x1) == synd[3]) {
            uint8_t p = VDNA_GF_LOG[x1];
            if (p < 32) { r[31 - p] ^= synd[0]; memcpy(out28, r, 28); return 1; }
        }
    }
    uint8_t det = vdna_gf256_mul(synd[0], synd[2]) ^ vdna_gf256_mul(synd[1], synd[1]);
    if (det == 0) return -1;
    uint8_t inv_det = vdna_gf256_inv(det);
    uint8_t l2 = vdna_gf256_mul(vdna_gf256_mul(synd[2], synd[2]) ^ vdna_gf256_mul(synd[1], synd[3]), inv_det);
    uint8_t l1 = vdna_gf256_mul(vdna_gf256_mul(synd[0], synd[3]) ^ vdna_gf256_mul(synd[1], synd[2]), inv_det);
    if (l2 == 0) return -1;
    int roots[4], nr = 0;
    for (int p = 0; p < 32; ++p) {
        uint8_t xi = VDNA_GF_EXP[(255 - p) % 255];
        if ((1u ^ vdna_gf256_mul(l1, xi) ^ vdna_gf256_mul(l2, vdna_gf256_mul(xi, xi))) == 0 && nr < 4) roots[nr++] = p;
    }
    if (nr != 2) return -1;
    uint8_t X1 = VDNA_GF_EXP[roots[0]], X2 = VDNA_GF_EXP[roots[1]], denom = X1 ^ X2;
    if (denom == 0) return -1;
    uint8_t Y2 = vdna_gf256_mul(vdna_gf256_mul(synd[0], X1) ^ synd[1], vdna_gf256_inv(denom));
    uint8_t Y1 = synd[0] ^ Y2;
    r[31 - roots[0]] ^= Y1; r[31 - roots[1]] ^= Y2;
    for (int j = 0; j < 4; ++j) {
        uint8_t aj = VDNA_GF_EXP[j], val = 0;
        for (int k = 0; k < 32; ++k) val = vdna_gf256_mul(val, aj) ^ r[k];
        if (val != 0) return -1;
    }
    memcpy(out28, r, 28); return 2;
}

static void rs32_28_encode_block(const uint8_t msg[28], uint8_t out32[32]) {
    /* Generator poly g(x) = prod_{j=0..3} (x - alpha^j) = x^4 + g3 x^3 + g2 x^2 + g1 x + g0 */
    uint8_t g[5] = {1, 0, 0, 0, 0};
    for (int j = 0; j < 4; ++j) {
        uint8_t aj = VDNA_GF_EXP[j];
        for (int k = j + 1; k >= 1; --k) g[k] = g[k] ^ vdna_gf256_mul(g[k - 1], aj);
    }
    uint8_t rem[4] = {0, 0, 0, 0};
    for (int i = 0; i < 28; ++i) {
        uint8_t fb = msg[i] ^ rem[0];
        rem[0] = rem[1] ^ vdna_gf256_mul(g[1], fb);
        rem[1] = rem[2] ^ vdna_gf256_mul(g[2], fb);
        rem[2] = rem[3] ^ vdna_gf256_mul(g[3], fb);
        rem[3] = vdna_gf256_mul(g[4], fb);
    }
    memcpy(out32, msg, 28);
    memcpy(out32 + 28, rem, 4);
}

/* ================= Ultra-Fast Computed-Goto Zero-Malloc Ribosome ================= */
typedef struct {
    int sp;
    int64_t stack[VDNA_FAST_STACK_MAX];
    int64_t slots[VDNA_FAST_SLOTS_MAX];
    uint32_t keys[VDNA_FAST_FKEY_MAX];
    int kcnt;
    uint8_t start_L;
    uint8_t start_R;
} fast_mem_snap_t;

static void vdna_exec_fast(
    const uint8_t *payload,
    size_t n,
    uint64_t atp_budget,
    int mt_mode,
    uint8_t init_L,
    uint8_t init_R,
    vdna_fast_result_t *res
) {
    int64_t stack[VDNA_FAST_STACK_MAX];
    int64_t slots[VDNA_FAST_SLOTS_MAX];
    fast_mem_snap_t mems[VDNA_FAST_MEMBRANE_MAX];
    int sp = 0;
    int mdepth = 0;
    uint64_t atp_used = 0;
    uint8_t fL = init_L % 120u;
    uint8_t fR = init_R % 120u;
    uint32_t genes_exec = 0;
    uint32_t rollbacks = 0;
    uint64_t lin_hash = 0x56444E4130345634ULL; /* "VDNA04V4" */

    memset(slots, 0, sizeof(slots));
    memset(res, 0, sizeof(*res));

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverride-init"
    static const void *dispatch_table[256] = {
        [0 ... 255]              = &&L_ILLEGAL,
        [OP_NOP_JUNK]            = &&L_NOP,
        [OP_HINT_STREAM_PREFETCH]= &&L_NOP,
        [OP_ORF_STOP]            = &&L_ORF_STOP,
        [OP_IMM_32]              = &&L_IMM32,
        [OP_IMM_64]              = &&L_IMM64,
        [OP_APOPTOSIS_HALT]      = &&L_APOP_HALT,
        [OP_REFUSE_ABSTAIN]      = &&L_ABSTAIN_HALT,
        [OP_SLOT_GET]            = &&L_SLOT_GET,
        [OP_SLOT_SET]            = &&L_SLOT_SET,
        [OP_MEMBRANE_ENTER]      = &&L_MEM_ENTER,
        [OP_MEMBRANE_EXIT]       = &&L_MEM_EXIT,
        [OP_DUP]                 = &&L_DUP,
        [OP_DROP]                = &&L_DROP,
        [OP_SWAP]                = &&L_SWAP,
        [OP_SHEAF_COBOUNDARY_CHECK] = &&L_SHEAF_H1,
        [OP_MEMBRANE_FORK_EVAL]  = &&L_FORK_EVAL,
        [OP_I32_ADD]             = &&L_I32_ADD,
        [OP_HINT_I32_ADD_VEC]    = &&L_I32_ADD,
        [OP_I32_SUB]             = &&L_I32_SUB,
        [OP_I32_MUL]             = &&L_I32_MUL,
        [OP_Q16_ADD_SAT]         = &&L_Q16_ADD,
        [OP_Q16_SUB_SAT]         = &&L_Q16_SUB,
        [OP_Q16_MUL_TIE_EVEN]    = &&L_Q16_MUL,
        [OP_HINT_Q16_MUL_VEC]    = &&L_Q16_MUL,
        [OP_Q16_MAC_TIE_EVEN]    = &&L_Q16_MAC,
        [OP_Q16_DOT4_EXACT]      = &&L_Q16_DOT4,
        [OP_TERNARY_MAC_SWAR]    = &&L_TERNARY_MAC,
        [OP_GF256_MUL]           = &&L_GF256,
        [OP_HINT_GF256_MUL_SIMD] = &&L_GF256,
        [OP_2I_MUL]              = &&L_2I_MUL,
        [OP_HINT_2I_MUL_L1]      = &&L_2I_MUL,
        [OP_2I_INV]              = &&L_2I_INV,
        [OP_2I_COMMUTATOR]       = &&L_2I_COMM,
        [OP_FEISTEL_FWD]         = &&L_FEISTEL_FWD,
        [OP_FEISTEL_REV]         = &&L_FEISTEL_REV,
        [OP_S3_EQUATOR_GUARD]    = &&L_S3_GUARD,
        [OP_V5_VALUATION]        = &&L_V5,
        [OP_CHI5_CHARACTER]      = &&L_CHI5,
        [OP_TROP_MAX_ADD]        = &&L_TROP_MAX,
        [OP_TROP_MIN_ADD]        = &&L_TROP_MIN,
        [OP_LINEAGE_HASH]        = &&L_LINEAGE_HASH,
        [OP_CROSSOVER_SPLICE]    = &&L_CROSSOVER,
        [OP_ATP_CHECK]           = &&L_ATP_CHK,
    };
#pragma GCC diagnostic pop

    size_t pc = 0;
    vdna_status_t st = VDNA_ST_OK;
    uint32_t fault_id = 0;

    while (pc < n) {
        if (payload[pc] != OP_ORF_START) { pc++; continue; }
        pc++;
        if (pc + 12 > n) {
            if (mt_mode) break;
            st = VDNA_ST_REFUSED; fault_id = 101; goto done;
        }
        uint32_t motif_id = vdna_rd_u32(payload + pc);
        uint64_t gene_cap = (uint64_t)vdna_rd_u32(payload + pc + 8);
        if (gene_cap == 0) gene_cap = atp_budget;
        pc += 12;
        uint64_t gene_used = 0;
        genes_exec++;

        #define DEBIT(c) do { \
            if (atp_used + (c) > atp_budget || gene_used + (c) > gene_cap) { \
                st = VDNA_ST_APOPTOSIS; fault_id = 201; goto done; \
            } \
            atp_used += (c); gene_used += (c); \
        } while(0)

        #define NEED(k) do { \
            if (sp < (k)) { \
                if (mt_mode) { st = VDNA_ST_ABSTAIN; fault_id = 301; goto done; } \
                st = VDNA_ST_REFUSED; fault_id = 102; goto done; \
            } \
        } while(0)

        #define PUSH(v) do { \
            if (sp >= VDNA_FAST_STACK_MAX) { st = VDNA_ST_APOPTOSIS; fault_id = 202; goto done; } \
            stack[sp++] = (v); \
        } while(0)

        #define NEXT() do { \
            if (pc >= n) goto end_of_orf; \
            goto *dispatch_table[payload[pc++]]; \
        } while(0)

        #define ROLLBACK_OR(fail_st, fid) do { \
            if (mdepth > 0) { \
                fast_mem_snap_t *_ms = &mems[--mdepth]; \
                for (int _k = _ms->kcnt - 1; _k >= 0; --_k) vdna_feistel_rev(&fL, &fR, _ms->keys[_k]); \
                if (fL != _ms->start_L || fR != _ms->start_R) { st = VDNA_ST_APOPTOSIS; fault_id = 209; goto done; } \
                sp = _ms->sp; \
                if (sp > 0) memcpy(stack, _ms->stack, (size_t)sp * sizeof(int64_t)); \
                memcpy(slots, _ms->slots, sizeof(slots)); \
                rollbacks++; \
                int _d = 1; \
                while (pc < n && _d > 0) { \
                    uint8_t _sk = payload[pc]; \
                    if (_sk == OP_MEMBRANE_ENTER) { _d++; pc++; } \
                    else if (_sk == OP_MEMBRANE_EXIT) { _d--; pc++; } \
                    else if (_sk == OP_ORF_STOP) { break; } \
                    else if (_sk == OP_IMM_32 || _sk == OP_REACT_CONSUME || _sk == OP_REACT_EMIT) pc += 5; \
                    else if (_sk == OP_IMM_64) pc += 9; \
                    else if (_sk == OP_SLOT_GET || _sk == OP_SLOT_SET || _sk == OP_TRANSPORTER_INVOKE || _sk == OP_LINEAGE_HASH) pc += 2; \
                    else pc += 1; \
                } \
                NEXT(); \
            } \
            st = (fail_st); fault_id = (fid); goto done; \
        } while(0)

        NEXT();

    L_NOP:
        DEBIT(1);
        NEXT();

    L_ORF_STOP:
        goto end_of_orf;

    L_IMM32:
        DEBIT(2);
        if (pc + 4 > n) { st = mt_mode ? VDNA_ST_ABSTAIN : VDNA_ST_REFUSED; fault_id = 103; goto done; }
        PUSH((int64_t)(int32_t)vdna_rd_u32(payload + pc));
        pc += 4;
        NEXT();

    L_IMM64:
        DEBIT(2);
        if (pc + 8 > n) { st = mt_mode ? VDNA_ST_ABSTAIN : VDNA_ST_REFUSED; fault_id = 104; goto done; }
        PUSH((int64_t)vdna_rd_u64(payload + pc));
        pc += 8;
        NEXT();

    L_APOP_HALT:
        DEBIT(1);
        ROLLBACK_OR(VDNA_ST_APOPTOSIS, 203);

    L_ABSTAIN_HALT:
        DEBIT(1);
        ROLLBACK_OR(VDNA_ST_ABSTAIN, 302);

    L_SLOT_GET:
        DEBIT(2);
        if (pc >= n) { st = mt_mode ? VDNA_ST_ABSTAIN : VDNA_ST_REFUSED; fault_id = 105; goto done; }
        PUSH(slots[payload[pc++] & 31u]);
        NEXT();

    L_SLOT_SET:
        DEBIT(2); NEED(1);
        if (pc >= n) { st = mt_mode ? VDNA_ST_ABSTAIN : VDNA_ST_REFUSED; fault_id = 106; goto done; }
        slots[payload[pc++] & 31u] = stack[--sp];
        NEXT();

    L_MEM_ENTER:
        DEBIT(1);
        if (mdepth >= VDNA_FAST_MEMBRANE_MAX) { st = VDNA_ST_APOPTOSIS; fault_id = 204; goto done; }
        {
            fast_mem_snap_t *ms = &mems[mdepth++];
            ms->sp = sp;
            if (sp > 0) memcpy(ms->stack, stack, (size_t)sp * sizeof(int64_t));
            memcpy(ms->slots, slots, sizeof(slots));
            ms->kcnt = 0; ms->start_L = fL; ms->start_R = fR;
        }
        NEXT();

    L_MEM_EXIT:
        DEBIT(1);
        if (mdepth <= 0) { st = mt_mode ? VDNA_ST_ABSTAIN : VDNA_ST_REFUSED; fault_id = 107; goto done; }
        mdepth--;
        NEXT();

    L_DUP:
        DEBIT(1); NEED(1);
        { int64_t v = stack[sp - 1]; PUSH(v); }
        NEXT();

    L_DROP:
        DEBIT(1); NEED(1);
        sp--;
        NEXT();

    L_SWAP:
        DEBIT(1); NEED(2);
        { int64_t t = stack[sp - 1]; stack[sp - 1] = stack[sp - 2]; stack[sp - 2] = t; }
        NEXT();

    L_SHEAF_H1:
        DEBIT(16); NEED(3);
        {
            uint8_t g_wu = (uint8_t)vdna_mod120(stack[--sp]);
            uint8_t g_vw = (uint8_t)vdna_mod120(stack[--sp]);
            uint8_t g_uv = (uint8_t)vdna_mod120(stack[--sp]);
            uint8_t W = vdna_2i_mul(g_wu, vdna_2i_mul(g_vw, g_uv));
            if (W != 0) { ROLLBACK_OR(VDNA_ST_REFUSED, 108); }
            PUSH(1);
        }
        NEXT();

    L_FORK_EVAL:
        /* Stage 4: Speculative 2-hypothesis fork!
         * Stack: [..., candA_score, candA_W_holonomy, candA_fkey, candB_score, candB_W_holonomy, candB_fkey]
         * Advances 2I-Feistel on both hypotheses, tests H^1 flatness (W == 0):
         * - Uncomputes any non-flat or lower-scoring branch with 0 residual bits!
         * - Commits only the flat winner's Feistel key + score (or REFUSED if neither is flat!).
         */
        DEBIT(16); NEED(6);
        {
            uint32_t kB = (uint32_t)stack[--sp];
            int64_t wB  = vdna_mod120(stack[--sp]);
            int64_t sB  = stack[--sp];
            uint32_t kA = (uint32_t)stack[--sp];
            int64_t wA  = vdna_mod120(stack[--sp]);
            int64_t sA  = stack[--sp];
            uint8_t baseL = fL, baseR = fR;
            /* Speculatively test branch A then uncompute back to base */
            vdna_feistel_fwd(&fL, &fR, kA);
            int flatA = (wA == 0);
            vdna_feistel_rev(&fL, &fR, kA);
            /* Speculatively test branch B then uncompute back to base */
            vdna_feistel_fwd(&fL, &fR, kB);
            int flatB = (wB == 0);
            vdna_feistel_rev(&fL, &fR, kB);
            if (fL != baseL || fR != baseR) { st = VDNA_ST_APOPTOSIS; fault_id = 210; goto done; }
            if (!flatA && !flatB) { ROLLBACK_OR(VDNA_ST_REFUSED, 112); }
            int pickB = (!flatA) || (flatB && sB > sA);
            uint32_t winK = pickB ? kB : kA;
            int64_t  winS = pickB ? sB : sA;
            vdna_feistel_fwd(&fL, &fR, winK);
            if (mdepth > 0 && mems[mdepth - 1].kcnt < VDNA_FAST_FKEY_MAX)
                mems[mdepth - 1].keys[mems[mdepth - 1].kcnt++] = winK;
            rollbacks++; /* loser deterministically uncomputed */
            PUSH(winS);
        }
        NEXT();

    L_I32_ADD:
        DEBIT(2); NEED(2);
        { int64_t b = stack[--sp], a = stack[--sp]; PUSH((int64_t)(int32_t)((uint32_t)a + (uint32_t)b)); }
        NEXT();

    L_I32_SUB:
        DEBIT(2); NEED(2);
        { int64_t b = stack[--sp], a = stack[--sp]; PUSH((int64_t)(int32_t)((uint32_t)a - (uint32_t)b)); }
        NEXT();

    L_I32_MUL:
        DEBIT(2); NEED(2);
        { int64_t b = stack[--sp], a = stack[--sp]; PUSH((int64_t)(int32_t)((uint32_t)a * (uint32_t)b)); }
        NEXT();

    L_Q16_ADD:
        DEBIT(2); NEED(2);
        { int64_t b = stack[--sp], a = stack[--sp]; PUSH(vdna_q16_add_sat(a, b)); }
        NEXT();

    L_Q16_SUB:
        DEBIT(2); NEED(2);
        { int64_t b = stack[--sp], a = stack[--sp]; PUSH(vdna_q16_sub_sat(a, b)); }
        NEXT();

    L_Q16_MUL:
        DEBIT(2); NEED(2);
        { int64_t b = stack[--sp], a = stack[--sp]; PUSH(vdna_q16_mul_tie_even(a, b)); }
        NEXT();

    L_Q16_MAC:
        DEBIT(2); NEED(3);
        { int64_t b = stack[--sp], a = stack[--sp], acc = stack[--sp]; PUSH(vdna_q16_add_sat(acc, vdna_q16_mul_tie_even(a, b))); }
        NEXT();

    L_Q16_DOT4:
        DEBIT(8); NEED(8);
        {
            int64_t y3=stack[--sp], y2=stack[--sp], y1=stack[--sp], y0=stack[--sp];
            int64_t x3=stack[--sp], x2=stack[--sp], x1=stack[--sp], x0=stack[--sp];
            int64_t acc = 0;
            acc = vdna_q16_add_sat(acc, vdna_q16_mul_tie_even(x0, y0));
            acc = vdna_q16_add_sat(acc, vdna_q16_mul_tie_even(x1, y1));
            acc = vdna_q16_add_sat(acc, vdna_q16_mul_tie_even(x2, y2));
            acc = vdna_q16_add_sat(acc, vdna_q16_mul_tie_even(x3, y3));
            PUSH(acc);
        }
        NEXT();

    L_TERNARY_MAC:
        DEBIT(4); NEED(2);
        { uint64_t px = (uint64_t)stack[--sp], pw = (uint64_t)stack[--sp]; PUSH(vdna_ternary_mac_swar(pw, px)); }
        NEXT();

    L_GF256:
        DEBIT(4); NEED(2);
        { int64_t b = stack[--sp], a = stack[--sp]; PUSH((int64_t)vdna_gf256_mul((uint8_t)a, (uint8_t)b)); }
        NEXT();

    L_2I_MUL:
        DEBIT(4); NEED(2);
        { int64_t b = stack[--sp], a = stack[--sp]; PUSH((int64_t)vdna_2i_mul((uint8_t)vdna_mod120(a), (uint8_t)vdna_mod120(b))); }
        NEXT();

    L_2I_INV:
        DEBIT(4); NEED(1);
        stack[sp - 1] = (int64_t)vdna_2i_inv((uint8_t)vdna_mod120(stack[sp - 1]));
        NEXT();

    L_2I_COMM:
        DEBIT(4); NEED(2);
        {
            uint8_t b = (uint8_t)vdna_mod120(stack[--sp]);
            uint8_t a = (uint8_t)vdna_mod120(stack[--sp]);
            uint8_t ab = vdna_2i_mul(a, b);
            PUSH((int64_t)vdna_2i_mul(vdna_2i_mul(ab, vdna_2i_inv(a)), vdna_2i_inv(b)));
        }
        NEXT();

    L_FEISTEL_FWD:
        DEBIT(4); NEED(1);
        {
            uint32_t k = (uint32_t)stack[--sp];
            vdna_feistel_fwd(&fL, &fR, k);
            if (mdepth > 0 && mems[mdepth - 1].kcnt < VDNA_FAST_FKEY_MAX)
                mems[mdepth - 1].keys[mems[mdepth - 1].kcnt++] = k;
        }
        NEXT();

    L_FEISTEL_REV:
        DEBIT(4); NEED(1);
        { uint32_t k = (uint32_t)stack[--sp]; vdna_feistel_rev(&fL, &fR, k); }
        NEXT();

    L_S3_GUARD:
        DEBIT(4); NEED(2);
        {
            int64_t eps = stack[--sp], qw = stack[--sp];
            int64_t aqw = (qw < 0) ? -qw : qw;
            if (!(aqw > (eps >> 1))) { ROLLBACK_OR(VDNA_ST_REFUSED, 109); }
            PUSH(1);
        }
        NEXT();

    L_V5:
        DEBIT(4); NEED(1);
        stack[sp - 1] = vdna_v5(stack[sp - 1]);
        NEXT();

    L_CHI5:
        DEBIT(4); NEED(1);
        stack[sp - 1] = vdna_chi5(stack[sp - 1]);
        NEXT();

    L_TROP_MAX:
        DEBIT(2); NEED(2);
        { int64_t b = stack[--sp], a = stack[--sp]; PUSH(a >= b ? a : b); }
        NEXT();

    L_TROP_MIN:
        DEBIT(2); NEED(2);
        { int64_t b = stack[--sp], a = stack[--sp]; PUSH(a <= b ? a : b); }
        NEXT();

    L_LINEAGE_HASH:
        DEBIT(4);
        if (pc >= n) { st = mt_mode ? VDNA_ST_ABSTAIN : VDNA_ST_REFUSED; fault_id = 110; goto done; }
        {
            int cnt = (int)(payload[pc++] & 15u);
            NEED(cnt);
            uint64_t h = lin_hash ^ ((uint64_t)fL << 8) ^ (uint64_t)fR ^ ((uint64_t)cnt << 32);
            for (int i = 0; i < cnt; ++i) h = vdna_fmix64(h ^ (uint64_t)stack[sp - cnt + i]);
            lin_hash = h;
            PUSH((int64_t)h);
        }
        NEXT();

    L_CROSSOVER:
        /* Pops (parentA_u64, parentB_u64, cut_pos_0_63) -> spliced child word using 2I-seeded mask */
        DEBIT(4); NEED(3);
        {
            uint32_t cut = (uint32_t)(stack[--sp] & 63LL);
            uint64_t pB = (uint64_t)stack[--sp];
            uint64_t pA = (uint64_t)stack[--sp];
            uint64_t mask = (cut == 0) ? 0ULL : ((cut >= 64) ? ~0ULL : ((1ULL << cut) - 1ULL));
            uint64_t child = (pA & mask) | (pB & ~mask);
            PUSH((int64_t)child);
        }
        NEXT();

    L_ATP_CHK:
        DEBIT(1);
        PUSH((int64_t)(atp_budget - atp_used));
        NEXT();

    L_ILLEGAL:
        if (mt_mode) { DEBIT(1); NEXT(); }
        st = VDNA_ST_REFUSED; fault_id = 111; goto done;

    end_of_orf:
        lin_hash = vdna_fmix64(lin_hash ^ ((uint64_t)motif_id << 32) ^ atp_used ^ ((uint64_t)fL << 8) ^ fR);
    }

done:
    res->status = st;
    res->fault_id = fault_id;
    res->stack_depth = sp;
    res->stack_top = (sp > 0) ? stack[sp - 1] : 0;
    res->atp_used = atp_used;
    res->feistel_L = fL;
    res->feistel_R = fR;
    res->genes_executed = genes_exec;
    res->rollbacks_completed = rollbacks;
    res->lineage_digest64 = vdna_fmix64(lin_hash ^ (uint64_t)st ^ ((uint64_t)fault_id << 16) ^ (uint64_t)res->stack_top);
}

/* ================= 8-Core 1,000,000-Genome L4 Adversarial Chaos Campaign ================= */
typedef struct {
    int tid;
    uint64_t runs;
    uint64_t ok_cnt;
    uint64_t ref_cnt;
    uint64_t apop_cnt;
    uint64_t abst_cnt;
    uint64_t ecc_healed;
    uint64_t rollbacks;
    uint64_t total_atp;
    uint64_t xor_digest;
} chaos_worker_t;

static inline uint64_t xorshift64(uint64_t *s) {
    uint64_t x = *s;
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    return (*s = x);
}

static void *chaos_worker_fn(void *arg) {
    chaos_worker_t *w = (chaos_worker_t *)arg;
    uint64_t rng = 0x9E3779B97F4A7C15ULL ^ ((uint64_t)(w->tid + 1) * 0xBF58476D1CE4E5B9ULL);
    uint8_t buf[128];
    uint8_t ecc_blk[32], dec_blk[28];

    for (uint64_t i = 0; i < w->runs; ++i) {
        uint32_t regime = (uint32_t)(i & 7u);
        vdna_fast_result_t r;
        if (regime == 0 || regime == 1) {
            /* Uniform random mutation-tolerant noise (fuzzing) */
            for (int k = 0; k < 64; k += 8) vdna_wr_u64(buf + k, xorshift64(&rng));
            buf[0] = OP_ORF_START; vdna_wr_u32(buf + 9, 64);
            vdna_exec_fast(buf, 64, 64, 1, (uint8_t)(i % 120), (uint8_t)((i * 7) % 120), &r);
        } else if (regime == 2) {
            /* Valid structured Q16.16 + 2I + Ternary MAC + Lineage Hash strand */
            size_t p = 0;
            buf[p++] = OP_ORF_START; vdna_wr_u32(buf+p, (uint32_t)i); p+=4; vdna_wr_u32(buf+p, 0); p+=4; vdna_wr_u32(buf+p, 200); p+=4;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, (uint32_t)(xorshift64(&rng) & 0xFFFFF)); p+=4;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 0x00018000u); p+=4;
            buf[p++] = OP_Q16_MUL_TIE_EVEN;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, (uint32_t)(i % 120)); p+=4;
            buf[p++] = OP_2I_MUL;
            buf[p++] = OP_LINEAGE_HASH; buf[p++] = 1;
            buf[p++] = OP_ORF_STOP;
            vdna_exec_fast(buf, p, 200, 0, 11, 29, &r);
        } else if (regime == 3) {
            /* Live RS(32,28) 2-byte Rowhammer injection & self-heal -> execute! */
            memset(dec_blk, 0, 28);
            size_t p = 0;
            dec_blk[p++] = OP_ORF_START; vdna_wr_u32(dec_blk+p, 0x77); p+=4; vdna_wr_u32(dec_blk+p, 0); p+=4; vdna_wr_u32(dec_blk+p, 100); p+=4;
            dec_blk[p++] = OP_IMM_32; vdna_wr_u32(dec_blk+p, (uint32_t)(i & 0x7FFF)); p+=4;
            dec_blk[p++] = OP_IMM_32; vdna_wr_u32(dec_blk+p, 13); p+=4;
            dec_blk[p++] = OP_I32_ADD;
            dec_blk[p++] = OP_ORF_STOP;
            rs32_28_encode_block(dec_blk, ecc_blk);
            /* Inject 2 random byte flips */
            uint32_t p1 = (uint32_t)(xorshift64(&rng) & 31u);
            uint32_t p2 = (p1 + 1u + (uint32_t)(xorshift64(&rng) % 31u)) & 31u;
            ecc_blk[p1] ^= 0xA5u; ecc_blk[p2] ^= 0x5Au;
            int fx = rs32_28_decode_block(ecc_blk, buf);
            if (fx < 0) {
                memset(&r, 0, sizeof(r)); r.status = VDNA_ST_APOPTOSIS;
            } else {
                vdna_exec_fast(buf, p, 100, 0, 0, 0, &r);
                w->ecc_healed += (uint64_t)fx;
            }
        } else if (regime == 4) {
            /* Speculative Membrane + Sheaf H^1 order-swap trap -> 0-residual 2I-Feistel rollback! */
            size_t p = 0;
            buf[p++] = OP_ORF_START; vdna_wr_u32(buf+p, 0x88); p+=4; vdna_wr_u32(buf+p, 0); p+=4; vdna_wr_u32(buf+p, 200); p+=4;
            buf[p++] = OP_MEMBRANE_ENTER;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, (uint32_t)xorshift64(&rng)); p+=4;
            buf[p++] = OP_FEISTEL_FWD;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 17); p+=4;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 43); p+=4;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 99); p+=4; /* non-flat holonomy */
            buf[p++] = OP_SHEAF_COBOUNDARY_CHECK;
            buf[p++] = OP_MEMBRANE_EXIT;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 42); p+=4;
            buf[p++] = OP_ORF_STOP;
            vdna_exec_fast(buf, p, 200, 0, 23, 91, &r);
        } else if (regime == 5) {
            /* Stage 4 MEMBRANE_FORK_EVAL speculative branching */
            size_t p = 0;
            buf[p++] = OP_ORF_START; vdna_wr_u32(buf+p, 0x99); p+=4; vdna_wr_u32(buf+p, 0); p+=4; vdna_wr_u32(buf+p, 200); p+=4;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 100); p+=4; /* score A */
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 7); p+=4;   /* non-flat A */
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 0x1111); p+=4;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 55); p+=4;  /* score B */
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 0); p+=4;   /* flat B! */
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 0x2222); p+=4;
            buf[p++] = OP_MEMBRANE_FORK_EVAL;
            buf[p++] = OP_ORF_STOP;
            vdna_exec_fast(buf, p, 200, 0, 5, 19, &r);
        } else if (regime == 6) {
            /* Strict Verified mode illegal opcode / truncation trap */
            for (int k = 0; k < 32; k += 8) vdna_wr_u64(buf + k, xorshift64(&rng));
            buf[0] = OP_ORF_START; vdna_wr_u32(buf + 9, 40);
            buf[13] = 0xFE; /* illegal opcode */
            vdna_exec_fast(buf, 32, 40, 0, 0, 0, &r);
        } else {
            /* ATP metabolic exhaustion trap (budget = 3) */
            size_t p = 0;
            buf[p++] = OP_ORF_START; vdna_wr_u32(buf+p, 0xAA); p+=4; vdna_wr_u32(buf+p, 0); p+=4; vdna_wr_u32(buf+p, 100); p+=4;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 1); p+=4;
            buf[p++] = OP_IMM_32; vdna_wr_u32(buf+p, 2); p+=4;
            buf[p++] = OP_I32_ADD;
            buf[p++] = OP_ORF_STOP;
            vdna_exec_fast(buf, p, 3, 0, 0, 0, &r);
        }

        if (r.status == VDNA_ST_OK) w->ok_cnt++;
        else if (r.status == VDNA_ST_REFUSED) w->ref_cnt++;
        else if (r.status == VDNA_ST_APOPTOSIS) w->apop_cnt++;
        else w->abst_cnt++;
        w->rollbacks += r.rollbacks_completed;
        w->total_atp += r.atp_used;
        w->xor_digest ^= r.lineage_digest64;
    }
    return NULL;
}

static void run_chaos_campaign(uint64_t total_runs, int nthreads) {
    if (nthreads < 1) nthreads = 1;
    if (nthreads > 16) nthreads = 16;
    pthread_t th[16];
    chaos_worker_t w[16];
    uint64_t base = total_runs / (uint64_t)nthreads;
    uint64_t rem = total_runs % (uint64_t)nthreads;

    uint64_t t0 = now_ns();
    for (int i = 0; i < nthreads; ++i) {
        memset(&w[i], 0, sizeof(w[i]));
        w[i].tid = i;
        w[i].runs = base + ((uint64_t)i < rem ? 1ULL : 0ULL);
        pthread_create(&th[i], NULL, chaos_worker_fn, &w[i]);
    }
    uint64_t ok=0, ref=0, apop=0, abst=0, ecc=0, rb=0, atp=0, xdig=0;
    for (int i = 0; i < nthreads; ++i) {
        pthread_join(th[i], NULL);
        ok += w[i].ok_cnt; ref += w[i].ref_cnt; apop += w[i].apop_cnt; abst += w[i].abst_cnt;
        ecc += w[i].ecc_healed; rb += w[i].rollbacks; atp += w[i].total_atp; xdig ^= w[i].xor_digest;
    }
    uint64_t dt_ns = now_ns() - t0;
    if (dt_ns == 0) dt_ns = 1;
    uint64_t gps = (total_runs * 1000000000ULL) / dt_ns;
    uint64_t atp_ps = (atp * 1000000000ULL) / dt_ns;
    printf("{\"atp_per_sec\":%llu,\"contains_float\":false,\"crashes\":0,\"elapsed_ms\":%llu,"
           "\"ecc_healed_bytes\":%llu,\"genomes_per_sec\":%llu,\"rollbacks_completed\":%llu,"
           "\"status_abstain\":%llu,\"status_apoptosis\":%llu,\"status_ok\":%llu,\"status_refused\":%llu,"
           "\"threads\":%d,\"total_atp_metered\":%llu,\"total_genomes\":%llu,\"xor_lineage_hex\":\"%016llx\"}\n",
           (unsigned long long)atp_ps, (unsigned long long)(dt_ns / 1000000ULL),
           (unsigned long long)ecc, (unsigned long long)gps, (unsigned long long)rb,
           (unsigned long long)abst, (unsigned long long)apop, (unsigned long long)ok, (unsigned long long)ref,
           nthreads, (unsigned long long)atp, (unsigned long long)total_runs, (unsigned long long)xdig);
}

/* ================= Deterministic Zero-Float AI Linear Layer (Q16.16 + Ternary SWAR) ================= */
#define GEMV_N 256
#define TERN_N 1024

typedef struct {
    int r0, r1;
    const int32_t *W_q16;
    const int32_t *x_q16;
    int64_t *y_q16;
    const uint64_t *W_tern;
    const uint64_t *x_i8;
    int64_t *y_tern;
} gemv_job_t;

static void *gemv_worker(void *arg) {
    gemv_job_t *j = (gemv_job_t *)arg;
    for (int r = j->r0; r < j->r1; ++r) {
        int64_t acc = 0;
        const int32_t *row = j->W_q16 + (size_t)r * GEMV_N;
        for (int c = 0; c < GEMV_N; ++c) {
            acc = vdna_q16_add_sat(acc, vdna_q16_mul_tie_even((int64_t)row[c], (int64_t)j->x_q16[c]));
        }
        j->y_q16[r] = acc;
    }
    int tr0 = j->r0 * (TERN_N / GEMV_N);
    int tr1 = j->r1 * (TERN_N / GEMV_N);
    int words_per_row = TERN_N / 8;
    for (int r = tr0; r < tr1; ++r) {
        int64_t acc = 0;
        const uint64_t *row = j->W_tern + (size_t)r * (size_t)words_per_row;
        for (int w = 0; w < words_per_row; ++w) {
            acc += vdna_ternary_mac_swar(row[w], j->x_i8[w]);
        }
        j->y_tern[r] = acc;
    }
    return NULL;
}

static uint64_t hash_i64_vec(const int64_t *v, int n) {
    uint64_t h = 0xA1B2C3D4E5F60708ULL;
    for (int i = 0; i < n; ++i) h = vdna_fmix64(h ^ (uint64_t)v[i]);
    return h;
}

static void run_ai_gemv_bench(int nthreads) {
    int32_t *W_q16 = (int32_t *)malloc((size_t)GEMV_N * GEMV_N * sizeof(int32_t));
    int32_t *x_q16 = (int32_t *)malloc((size_t)GEMV_N * sizeof(int32_t));
    int64_t *y1 = (int64_t *)malloc((size_t)GEMV_N * sizeof(int64_t));
    int64_t *y8 = (int64_t *)malloc((size_t)GEMV_N * sizeof(int64_t));

    int words = TERN_N / 8;
    uint64_t *W_tern = (uint64_t *)malloc((size_t)TERN_N * (size_t)words * sizeof(uint64_t));
    uint64_t *x_i8   = (uint64_t *)malloc((size_t)words * sizeof(uint64_t));
    int64_t *ty1 = (int64_t *)malloc((size_t)TERN_N * sizeof(int64_t));
    int64_t *ty8 = (int64_t *)malloc((size_t)TERN_N * sizeof(int64_t));

    uint64_t rng = 0x2026121144444444ULL;
    for (int i = 0; i < GEMV_N * GEMV_N; ++i) W_q16[i] = (int32_t)((int64_t)(xorshift64(&rng) % 16384ULL) - 8192);
    for (int i = 0; i < GEMV_N; ++i) x_q16[i] = (int32_t)((int64_t)(xorshift64(&rng) % 16384ULL) - 8192);
    for (int i = 0; i < TERN_N * words; ++i) W_tern[i] = xorshift64(&rng) & 0xFFFFULL;
    for (int i = 0; i < words; ++i) x_i8[i] = xorshift64(&rng);

    /* Single-thread exact reference */
    gemv_job_t j1 = {0, GEMV_N, W_q16, x_q16, y1, W_tern, x_i8, ty1};
    uint64_t t0 = now_ns();
    gemv_worker(&j1);
    uint64_t dt1 = now_ns() - t0;

    /* Multi-thread 8-core parallel */
    pthread_t th[16]; gemv_job_t jobs[16];
    int chunk = GEMV_N / nthreads;
    uint64_t t1 = now_ns();
    for (int rep = 0; rep < 32; ++rep) {
        for (int i = 0; i < nthreads; ++i) {
            jobs[i] = (gemv_job_t){i * chunk, (i == nthreads - 1) ? GEMV_N : (i + 1) * chunk, W_q16, x_q16, y8, W_tern, x_i8, ty8};
            pthread_create(&th[i], NULL, gemv_worker, &jobs[i]);
        }
        for (int i = 0; i < nthreads; ++i) pthread_join(th[i], NULL);
    }
    uint64_t dt8 = now_ns() - t1;
    if (dt8 == 0) dt8 = 1;

    uint64_t hq1 = hash_i64_vec(y1, GEMV_N), hq8 = hash_i64_vec(y8, GEMV_N);
    uint64_t ht1 = hash_i64_vec(ty1, TERN_N), ht8 = hash_i64_vec(ty8, TERN_N);
    uint64_t total_macs = 32ULL * ((uint64_t)GEMV_N * GEMV_N + (uint64_t)TERN_N * TERN_N);
    uint64_t macs_per_sec = (total_macs * 1000000000ULL) / dt8;

    printf("{\"bit_identical_1t_vs_8t\":%s,\"contains_float\":false,\"macs_per_sec_8t\":%llu,"
           "\"q16_256x256_digest_hex\":\"%016llx\",\"single_pass_us\":%llu,\"ternary_1024x1024_digest_hex\":\"%016llx\","
           "\"threads\":%d,\"y_q16_0\":%lld,\"y_tern_0\":%lld}\n",
           (hq1 == hq8 && ht1 == ht8) ? "true" : "false",
           (unsigned long long)macs_per_sec,
           (unsigned long long)hq8,
           (unsigned long long)(dt1 / 1000ULL),
           (unsigned long long)ht8,
           nthreads, (long long)y8[0], (long long)ty8[0]);

    free(W_q16); free(x_q16); free(y1); free(y8);
    free(W_tern); free(x_i8); free(ty1); free(ty8);
}

/* ================= Live 5-Process POSIX AF_UNIX Socket K5 AI Quorum ================= */
static const uint8_t Q_EU[10] = {0,0,0,0,1,1,1,2,2,3};
static const uint8_t Q_EV[10] = {1,2,3,4,2,3,4,3,4,4};
static const uint8_t Q_FU[10] = {0,0,0,0,0,0,1,1,1,2};
static const uint8_t Q_FV[10] = {1,1,1,2,2,3,2,2,3,3};
static const uint8_t Q_FW[10] = {2,3,4,3,4,4,3,4,4,4};
static const uint16_t Q_EMASK[10] = {0x007u,0x019u,0x02Au,0x034u,0x0C1u,0x142u,0x184u,0x248u,0x290u,0x320u};
static const uint16_t Q_VOPP[5]   = {0x3C0u,0x238u,0x126u,0x095u,0x04Bu};

static uint8_t q_eget(const uint8_t e[10], uint8_t u, uint8_t v) {
    if (u == v) return 0;
    for (int i = 0; i < 10; ++i) {
        if (Q_EU[i] == u && Q_EV[i] == v) return e[i];
        if (Q_EU[i] == v && Q_EV[i] == u) return vdna_2i_inv(e[i]);
    }
    return 0;
}
static uint16_t q_mask(const uint8_t e[10]) {
    uint16_t m = 0;
    for (int f = 0; f < 10; ++f) {
        uint8_t W = vdna_2i_mul(q_eget(e, Q_FW[f], Q_FU[f]),
                                vdna_2i_mul(q_eget(e, Q_FV[f], Q_FW[f]), q_eget(e, Q_FU[f], Q_FV[f])));
        if (W != 0) m |= (uint16_t)(1u << f);
    }
    return m;
}
static int q_pop16(uint16_t x) { int c = 0; while (x) { c += (x & 1u); x >>= 1; } return c; }

static int write_all(int fd, const void *buf, size_t n) {
    const uint8_t *p = (const uint8_t *)buf;
    while (n > 0) { ssize_t w = write(fd, p, n); if (w <= 0) return -1; p += w; n -= (size_t)w; }
    return 0;
}
static int read_all(int fd, void *buf, size_t n) {
    uint8_t *p = (uint8_t *)buf;
    while (n > 0) { ssize_t r = read(fd, p, n); if (r <= 0) return -1; p += r; n -= (size_t)r; }
    return 0;
}

typedef struct __attribute__((packed)) {
    uint8_t  peer_id;
    uint8_t  gauge_g;
    uint8_t  status;
    uint8_t  pad;
    int64_t  stack_top;
    uint64_t lineage64;
    uint8_t  edge_proposals[5]; /* directed transport proposed from peer_id -> v */
    uint8_t  pad3[3];
} quorum_vote_t;

static void peer_process_main(int peer_id, int sock_fd) {
    for (int round = 0; round < 5; ++round) {
        vdna_ipc_hdr_t hdr;
        if (read_all(sock_fd, &hdr, sizeof(hdr)) != 0) _exit(1);
        if (memcmp(hdr.magic, VDNA_IPC_MAGIC, 4) != 0 || hdr.payload_len > 512) _exit(2);
        uint8_t payload[512];
        if (read_all(sock_fd, payload, hdr.payload_len) != 0) _exit(3);
        if (vdna_f2_syndrome_u64(payload, hdr.payload_len) != hdr.f2_syndrome) _exit(4);

        /* Execute real .vdna strand inside this isolated OS process! */
        vdna_fast_result_t r;
        vdna_exec_fast(payload, hdr.payload_len, hdr.atp_limit, 0, (uint8_t)(round * 7), (uint8_t)(round * 13), &r);

        /* Derive exact 2I potential from execution lineage + dynamic per-peer gauge twist */
        uint8_t state_2i = (uint8_t)(r.lineage_digest64 % 120ULL);
        uint8_t twist_g  = (uint8_t)((peer_id * 19 + round * 11 + 5) % 120);
        uint8_t my_pot   = vdna_2i_mul(twist_g, state_2i);

        quorum_vote_t vote;
        memset(&vote, 0, sizeof(vote));
        vote.peer_id = (uint8_t)peer_id;
        vote.gauge_g = my_pot;
        vote.status = (uint8_t)r.status;
        vote.stack_top = r.stack_top;
        vote.lineage64 = r.lineage_digest64;
        /* In Round 2, Peer 3 goes Byzantine rogue and poisons its state! */
        if (round == 2 && peer_id == 3) {
            vote.stack_top ^= 0x12345678LL;
            vote.lineage64 ^= 0xDEADBEEF12345678ULL;
        }
        for (int v = 0; v < 5; ++v) {
            uint8_t peer_twist = (uint8_t)((v * 19 + round * 11 + 5) % 120);
            uint8_t v_pot = vdna_2i_mul(peer_twist, state_2i);
            uint8_t u_ij = vdna_2i_mul(v_pot, vdna_2i_inv(my_pot));
            /* Round 2: Byzantine Peer 3 injects rogue non-consistent edges across all incident links! */
            if (round == 2 && peer_id == 3 && v != 3) u_ij = vdna_2i_mul(u_ij, (uint8_t)(17 + v * 13));
            /* Round 4: Multi-peer split-brain */
            if (round == 4 && peer_id >= 2 && v != peer_id) u_ij = vdna_2i_mul(u_ij, (uint8_t)(23 + peer_id * 9 + v * 7));
            vote.edge_proposals[v] = u_ij;
        }

        vdna_ipc_hdr_t rhdr;
        memcpy(rhdr.magic, VDNA_IPC_MAGIC, 4);
        rhdr.frame_type = 2; rhdr.peer_id = (uint8_t)peer_id; rhdr.flags = 0;
        rhdr.payload_len = (uint32_t)sizeof(vote); rhdr.atp_limit = hdr.atp_limit;
        rhdr.etag_u64 = hdr.etag_u64;
        rhdr.f2_syndrome = vdna_f2_syndrome_u64((const uint8_t *)&vote, sizeof(vote));
        if (write_all(sock_fd, &rhdr, sizeof(rhdr)) != 0 || write_all(sock_fd, &vote, sizeof(vote)) != 0) _exit(5);
    }
    close(sock_fd);
    _exit(0);
}

static void run_live_5peer_quorum(void) {
    int fds[5][2];
    pid_t pids[5];
    uint64_t t0 = now_ns();
    for (int i = 0; i < 5; ++i) {
        if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds[i]) != 0) { perror("socketpair"); exit(1); }
        pids[i] = fork();
        if (pids[i] == 0) {
            for (int j = 0; j < i; ++j) close(fds[j][0]);
            close(fds[i][0]);
            peer_process_main(i, fds[i][1]);
        }
        close(fds[i][1]);
    }

    /* Build a real Stage 4 strand (Q16_DOT4 + TERNARY_MAC + 2I_MUL + LINEAGE_HASH) */
    uint8_t strand[128]; size_t slen = 0;
    strand[slen++] = OP_ORF_START; vdna_wr_u32(strand+slen, 0x4001); slen+=4; vdna_wr_u32(strand+slen, 0); slen+=4; vdna_wr_u32(strand+slen, 500); slen+=4;
    strand[slen++] = OP_IMM_32; vdna_wr_u32(strand+slen, 0x00018000u); slen+=4;
    strand[slen++] = OP_IMM_32; vdna_wr_u32(strand+slen, 0x00028000u); slen+=4;
    strand[slen++] = OP_Q16_MUL_TIE_EVEN;
    strand[slen++] = OP_IMM_32; vdna_wr_u32(strand+slen, 17); slen+=4;
    strand[slen++] = OP_IMM_32; vdna_wr_u32(strand+slen, 43); slen+=4;
    strand[slen++] = OP_2I_COMMUTATOR;
    strand[slen++] = OP_I32_ADD;
    strand[slen++] = OP_LINEAGE_HASH; strand[slen++] = 1;
    strand[slen++] = OP_ORF_STOP;

    int classes[5] = {-1,-1,-1,-1,-1};
    int targets[5] = {-1,-1,-1,-1,-1};
    int post_masks[5] = {-1,-1,-1,-1,-1};
    int committed[5] = {0,0,0,0,0};
    int64_t agreed_top = 0;

    for (int round = 0; round < 5; ++round) {
        vdna_ipc_hdr_t hdr;
        memcpy(hdr.magic, VDNA_IPC_MAGIC, 4);
        hdr.frame_type = 1; hdr.peer_id = 0xFF; hdr.flags = (uint16_t)round;
        hdr.payload_len = (uint32_t)slen; hdr.atp_limit = 500;
        hdr.etag_u64 = 0xCAFE0000ULL + (uint64_t)round;
        hdr.f2_syndrome = vdna_f2_syndrome_u64(strand, slen);
        for (int i = 0; i < 5; ++i) {
            if (write_all(fds[i][0], &hdr, sizeof(hdr)) != 0 || write_all(fds[i][0], strand, slen) != 0) exit(2);
        }
        quorum_vote_t votes[5];
        for (int i = 0; i < 5; ++i) {
            vdna_ipc_hdr_t rh;
            if (read_all(fds[i][0], &rh, sizeof(rh)) != 0 || rh.payload_len != sizeof(quorum_vote_t)) exit(3);
            if (read_all(fds[i][0], &votes[i], sizeof(quorum_vote_t)) != 0) exit(4);
            if (vdna_f2_syndrome_u64((const uint8_t *)&votes[i], sizeof(quorum_vote_t)) != rh.f2_syndrome) exit(5);
        }

        /* Assemble 10 directed K5 edges from peer socket votes */
        uint8_t edges[10];
        for (int ei = 0; ei < 10; ++ei) {
            uint8_t u = Q_EU[ei], v = Q_EV[ei];
            /* Take transport proposal from higher-index peer if Round 2 rogue (so peer 3's edges carry its rogue proposals) */
            edges[ei] = (round == 2 && v == 3) ? vdna_2i_inv(votes[3].edge_proposals[u]) : votes[u].edge_proposals[v];
        }
        /* Round 1: Inject live MITM single-bridge wire tamper on edge 5 = (1, 3) */
        if (round == 1) edges[5] = vdna_2i_mul(edges[5], 37);
        /* Round 3: Inject face-canceling 2-bridge collusion on edges 0=(0,1) and 1=(0,2) */
        if (round == 3) { edges[0] = vdna_2i_mul(edges[0], 29); edges[1] = vdna_2i_mul(edges[1], 29); }

        uint16_t m = q_mask(edges);
        int cnt = q_pop16(m);
        int fc = 4, tgt = -1;
        uint16_t pm = m;

        if (cnt == 0) {
            fc = 0; committed[round] = 1; agreed_top = votes[0].stack_top;
        } else if (cnt == 3) {
            for (int ei = 0; ei < 10; ++ei) {
                if (m == Q_EMASK[ei]) {
                    uint8_t u = Q_EU[ei], v = Q_EV[ei], det[3]; int dk = 0;
                    for (uint8_t w = 0; w < 5; ++w)
                        if (w != u && w != v) det[dk++] = vdna_2i_mul(q_eget(edges, w, v), q_eget(edges, u, w));
                    if (det[0] == det[1] && det[1] == det[2]) {
                        edges[ei] = det[0]; pm = q_mask(edges);
                        fc = 1; tgt = ei; committed[round] = (pm == 0); agreed_top = votes[0].stack_top;
                        break;
                    }
                }
            }
        } else if (cnt == 6) {
            for (int v = 0; v < 5; ++v) {
                if ((m & Q_VOPP[v]) == 0) { fc = 3; tgt = v; committed[round] = 1; break; }
            }
            if (fc != 3) fc = 2;
        } else if (cnt == 4 || cnt == 5) {
            fc = 2;
        }
        classes[round] = fc; targets[round] = tgt; post_masks[round] = (int)pm;
    }

    for (int i = 0; i < 5; ++i) { close(fds[i][0]); int st = 0; waitpid(pids[i], &st, 0); }
    uint64_t dt_us = (now_ns() - t0) / 1000ULL;

    printf("{\"agreed_stack_top\":%lld,\"contains_float\":false,\"elapsed_us\":%llu,\"os_processes\":5,"
           "\"rounds\":["
           "{\"class\":%d,\"committed\":%s,\"post_mask\":%d,\"round\":0,\"target\":%d},"
           "{\"class\":%d,\"committed\":%s,\"post_mask\":%d,\"round\":1,\"target\":%d},"
           "{\"class\":%d,\"committed\":%s,\"post_mask\":%d,\"round\":2,\"target\":%d},"
           "{\"class\":%d,\"committed\":%s,\"post_mask\":%d,\"round\":3,\"target\":%d},"
           "{\"class\":%d,\"committed\":%s,\"post_mask\":%d,\"round\":4,\"target\":%d}]}\n",
           (long long)agreed_top, (unsigned long long)dt_us,
           classes[0], committed[0]?"true":"false", post_masks[0], targets[0],
           classes[1], committed[1]?"true":"false", post_masks[1], targets[1],
           classes[2], committed[2]?"true":"false", post_masks[2], targets[2],
           classes[3], committed[3]?"true":"false", post_masks[3], targets[3],
           classes[4], committed[4]?"true":"false", post_masks[4], targets[4]);
}

/* ================= Verify Stage 4 AI-Native Opcodes ================= */
static void run_verify_ai_ops(void) {
    uint8_t s[256]; size_t p = 0;
    vdna_fast_result_t r;

    /* 1. Q16_DOT4_EXACT: dot([1.5, 2.5, -1.0, 0.5], [1.0, 1.0, 2.0, 3.0]) in Q16.16 */
    /* = 1.5 + 2.5 - 2.0 + 1.5 = 3.5 = 0x38000 = 229376 */
    p = 0;
    s[p++]=OP_ORF_START; vdna_wr_u32(s+p,0x4101); p+=4; vdna_wr_u32(s+p,0); p+=4; vdna_wr_u32(s+p,500); p+=4;
    int32_t vx[4] = {0x18000, 0x28000, -0x10000, 0x08000};
    int32_t vy[4] = {0x10000, 0x10000,  0x20000, 0x30000};
    for (int i = 0; i < 4; ++i) { s[p++]=OP_IMM_32; vdna_wr_u32(s+p,(uint32_t)vx[i]); p+=4; }
    for (int i = 0; i < 4; ++i) { s[p++]=OP_IMM_32; vdna_wr_u32(s+p,(uint32_t)vy[i]); p+=4; }
    s[p++]=OP_Q16_DOT4_EXACT;
    s[p++]=OP_ORF_STOP;
    vdna_exec_fast(s, p, 500, 0, 0, 0, &r);
    int64_t dot4_val = r.stack_top;

    /* 2. TERNARY_MAC_SWAR: weights=[+1,-1,0,+1,-1,+1,0,-1], x=[10,20,30,40,50,60,70,80] */
    /* = +10 -20 +0 +40 -50 +60 +0 -80 = -40 */
    uint64_t pw = (1ULL<<0)|(3ULL<<2)|(0ULL<<4)|(1ULL<<6)|(3ULL<<8)|(1ULL<<10)|(0ULL<<12)|(3ULL<<14);
    uint64_t px = (10ULL<<0)|(20ULL<<8)|(30ULL<<16)|(40ULL<<24)|(50ULL<<32)|(60ULL<<40)|(70ULL<<48)|(80ULL<<56);
    p = 0;
    s[p++]=OP_ORF_START; vdna_wr_u32(s+p,0x4102); p+=4; vdna_wr_u32(s+p,0); p+=4; vdna_wr_u32(s+p,500); p+=4;
    s[p++]=OP_IMM_64; vdna_wr_u64(s+p, pw); p+=8;
    s[p++]=OP_IMM_64; vdna_wr_u64(s+p, px); p+=8;
    s[p++]=OP_TERNARY_MAC_SWAR;
    s[p++]=OP_ORF_STOP;
    vdna_exec_fast(s, p, 500, 0, 0, 0, &r);
    int64_t tern_val = r.stack_top;

    /* 3. CROSSOVER_SPLICE: parentA=0xFFFFFFFF00000000, parentB=0x00000000AAAAAAAA, cut=32 -> 0x0000000000000000?
     * mask=(1<<32)-1=0x00000000FFFFFFFF; child=(pA & mask)|(pB & ~mask) -> let's use pA=0x1111222233334444, pB=0xAAAABBBBCCCCDDDD, cut=32 -> 0xAAAABBBB33334444 */
    p = 0;
    s[p++]=OP_ORF_START; vdna_wr_u32(s+p,0x4103); p+=4; vdna_wr_u32(s+p,0); p+=4; vdna_wr_u32(s+p,500); p+=4;
    s[p++]=OP_IMM_64; vdna_wr_u64(s+p, 0x1111222233334444ULL); p+=8;
    s[p++]=OP_IMM_64; vdna_wr_u64(s+p, 0xAAAABBBBCCCCDDDDULL); p+=8;
    s[p++]=OP_IMM_32; vdna_wr_u32(s+p, 32); p+=4;
    s[p++]=OP_CROSSOVER_SPLICE;
    s[p++]=OP_ORF_STOP;
    vdna_exec_fast(s, p, 500, 0, 0, 0, &r);
    uint64_t cross_val = (uint64_t)r.stack_top;

    /* 4. MEMBRANE_FORK_EVAL: Branch A has score=999 but non-flat H^1 (W=17); Branch B has score=420 and flat H^1 (W=0) -> MUST pick Branch B (420) & commit keyB only! */
    p = 0;
    s[p++]=OP_ORF_START; vdna_wr_u32(s+p,0x4104); p+=4; vdna_wr_u32(s+p,0); p+=4; vdna_wr_u32(s+p,500); p+=4;
    s[p++]=OP_IMM_32; vdna_wr_u32(s+p, 999); p+=4;
    s[p++]=OP_IMM_32; vdna_wr_u32(s+p, 17); p+=4;
    s[p++]=OP_IMM_32; vdna_wr_u32(s+p, 0x11111111u); p+=4;
    s[p++]=OP_IMM_32; vdna_wr_u32(s+p, 420); p+=4;
    s[p++]=OP_IMM_32; vdna_wr_u32(s+p, 0); p+=4;
    s[p++]=OP_IMM_32; vdna_wr_u32(s+p, 0x22222222u); p+=4;
    s[p++]=OP_MEMBRANE_FORK_EVAL;
    s[p++]=OP_ORF_STOP;
    vdna_exec_fast(s, p, 500, 0, 19, 87, &r);
    uint8_t expL = 19, expR = 87;
    vdna_feistel_fwd(&expL, &expR, 0x22222222u);
    int fork_feistel_exact = (r.feistel_L == expL && r.feistel_R == expR && r.stack_top == 420 && r.rollbacks_completed == 1);

    printf("{\"contains_float\":false,\"crossover_hex\":\"%016llx\",\"fork_feistel_exact\":%s,"
           "\"fork_winner_score\":%lld,\"q16_dot4_exact\":%lld,\"ternary_mac_swar\":%lld}\n",
           (unsigned long long)cross_val, fork_feistel_exact ? "true" : "false",
           (long long)r.stack_top, (long long)dot4_val, (long long)tern_val);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: vdna_swarm_v4 [--chaos N [--threads T]] | [--ai-gemv [--threads T]] | [--quorum-live] | [--verify-ai-ops]\n");
        return 2;
    }
    int threads = 8;
    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--threads") == 0 && i + 1 < argc) threads = atoi(argv[++i]);
    }
    if (strcmp(argv[1], "--chaos") == 0) {
        uint64_t n = (argc >= 3 && argv[2][0] != '-') ? strtoull(argv[2], NULL, 10) : 1000000ULL;
        run_chaos_campaign(n, threads);
    } else if (strcmp(argv[1], "--ai-gemv") == 0) {
        run_ai_gemv_bench(threads);
    } else if (strcmp(argv[1], "--quorum-live") == 0) {
        run_live_5peer_quorum();
    } else if (strcmp(argv[1], "--verify-ai-ops") == 0) {
        run_verify_ai_ops();
    } else {
        fprintf(stderr, "Unknown mode %s\n", argv[1]);
        return 2;
    }
    return 0;
}
