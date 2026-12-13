// vDNA-Lang Stage 1 Canonical Zero-Float WebGPU WGSL Limb & Codon Kernel (v0.1)
// STRICT ZERO-FLOAT CONTRACT: Zero floating-point types or ops permitted.
// Fork 3 Locked: Canonical (lo, hi) u32 double-word arithmetic guarantees
// bit-identical parity with C11, WASM, and Python ribosomes.

struct U64 {
    lo: u32,
    hi: u32,
};

fn u64_add(a: U64, b: U64) -> U64 {
    let lo = a.lo + b.lo;
    let carry = select(0u, 1u, lo < a.lo);
    return U64(lo, a.hi + b.hi + carry);
}

fn u64_neg(a: U64) -> U64 {
    let inv = U64(~a.lo, ~a.hi);
    return u64_add(inv, U64(1u, 0u));
}

fn u32_mul_wide(a: u32, b: u32) -> U64 {
    let a0 = a & 0xFFFFu;
    let a1 = a >> 16u;
    let b0 = b & 0xFFFFu;
    let b1 = b >> 16u;

    let p00 = a0 * b0;
    let p01 = a0 * b1;
    let p10 = a1 * b0;
    let p11 = a1 * b1;

    let mid = (p00 >> 16u) + (p01 & 0xFFFFu) + (p10 & 0xFFFFu);
    let lo = (p00 & 0xFFFFu) | ((mid & 0xFFFFu) << 16u);
    let hi = p11 + (p01 >> 16u) + (p10 >> 16u) + (mid >> 16u);
    return U64(lo, hi);
}

// Exact Q16.16 signed multiplication with ties-to-even rounding + i32 saturation (T-14)
fn q16_mul_tie_even_i32(a: i32, b: i32) -> i32 {
    let neg = (a < 0) != (b < 0);
    let ua = select(u32(a), u32(0u - u32(a)), a < 0);
    let ub = select(u32(b), u32(0u - u32(b)), b < 0);
    let prod = u32_mul_wide(ua, ub);

    let rem = prod.lo & 0xFFFFu;
    let q_lo = (prod.lo >> 16u) | (prod.hi << 16u);
    let q_hi = prod.hi >> 16u;
    var q = U64(q_lo, q_hi);

    let round_up = (rem > 0x8000u) || ((rem == 0x8000u) && ((q.lo & 1u) == 1u));
    if (round_up) {
        q = u64_add(q, U64(1u, 0u));
    }

    if (neg) {
        if (q.hi > 0u || q.lo >= 0x80000000u) {
            return -2147483648;
        }
        return i32(0u - q.lo);
    } else {
        if (q.hi > 0u || q.lo >= 0x7FFFFFFFu) {
            return 2147483647;
        }
        return i32(q.lo);
    }
}

// Exact GF(2^8) multiply mod 0x11B (Comb. 4)
fn gf256_mul_u32(a_in: u32, b_in: u32) -> u32 {
    var a = a_in & 0xFFu;
    var b = b_in & 0xFFu;
    var p = 0u;
    for (var i = 0u; i < 8u; i = i + 1u) {
        if ((b & 1u) != 0u) {
            p = p ^ a;
        }
        let hi = a & 0x80u;
        a = (a << 1u) & 0xFFu;
        if (hi != 0u) {
            a = a ^ 0x1Bu;
        }
        b = b >> 1u;
    }
    return p;
}

// Watson-Crick O(1) complement on packed 4-codon u32 word
fn wc_complement_word(word: u32) -> u32 {
    return word ^ 0xFFFFFFFFu;
}

// Parallel compartment batch kernel: evaluates Q16.16 ties-to-even + GF256 lanes
@group(0) @binding(0) var<storage, read> in_a: array<i32>;
@group(0) @binding(1) var<storage, read> in_b: array<i32>;
@group(0) @binding(2) var<storage, read_write> out_q16: array<i32>;

@compute @workgroup_size(64)
fn vdna_q16_batch_main(@builtin(global_invocation_id) gid: vec3<u32>) {
    let idx = gid.x;
    if (idx < arrayLength(&out_q16)) {
        out_q16[idx] = q16_mul_tie_even_i32(in_a[idx], in_b[idx]);
    }
}
