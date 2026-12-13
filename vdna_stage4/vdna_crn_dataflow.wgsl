// vDNA-Lang Stage 4 Zero-Float WebGPU WGSL Parallel CRN Dataflow & Sheaf Kernel (v0.4)
// STRICT ZERO-FLOAT CONTRACT: Zero floating-point types or operations anywhere.
struct U64 { lo: u32, hi: u32, };
struct MotifPool {
    sub_a: i32, sub_b: i32, prod_out: i32,
    g_uv: u32, g_vw: u32, g_wu: u32,
    atp_rem: u32, status_flags: u32,
};

@group(0) @binding(0) var<storage, read> two_i_cayley: array<u32>;
@group(0) @binding(1) var<storage, read_write> compartments: array<MotifPool>;

fn u64_add(a: U64, b: U64) -> U64 {
    let lo = a.lo + b.lo;
    return U64(lo, a.hi + b.hi + select(0u, 1u, lo < a.lo));
}
fn u32_mul_wide(a: u32, b: u32) -> U64 {
    let a0 = a & 0xFFFFu; let a1 = a >> 16u;
    let b0 = b & 0xFFFFu; let b1 = b >> 16u;
    let p00 = a0 * b0; let p01 = a0 * b1; let p10 = a1 * b0; let p11 = a1 * b1;
    let mid = (p00 >> 16u) + (p01 & 0xFFFFu) + (p10 & 0xFFFFu);
    return U64((p00 & 0xFFFFu) | ((mid & 0xFFFFu) << 16u), p11 + (p01 >> 16u) + (p10 >> 16u) + (mid >> 16u));
}
fn q16_mul_tie_even_i32(a: i32, b: i32) -> i32 {
    let neg = (a < 0) != (b < 0);
    let ua = select(u32(a), u32(0u - u32(a)), a < 0);
    let ub = select(u32(b), u32(0u - u32(b)), b < 0);
    let prod = u32_mul_wide(ua, ub);
    let rem = prod.lo & 0xFFFFu;
    var q = U64((prod.lo >> 16u) | (prod.hi << 16u), prod.hi >> 16u);
    if ((rem > 0x8000u) || ((rem == 0x8000u) && ((q.lo & 1u) == 1u))) { q = u64_add(q, U64(1u, 0u)); }
    if (neg) { if (q.hi > 0u || q.lo >= 0x80000000u) { return -2147483648; } return i32(0u - q.lo); }
    if (q.hi > 0u || q.lo >= 0x7FFFFFFFu) { return 2147483647; }
    return i32(q.lo);
}
fn two_i_mul(a: u32, b: u32) -> u32 {
    let addr = ((a % 120u) << 7u) - ((a % 120u) << 3u) + (b % 120u);
    return two_i_cayley[addr];
}
@compute @workgroup_size(64)
fn vdna_crn_sheaf_step(@builtin(global_invocation_id) gid: vec3<u32>) {
    let cid = gid.x;
    if (cid >= arrayLength(&compartments)) { return; }
    var c = compartments[cid];
    if (c.atp_rem < 18u) { c.status_flags = 2u; compartments[cid] = c; return; }
    let w_loop = two_i_mul(c.g_wu, two_i_mul(c.g_vw, c.g_uv));
    if (w_loop != 0u) { c.status_flags = 1u; compartments[cid] = c; return; }
    c.prod_out = q16_mul_tie_even_i32(c.sub_a, c.sub_b);
    c.atp_rem = c.atp_rem - 18u;
    c.status_flags = 0u;
    compartments[cid] = c;
}
