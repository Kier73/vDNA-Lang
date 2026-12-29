/*
 * Native C11 Zero-Float CLI Harness for vDNA-Lang Multi-Tile Streaming Runtime.
 * Reads raw_len (u32 LE) + rs_stream bytes from stdin, executes vdna_mt_execute_rs_stream(),
 * and prints strictly zero-float canonical JSON result (with hi32/lo32 JS-safe folding).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "vdna_multitile_v4.h"

static uint8_t s_rs_buf[VDNA_MT_MAX_RS_BYTES];
static int32_t s_out_vec[VDNA_MT_MAX_WIDTH];

int main(void) {
    uint8_t hdr[8];
    if (fread(hdr, 1u, 8u, stdin) != 8u) {
        fprintf(stderr, "short stdin header\n");
        return 2;
    }
    uint32_t raw_len = vdna_mt_rd_u32(hdr);
    uint32_t rs_len  = vdna_mt_rd_u32(hdr + 4u);
    if (rs_len > VDNA_MT_MAX_RS_BYTES) {
        fprintf(stderr, "rs_len exceeds capacity\n");
        return 3;
    }
    if (fread(s_rs_buf, 1u, rs_len, stdin) != rs_len) {
        fprintf(stderr, "short rs stream\n");
        return 4;
    }
    vdna_mt_result_t res;
    uint32_t rc = vdna_mt_execute_rs_stream(s_rs_buf, rs_len, raw_len, s_out_vec, VDNA_MT_MAX_WIDTH, &res);

    char hex[65];
    static const char HEXC[16] = "0123456789abcdef";
    for (uint32_t i = 0; i < 32u; ++i) {
        hex[i * 2u]      = HEXC[(res.output_sha256[i] >> 4) & 0xFu];
        hex[i * 2u + 1u] = HEXC[res.output_sha256[i] & 0xFu];
    }
    hex[64] = '\0';

    printf(
        "{\"contains_float\":false,\"energy_in_folded\":{\"hi32\":%u,\"lo32\":%u},"
        "\"energy_out_folded\":{\"hi32\":%u,\"lo32\":%u},"
        "\"feistel_L\":%u,\"feistel_R\":%u,"
        "\"lineage_folded\":{\"hi32\":%u,\"lo32\":%u},"
        "\"output_head4\":[%d,%d,%d,%d],\"output_sha256\":\"%s\","
        "\"rs_blocks_total\":%u,\"rs_blocks_with_errors\":%u,"
        "\"rs_bytes_healed\":%u,\"rs_unhealable_blocks\":%u,"
        "\"stages_executed\":%u,\"status\":%u,\"tile_count\":%u,\"width\":%u}\n",
        res.energy_in_hi, res.energy_in_lo,
        res.energy_out_hi, res.energy_out_lo,
        res.feistel_L, res.feistel_R,
        res.lineage_hi, res.lineage_lo,
        (res.width > 0u) ? s_out_vec[0] : 0,
        (res.width > 1u) ? s_out_vec[1] : 0,
        (res.width > 2u) ? s_out_vec[2] : 0,
        (res.width > 3u) ? s_out_vec[3] : 0,
        hex,
        res.rs_blocks_total, res.rs_blocks_with_errors,
        res.rs_bytes_healed, res.rs_unhealable_blocks,
        res.stages_executed, rc, res.tile_count, res.width
    );
    return 0;
}
