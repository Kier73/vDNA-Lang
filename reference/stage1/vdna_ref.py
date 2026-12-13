#!/usr/bin/env python3
"""
vDNA-Lang Stage 1 Reference Ribosome, Codec, 2I-Feistel & RS(32,28) Kernel (v0.1)
Zero external dependencies. Strictly zero-float (contains_float == False).
"""

import hashlib
import json
import struct
from typing import Dict, List, Optional, Tuple

# ============================================================================
# 1. Quaternary Base Alphabet & Watson-Crick Symmetry (SYN-01, SYN-03)
# ============================================================================
BASE_CHARS = "ACGT"
CHAR_TO_BITS = {"A": 0, "C": 1, "G": 2, "T": 3}

BYTE_TO_CODON = tuple(
    BASE_CHARS[(b >> 6) & 3]
    + BASE_CHARS[(b >> 4) & 3]
    + BASE_CHARS[(b >> 2) & 3]
    + BASE_CHARS[b & 3]
    for b in range(256)
)
CODON_TO_BYTE = {c: i for i, c in enumerate(BYTE_TO_CODON)}


def encode_vdnat(data: bytes, group_per_line: int = 16) -> str:
    codons = [BYTE_TO_CODON[b] for b in data]
    if group_per_line <= 0:
        return "".join(codons)
    lines = [
        " ".join(codons[i : i + group_per_line])
        for i in range(0, len(codons), group_per_line)
    ]
    return "\n".join(lines)


def decode_vdnat(text: str, mutation_tolerant: bool = False) -> bytes:
    bases: List[int] = []
    for line in text.splitlines():
        semi = line.find(";")
        if semi != -1:
            line = line[:semi]
        for ch in line:
            if ch in (" ", "\t", "\r", "\n"):
                continue
            val = CHAR_TO_BITS.get(ch)
            if val is None:
                if mutation_tolerant:
                    continue
                raise ValueError(f"INVALID_ALPHABET_FAULT: illegal symbol {ch!r}")
            bases.append(val)
    if len(bases) % 4 != 0:
        if mutation_tolerant:
            while len(bases) % 4 != 0:
                bases.append(0)
        else:
            raise ValueError("FRAME_ALIGNMENT_FAULT: base count not multiple of 4")
    out = bytearray()
    for i in range(0, len(bases), 4):
        out.append((bases[i] << 6) | (bases[i + 1] << 4) | (bases[i + 2] << 2) | bases[i + 3])
    return bytes(out)


def comp_bytes(data: bytes) -> bytes:
    return bytes(b ^ 0xFF for b in data)


def revcomp_byte(c: int) -> int:
    rev = ((c & 0x03) << 6) | ((c & 0x0C) << 2) | ((c & 0x30) >> 2) | ((c & 0xC0) >> 6)
    return rev ^ 0xFF


def revcomp_bytes(data: bytes) -> bytes:
    return bytes(revcomp_byte(b) for b in reversed(data))


# ============================================================================
# 2. Exact Q16.16 Ties-to-Even PSA & Missing-Value Honesty (TYP-04, T-14)
# ============================================================================
I32_MIN = -(1 << 31)
I32_MAX = (1 << 31) - 1
I64_MIN = -(1 << 63)
I64_MAX = (1 << 63) - 1
NONE_SENTINEL = 0x7FFFFFFFFFFFFFFF  # Typed NONE marker distinct from 0


def clamp_i32(x: int) -> int:
    if x > I32_MAX:
        return I32_MAX
    if x < I32_MIN:
        return I32_MIN
    return x


def wrap_i32(x: int) -> int:
    x &= 0xFFFFFFFF
    return x - 0x100000000 if x >= 0x80000000 else x


def wrap_i64(x: int) -> int:
    x &= 0xFFFFFFFFFFFFFFFF
    return x - 0x10000000000000000 if x >= 0x8000000000000000 else x


def q16_add_sat(a: int, b: int) -> int:
    if a == NONE_SENTINEL or b == NONE_SENTINEL:
        return NONE_SENTINEL
    return clamp_i32(a + b)


def q16_sub_sat(a: int, b: int) -> int:
    if a == NONE_SENTINEL or b == NONE_SENTINEL:
        return NONE_SENTINEL
    return clamp_i32(a - b)


def q16_mul_tie_even(a: int, b: int) -> int:
    """Exact Q16.16 signed multiplication with round-to-nearest ties-to-even + i32 saturation."""
    if a == NONE_SENTINEL or b == NONE_SENTINEL:
        return NONE_SENTINEL
    prod = a * b
    neg = prod < 0
    ap = -prod if neg else prod
    q = ap >> 16
    rem = ap & 0xFFFF
    if rem > 0x8000 or (rem == 0x8000 and (q & 1) == 1):
        q += 1
    res = -q if neg else q
    return clamp_i32(res)


def s3_equator_guard_ok(qw_q16: int, eps_q16: int) -> bool:
    """Zero-trig conservative bit-shift equator guard (T-14): |q.w| > (eps >> 1)."""
    return abs(qw_q16) > (eps_q16 >> 1)


# ============================================================================
# 3. Finite Field GF(2^8) mod 0x11B & Reed-Solomon RS(32,28) (Comb. 4)
# ============================================================================
GF_POLY = 0x11B


def gf256_mul(a: int, b: int) -> int:
    a &= 0xFF
    b &= 0xFF
    p = 0
    for _ in range(8):
        if b & 1:
            p ^= a
        hi = a & 0x80
        a = (a << 1) & 0xFF
        if hi:
            a ^= (GF_POLY & 0xFF)
        b >>= 1
    return p


def _build_gf256_tables():
    exp = [0] * 512
    log = [0] * 256
    x = 1
    for i in range(255):
        exp[i] = x
        log[x] = i
        # Primitive generator 0x03 in GF(2^8) mod 0x11B (order 255)
        x = gf256_mul(x, 0x03)
    for i in range(255, 512):
        exp[i] = exp[i - 255]
    return exp, log


GF_EXP, GF_LOG = _build_gf256_tables()


def gf256_inv(a: int) -> int:
    if a == 0:
        raise ZeroDivisionError("GF(2^8) inverse of 0")
    return GF_EXP[255 - GF_LOG[a]]


def gf256_pow(a: int, n: int) -> int:
    if a == 0:
        return 1 if n == 0 else 0
    return GF_EXP[(GF_LOG[a] * n) % 255]


# Generator polynomial g(x) = prod_{i=0..3} (x - alpha^i), alpha = 0x03
def _rs_gen_poly(nsym: int = 4) -> List[int]:
    g = [1]
    for i in range(nsym):
        root = GF_EXP[i]
        ng = [0] * (len(g) + 1)
        for j, c in enumerate(g):
            ng[j] ^= c
            ng[j + 1] ^= gf256_mul(c, root)
        g = ng
    return g


RS_GEN = _rs_gen_poly(4)  # length 5: [1, g1, g2, g3, g4]


def rs32_28_encode_block(msg28: bytes) -> bytes:
    assert len(msg28) == 28
    rem = [0, 0, 0, 0]
    for b in msg28:
        fb = b ^ rem[0]
        rem[0] = rem[1] ^ gf256_mul(RS_GEN[1], fb)
        rem[1] = rem[2] ^ gf256_mul(RS_GEN[2], fb)
        rem[2] = rem[3] ^ gf256_mul(RS_GEN[3], fb)
        rem[3] = gf256_mul(RS_GEN[4], fb)
    return msg28 + bytes(rem)


def rs32_28_decode_block(block32: bytes) -> Tuple[Optional[bytes], int]:
    """
    Decode 32-byte RS(32,28) codeword.
    Returns (healed_28_bytes, num_errors_fixed) or (None, -1) on unrecoverable >=3 byte error.
    """
    assert len(block32) == 32
    r = list(block32)
    # Compute 4 syndromes S_j = sum_{k=0..31} r[k] * (alpha^j)^(31-k)
    synd = [0, 0, 0, 0]
    for j in range(4):
        aj = GF_EXP[j]
        val = 0
        for byte in r:
            val = gf256_mul(val, aj) ^ byte
        synd[j] = val

    if synd[0] == 0 and synd[1] == 0 and synd[2] == 0 and synd[3] == 0:
        return bytes(r[:28]), 0

    # Try exact 1-error or 2-error algebraic Berlekamp-Massey / Peterson solver
    # Check 1-error first: S0 != 0 and S1/S0 = S2/S1 = S3/S2 = X1
    if synd[0] != 0:
        x1 = gf256_mul(synd[1], gf256_inv(synd[0]))
        if (
            gf256_mul(synd[1], x1) == synd[2]
            and gf256_mul(synd[2], x1) == synd[3]
            and x1 != 0
        ):
            pos_from_right = GF_LOG[x1]
            if pos_from_right < 32:
                idx = 31 - pos_from_right
                r[idx] ^= synd[0]
                return bytes(r[:28]), 1

    # 2-error Peterson solver:
    # [S0 S1] [L2] = [S2]
    # [S1 S2] [L1]   [S3]
    det = gf256_mul(synd[0], synd[2]) ^ gf256_mul(synd[1], synd[1])
    if det == 0:
        return None, -1
    inv_det = gf256_inv(det)
    l2 = gf256_mul(gf256_mul(synd[2], synd[2]) ^ gf256_mul(synd[1], synd[3]), inv_det)
    l1 = gf256_mul(gf256_mul(synd[0], synd[3]) ^ gf256_mul(synd[1], synd[2]), inv_det)
    if l2 == 0:
        return None, -1

    # Chien search over positions p in 0..31 (X = alpha^p, eval 1 + L1*X^{-1} + L2*X^{-2} == 0)
    roots = []
    for p in range(32):
        x_inv = GF_EXP[(255 - p) % 255]
        x_inv2 = gf256_mul(x_inv, x_inv)
        if (1 ^ gf256_mul(l1, x_inv) ^ gf256_mul(l2, x_inv2)) == 0:
            roots.append(p)
    if len(roots) != 2:
        return None, -1

    p1, p2 = roots[0], roots[1]
    X1, X2 = GF_EXP[p1], GF_EXP[p2]
    # Solve Y1 + Y2 = S0, Y1*X1 + Y2*X2 = S1
    denom = X1 ^ X2
    if denom == 0:
        return None, -1
    Y2 = gf256_mul(gf256_mul(synd[0], X1) ^ synd[1], gf256_inv(denom))
    Y1 = synd[0] ^ Y2
    r[31 - p1] ^= Y1
    r[31 - p2] ^= Y2

    # Verify all 4 syndromes are now strictly zero (prevents miscorrection on 3+ errors!)
    for j in range(4):
        aj = GF_EXP[j]
        val = 0
        for byte in r:
            val = gf256_mul(val, aj) ^ byte
        if val != 0:
            return None, -1
    return bytes(r[:28]), 2


def gf2_affine_8x8(x: int, mat_rows: List[int], bias: int) -> int:
    """Exact 8x8 GF(2) affine transform: y_i = parity(mat_rows[i] & x) ^ bias_i."""
    out = 0
    for i in range(8):
        bit = (mat_rows[i] & x).bit_count() & 1
        out |= bit << i
    return out ^ (bias & 0xFF)


# ============================================================================
# 4. Exact 120-Element Binary Icosahedral Group 2I over (1/2)Z[phi] (Comb. 7)
# ============================================================================
# Represent q = (1/2) * ( (a0 + b0*phi) + (a1 + b1*phi)i + (a2 + b2*phi)j + (a3 + b3*phi)k )
# where phi^2 = phi + 1, so (a + b*phi)*(c + d*phi) = (ac + bd) + (ad + bc + bd)*phi.
def _zphi_add(u: Tuple[int, int], v: Tuple[int, int]) -> Tuple[int, int]:
    return (u[0] + v[0], u[1] + v[1])


def _zphi_sub(u: Tuple[int, int], v: Tuple[int, int]) -> Tuple[int, int]:
    return (u[0] - v[0], u[1] - v[1])


def _zphi_mul(u: Tuple[int, int], v: Tuple[int, int]) -> Tuple[int, int]:
    a, b = u
    c, d = v
    return (a * c + b * d, a * d + b * c + b * d)


def _quat_mul_2i(q1, q2):
    # Each component is doubled (factor 1/2), so product has factor 1/4 -> divide by 2!
    w1, x1, y1, z1 = q1
    w2, x2, y2, z2 = q2

    def comb(terms):
        sa, sb = 0, 0
        for sign, u, v in terms:
            a, b = _zphi_mul(u, v)
            sa += sign * a
            sb += sign * b
        assert (sa & 1) == 0 and (sb & 1) == 0
        return (sa >> 1, sb >> 1)

    w = comb([(1, w1, w2), (-1, x1, x2), (-1, y1, y2), (-1, z1, z2)])
    x = comb([(1, w1, x2), (1, x1, w2), (1, y1, z2), (-1, z1, y2)])
    y = comb([(1, w1, y2), (-1, x1, z2), (1, y1, w2), (1, z1, x2)])
    z = comb([(1, w1, z2), (1, x1, y2), (-1, y1, x2), (1, z1, w2)])
    return (w, x, y, z)


def build_2i_tables():
    """
    Construct the exact 120 elements of 2I over (1/2)Z[phi] with zero floats.
    Canonical order: element 0 = +1, element 1 = -1, remaining sorted deterministically.
    """
    zero = (0, 0)
    two = (2, 0)
    mtwo = (-2, 0)
    one = (1, 0)
    mone = (-1, 0)
    phi = (0, 1)
    mphi = (0, -1)
    # 1/phi = phi - 1 = (-1, 1)
    invphi = (-1, 1)
    minvphi = (1, -1)

    elems = set()
    # 8 axis elements: (+/-1, 0, 0, 0) -> doubled (+/-2, 0, 0, 0)
    for pos in range(4):
        for s in (two, mtwo):
            q = [zero, zero, zero, zero]
            q[pos] = s
            elems.add(tuple(q))
    # 16 half-integer elements: (+/-1/2, +/-1/2, +/-1/2, +/-1/2) -> doubled (+/-1, ...)
    for mask in range(16):
        q = tuple(one if (mask >> k) & 1 else mone for k in range(4))
        elems.add(q)
    # 96 even permutations of (0, +/-1/2, +/-phi/2, +/-(1/phi)/2) -> doubled (0, +/-1, +/-phi, +/-invphi)
    even_perms = [
        (0, 1, 2, 3), (0, 2, 3, 1), (0, 3, 1, 2),
        (1, 0, 3, 2), (1, 2, 0, 3), (1, 3, 2, 0),
        (2, 0, 1, 3), (2, 1, 3, 0), (2, 3, 0, 1),
        (3, 0, 2, 1), (3, 1, 0, 2), (3, 2, 1, 0),
    ]
    for p in even_perms:
        for s1 in (one, mone):
            for s2 in (phi, mphi):
                for s3 in (invphi, minvphi):
                    base = (zero, s1, s2, s3)
                    q = (base[p[0]], base[p[1]], base[p[2]], base[p[3]])
                    elems.add(q)

    assert len(elems) == 120
    id_pos = (two, zero, zero, zero)
    id_neg = (mtwo, zero, zero, zero)
    rest = sorted(elems - {id_pos, id_neg})
    ordered = [id_pos, id_neg] + rest
    idx_map = {q: i for i, q in enumerate(ordered)}

    cayley = [[0] * 120 for _ in range(120)]
    inv = [0] * 120
    for i, qi in enumerate(ordered):
        # Conjugate inverse: (w, -x, -y, -z)
        qinv = (qi[0], (-qi[1][0], -qi[1][1]), (-qi[2][0], -qi[2][1]), (-qi[3][0], -qi[3][1]))
        inv[i] = idx_map[qinv]
        for j, qj in enumerate(ordered):
            cayley[i][j] = idx_map[_quat_mul_2i(qi, qj)]
    return ordered, cayley, inv


TWOI_ELEMS, TWOI_CAYLEY, TWOI_INV = build_2i_tables()


def feistel_2i_round_fwd(L: int, R: int, key_u32: int) -> Tuple[int, int]:
    """Bijective 2I-Feistel forward step: (L', R') = (R, L * F(R, key))."""
    f_idx = ((R * 37) ^ key_u32 ^ ((key_u32 >> 13) * 17)) % 120
    return R, TWOI_CAYLEY[L][f_idx]


def feistel_2i_round_rev(L_next: int, R_next: int, key_u32: int) -> Tuple[int, int]:
    """Exact inverse 2I-Feistel step: R = L', L = R' * F(L', key)^(-1)."""
    R = L_next
    f_idx = ((R * 37) ^ key_u32 ^ ((key_u32 >> 13) * 17)) % 120
    L = TWOI_CAYLEY[R_next][TWOI_INV[f_idx]]
    return L, R


def ade_molien_2i(max_deg: int = 120) -> List[int]:
    """
    Exact O(N) integer coin-change recurrence for I* = 2I (E8) Molien series:
    P(t) = (1 + t^30) / ((1 - t^12)(1 - t^20))  [VL-Math/SphericalGorenstein.lean]
    """
    c = [0] * (max_deg + 1)
    c[0] = 1
    if max_deg >= 30:
        c[30] += 1
    for n in range(12, max_deg + 1):
        c[n] += c[n - 12]
    for n in range(20, max_deg + 1):
        c[n] += c[n - 20]
    return c


# ============================================================================
# 5. 5-Adic Valuation & Character (Comb. 1)
# ============================================================================
def v5_valuation(x: int) -> int:
    if x == 0:
        return 64  # Bounded sentinel for infinity
    x = abs(x)
    k = 0
    while x % 5 == 0:
        x //= 5
        k += 1
    return k


def chi5_character(x: int) -> int:
    """Exact 5-adic multiplicative character: 6^x mod 5^6 (5^6 = 15625, period 3125)."""
    return pow(6, x % 3125, 15625)


# ============================================================================
# 6. Codon ISA Constants & Strand Header (01_Codon_ISA_and_Framing_Spec v0.1)
# ============================================================================
OP_NOP_JUNK = 0x00
OP_ORF_START = 0x03
OP_ORF_STOP = 0x0C
OP_OPERON_BOUNDARY = 0x0F
OP_EPIGENETIC_ANCHOR = 0x15
OP_IMM_32 = 0x18          # ACGA
OP_IMM_64 = 0x1B          # ACGT
OP_APOPTOSIS_HALT = 0x1E  # ACTG
OP_REFUSE_ABSTAIN = 0x1F  # ACTT

# Bank 1: Slots & Membranes
OP_SLOT_GET = 0x24        # AGCA (followed by 1-byte slot index 0..31)
OP_SLOT_SET = 0x25        # AGCC (followed by 1-byte slot index 0..31)
OP_MEMBRANE_ENTER = 0x28  # AGGA
OP_MEMBRANE_EXIT = 0x29   # AGGC
OP_DUP = 0x2A             # AGGG
OP_DROP = 0x2B            # AGGT
OP_SWAP = 0x2C            # AGTA

# Bank 2: Exact Integer & Q16.16 Ties-to-Even PSA
OP_I32_ADD = 0x40
OP_I32_SUB = 0x41
OP_I32_MUL = 0x42
OP_I32_DIV_EXACT = 0x43
OP_I64_ADD = 0x44
OP_I64_SUB = 0x45
OP_Q16_ADD_SAT = 0x48
OP_Q16_SUB_SAT = 0x49
OP_Q16_MUL_TIE_EVEN = 0x4A
OP_Q16_MAC_TIE_EVEN = 0x4B
OP_OPT_IS_NONE = 0x54
OP_OPT_UNWRAP_OR_REFUSE = 0x55

# Bank 3: Finite Field & Bitwise
OP_BIT_XOR = 0x60
OP_BIT_AND = 0x61
OP_BIT_OR = 0x62
OP_BIT_POPCNT = 0x68
OP_GF256_MUL = 0x72
OP_FWHT_BUTTERFLY = 0x78

# Bank 4: Non-Abelian 2I & Reversible Feistel
OP_2I_MUL = 0x80
OP_2I_INV = 0x81
OP_2I_COMMUTATOR = 0x83
OP_FEISTEL_FWD = 0x88
OP_FEISTEL_REV = 0x89
OP_S3_EQUATOR_GUARD = 0x90

# Bank 5: 5-Adic & Tropical
OP_V5_VALUATION = 0xA0
OP_CHI5_CHARACTER = 0xA1
OP_TROP_MAX_ADD = 0xAC
OP_TROP_MIN_ADD = 0xAD

# Bank 6: Control Flow & Metabolic Metering
OP_ATP_CHECK = 0xD8
OP_ATP_DEBIT = 0xD9

# Bank 7: Synonymous Degeneracy / Hardware Hints (exact semantic aliases!)
OP_HINT_I32_ADD_VEC = 0xE0      # Alias of OP_I32_ADD
OP_HINT_Q16_MUL_VEC = 0xE1      # Alias of OP_Q16_MUL_TIE_EVEN
OP_HINT_2I_MUL_L1 = 0xE4        # Alias of OP_2I_MUL
OP_HINT_GF256_MUL_SIMD = 0xE5   # Alias of OP_GF256_MUL
OP_HINT_STREAM_PREFETCH = 0xE8  # Semantic NOP

MAGIC = b"vDNA"
SPEC_VERSION = 1

PROFILE_SEQUENTIAL = 0x01
PROFILE_FEISTEL_2I = 0x02
PROFILE_DATAFLOW = 0x04
PROFILE_MUTATION_TOLERANT = 0x08

ECC_NONE = 0
ECC_RS32_28 = 1

METH_ACTIVE = 0
METH_SILENCED = 1
METH_ATTENUATED = 2
METH_AUDIT_TRACE = 3

# Fixed 8x8 invertible F2 affine matrix for ingress syndrome (Comb. 6)
F2_INGRESS_MAT = [0x8F, 0x1F, 0x3E, 0x7C, 0xF8, 0xF1, 0xE3, 0xC7]
F2_INGRESS_BIAS = 0xA5


def compute_f2_syndrome_u64(payload: bytes) -> int:
    """Compute canonical 64-bit F2 affine observer syndrome over payload bytes."""
    lanes = [0x5A, 0xC3, 0x96, 0x69, 0x3C, 0xA5, 0xF0, 0x0F]
    for i, b in enumerate(payload):
        idx = i & 7
        t = gf2_affine_8x8(b ^ ((i * 13) & 0xFF), F2_INGRESS_MAT, F2_INGRESS_BIAS)
        lanes[idx] = gf2_affine_8x8(lanes[idx] ^ t, F2_INGRESS_MAT, (i * 29) & 0xFF)
    out = 0
    for i in range(8):
        out |= lanes[i] << (8 * i)
    return out


def pack_strand(
    payload: bytes,
    exec_profile: int = PROFILE_SEQUENTIAL,
    ecc_mode: int = ECC_NONE,
    dir_offset: int = 0,
    wal64_parent: int = 0,
) -> bytes:
    """Pack a 64-byte WAL64-aligned vDNA strand header + optional RS(32,28) encoded payload."""
    digest = hashlib.sha256(payload).digest()
    syndrome = compute_f2_syndrome_u64(payload)
    wire_payload = payload
    if ecc_mode == ECC_RS32_28:
        padded = bytearray(payload)
        while len(padded) % 28 != 0:
            padded.append(OP_NOP_JUNK)
        enc = bytearray()
        for off in range(0, len(padded), 28):
            enc.extend(rs32_28_encode_block(bytes(padded[off : off + 28])))
        wire_payload = bytes(enc)

    header = struct.pack(
        "<4sHBBII32sQQ",
        MAGIC,
        SPEC_VERSION,
        exec_profile & 0xFF,
        ecc_mode & 0xFF,
        len(payload),
        dir_offset,
        digest,
        syndrome,
        wal64_parent,
    )
    assert len(header) == 64
    return header + wire_payload


def make_gene_orf(
    motif_id: int,
    body: bytes,
    in_type: int = 0x0001,
    out_type: int = 0x0001,
    atp_bound: int = 1000,
) -> bytes:
    hdr = struct.pack("<IHHI", motif_id & 0xFFFFFFFF, in_type & 0xFFFF, out_type & 0xFFFF, atp_bound & 0xFFFFFFFF)
    return bytes([OP_ORF_START]) + hdr + body + bytes([OP_ORF_STOP])


# ============================================================================
# 7. Reference Ribosome Execution Engine & WAL64 Receipt Emitter
# ============================================================================
def sha256_domain(domain: str, payload: bytes) -> bytes:
    return hashlib.sha256(domain.encode("ascii") + b"\x00" + payload).digest()


def canonical_json(obj: dict) -> str:
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True)


class RibosomeResult:
    def __init__(self, status: str, fault_code: str, stack: List[int], slots: List[int],
                 atp_used: int, atp_remaining: int, ecc_healed: int,
                 feistel_L: int, feistel_R: int, wal64_tip_hex: str,
                 strand_digest_hex: str, state_digest_hex: str,
                 genes_executed: int, genes_silenced: int, mutation_flags: int):
        self.status = status
        self.fault_code = fault_code
        self.stack = stack
        self.slots = slots
        self.atp_used = atp_used
        self.atp_remaining = atp_remaining
        self.ecc_healed = ecc_healed
        self.feistel_L = feistel_L
        self.feistel_R = feistel_R
        self.wal64_tip_hex = wal64_tip_hex
        self.strand_digest_hex = strand_digest_hex
        self.state_digest_hex = state_digest_hex
        self.genes_executed = genes_executed
        self.genes_silenced = genes_silenced
        self.mutation_flags = mutation_flags

    def to_receipt(self, ribosome_id: str = "vdna.ribosome.python.ref.v0.1") -> dict:
        core = {
            "atp_remaining": int(self.atp_remaining),
            "atp_used": int(self.atp_used),
            "contains_float": False,
            "ecc_healed_bytes": int(self.ecc_healed),
            "fault_code": self.fault_code,
            "feistel_L": int(self.feistel_L),
            "feistel_R": int(self.feistel_R),
            "genes_executed": int(self.genes_executed),
            "genes_silenced": int(self.genes_silenced),
            "mutation_flags": int(self.mutation_flags),
            "ribosome_id": ribosome_id,
            "schema": "vdna.receipt.v1",
            "stack_top": int(self.stack[-1]) if self.stack else 0,
            "stack_depth": len(self.stack),
            "state_digest": self.state_digest_hex,
            "status": self.status,
            "strand_digest": self.strand_digest_hex,
            "wal64_tip": self.wal64_tip_hex,
        }
        receipt_digest = sha256_domain("vdna.receipt.v1", canonical_json(core).encode("ascii")).hex()
        core["receipt_digest"] = receipt_digest
        return core


def execute_strand(
    raw_strand: bytes,
    atp_budget: int = 10000,
    membrane_allow_mutation: bool = False,
    epigenetic_map: Optional[Dict[int, int]] = None,
    init_slots: Optional[List[int]] = None,
    init_feistel: Tuple[int, int] = (0, 0),
) -> RibosomeResult:
    """
    Execute a vDNA binary strand under receiver-governed membrane policy.
    Fork 4 locked: membrane_allow_mutation controls whether mutation-tolerant mode is permitted.
    """
    epigenetic = epigenetic_map or {}
    slots = [0] * 32
    if init_slots:
        for i in range(min(32, len(init_slots))):
            slots[i] = wrap_i64(init_slots[i])
    stack: List[int] = []
    feistel_L, feistel_R = init_feistel[0] % 120, init_feistel[1] % 120
    wal_tip = b"\x00" * 16
    ecc_healed = 0
    atp_used = 0
    genes_executed = 0
    genes_silenced = 0
    mutation_flags = 0

    def compute_state_digest() -> str:
        buf = bytearray()
        buf.extend(struct.pack("<II", len(stack), feistel_L | (feistel_R << 8)))
        for v in stack:
            buf.extend(struct.pack("<q", wrap_i64(v)))
        for v in slots:
            buf.extend(struct.pack("<q", wrap_i64(v)))
        return sha256_domain("vdna.state.v1", bytes(buf)).hex()

    def finalize(status: str, fault: str, strand_hex: str) -> RibosomeResult:
        nonlocal wal_tip
        rec = struct.pack(
            "<16sQQII",
            wal_tip,
            atp_used,
            max(0, atp_budget - atp_used),
            len(stack),
            (feistel_L & 0xFF) | ((feistel_R & 0xFF) << 8),
        ) + fault.encode("ascii")
        wal_tip = sha256_domain("vdna.wal64.v1", rec)[:16]
        return RibosomeResult(
            status=status,
            fault_code=fault,
            stack=stack,
            slots=slots,
            atp_used=atp_used,
            atp_remaining=max(0, atp_budget - atp_used),
            ecc_healed=ecc_healed,
            feistel_L=feistel_L,
            feistel_R=feistel_R,
            wal64_tip_hex=wal_tip.hex(),
            strand_digest_hex=strand_hex,
            state_digest_hex=compute_state_digest(),
            genes_executed=genes_executed,
            genes_silenced=genes_silenced,
            mutation_flags=mutation_flags,
        )

    # 1. Envelope validation (or raw total-mode fallback if membrane_allow_mutation)
    if len(raw_strand) < 64 or raw_strand[:4] != MAGIC:
        if not membrane_allow_mutation:
            return finalize("REFUSED", "MALFORMED_HEADER_FAULT", hashlib.sha256(raw_strand).hexdigest())
        # Mutation-tolerant total mode on raw arbitrary bytes!
        mutation_flags |= 1
        payload = raw_strand
        exec_profile = PROFILE_SEQUENTIAL | PROFILE_MUTATION_TOLERANT
        strand_hex = hashlib.sha256(payload).hexdigest()
        mt_mode = True
    else:
        magic, ver, exec_profile, ecc_mode, codon_count, dir_off, hdr_digest, hdr_synd, wal_parent = struct.unpack(
            "<4sHBBII32sQQ", raw_strand[:64]
        )
        mt_mode = bool(exec_profile & PROFILE_MUTATION_TOLERANT)
        if mt_mode and not membrane_allow_mutation:
            return finalize("REFUSED", "MEMBRANE_POLICY_REFUSAL", hdr_digest.hex())
        if ver != SPEC_VERSION and not mt_mode:
            return finalize("REFUSED", "UNSUPPORTED_SPEC_VERSION", hdr_digest.hex())

        wire = raw_strand[64:]
        if ecc_mode == ECC_RS32_28:
            if len(wire) % 32 != 0:
                return finalize("APOPTOSIS", "UNRECOVERABLE_ECC_APOPTOSIS", hdr_digest.hex())
            decoded = bytearray()
            for off in range(0, len(wire), 32):
                blk, fixed = rs32_28_decode_block(wire[off : off + 32])
                if blk is None:
                    return finalize("APOPTOSIS", "UNRECOVERABLE_ECC_APOPTOSIS", hdr_digest.hex())
                ecc_healed += fixed
                decoded.extend(blk)
            if codon_count > len(decoded):
                return finalize("APOPTOSIS", "UNRECOVERABLE_ECC_APOPTOSIS", hdr_digest.hex())
            payload = bytes(decoded[:codon_count])
        elif ecc_mode == ECC_NONE:
            if len(wire) < codon_count:
                if mt_mode:
                    mutation_flags |= 2
                    payload = wire + bytes(codon_count - len(wire))
                else:
                    return finalize("REFUSED", "FATAL_TRUNCATION_FAULT", hdr_digest.hex())
            else:
                payload = wire[:codon_count]
        else:
            return finalize("REFUSED", "UNSUPPORTED_ECC_MODE", hdr_digest.hex())

        # Verified profile ingress gates: F2 affine observer syndrome + SHA-256 check
        if not mt_mode:
            if compute_f2_syndrome_u64(payload) != hdr_synd:
                return finalize("REFUSED", "F2_OBSERVER_SYNDROME_REJECT", hdr_digest.hex())
            if hashlib.sha256(payload).digest() != hdr_digest:
                return finalize("REFUSED", "SHA256_INTEGRITY_REJECT", hdr_digest.hex())
        strand_hex = hashlib.sha256(payload).hexdigest()

    # 2. Scan ORFs cleanly (non-coding intergenic bytes outside ORF_START..ORF_STOP are inert)
    pc = 0
    n = len(payload)

    def debit(cost: int) -> bool:
        nonlocal atp_used
        if atp_used + cost > atp_budget:
            return False
        atp_used += cost
        return True

    def pop1() -> Optional[int]:
        if not stack:
            return None
        return stack.pop()

    def pop2() -> Optional[Tuple[int, int]]:
        if len(stack) < 2:
            return None
        b = stack.pop()
        a = stack.pop()
        return a, b

    def push(v: int) -> bool:
        if len(stack) >= 1024:
            return False
        stack.append(wrap_i64(v))
        return True

    while pc < n:
        # Scan for ORF_START (0x03); everything outside ORFs is non-coding junk/metadata
        if payload[pc] != OP_ORF_START:
            pc += 1
            continue
        pc += 1
        if pc + 12 > n:
            if mt_mode:
                mutation_flags |= 4
                break
            return finalize("REFUSED", "FATAL_TRUNCATION_FAULT", strand_hex)

        motif_id, in_type, out_type, gene_atp_cap = struct.unpack("<IHHI", payload[pc : pc + 12])
        pc += 12

        # Epigenetic regulation check (NSB-04)
        meth = epigenetic.get(motif_id, METH_ACTIVE)
        if meth == METH_SILENCED:
            genes_silenced += 1
            # Skip to matching ORF_STOP
            while pc < n and payload[pc] != OP_ORF_STOP:
                op_skip = payload[pc]
                if op_skip == OP_IMM_32:
                    pc += 5
                elif op_skip == OP_IMM_64:
                    pc += 9
                elif op_skip in (OP_SLOT_GET, OP_SLOT_SET):
                    pc += 2
                else:
                    pc += 1
            if pc < n and payload[pc] == OP_ORF_STOP:
                pc += 1
            elif not mt_mode:
                return finalize("REFUSED", "UNTERMINATED_ORF_FAULT", strand_hex)
            continue

        effective_gene_cap = (gene_atp_cap // 4) if meth == METH_ATTENUATED else gene_atp_cap
        gene_atp_used = 0
        genes_executed += 1
        closed_orf = False

        while pc < n:
            op = payload[pc]
            pc += 1

            # Resolve Bank 7 synonymous hints to canonical semantics (TYP-03)
            if op == OP_HINT_I32_ADD_VEC:
                op = OP_I32_ADD
            elif op == OP_HINT_Q16_MUL_VEC:
                op = OP_Q16_MUL_TIE_EVEN
            elif op == OP_HINT_2I_MUL_L1:
                op = OP_2I_MUL
            elif op == OP_HINT_GF256_MUL_SIMD:
                op = OP_GF256_MUL
            elif op == OP_HINT_STREAM_PREFETCH:
                op = OP_NOP_JUNK

            if op == OP_ORF_STOP:
                closed_orf = True
                break

            # Determine ATP cost
            if op in (OP_NOP_JUNK, OP_DUP, OP_DROP, OP_SWAP, OP_OPERON_BOUNDARY, OP_EPIGENETIC_ANCHOR,
                      OP_MEMBRANE_ENTER, OP_MEMBRANE_EXIT, OP_ATP_CHECK, OP_OPT_IS_NONE):
                cost = 1
            elif op in (OP_IMM_32, OP_IMM_64, OP_SLOT_GET, OP_SLOT_SET,
                        OP_I32_ADD, OP_I32_SUB, OP_I32_MUL, OP_I32_DIV_EXACT,
                        OP_I64_ADD, OP_I64_SUB, OP_Q16_ADD_SAT, OP_Q16_SUB_SAT,
                        OP_Q16_MUL_TIE_EVEN, OP_Q16_MAC_TIE_EVEN, OP_OPT_UNWRAP_OR_REFUSE,
                        OP_BIT_XOR, OP_BIT_AND, OP_BIT_OR, OP_BIT_POPCNT,
                        OP_TROP_MAX_ADD, OP_TROP_MIN_ADD, OP_ATP_DEBIT):
                cost = 2
            elif op in (OP_GF256_MUL, OP_FWHT_BUTTERFLY, OP_2I_MUL, OP_2I_INV,
                        OP_2I_COMMUTATOR, OP_FEISTEL_FWD, OP_FEISTEL_REV,
                        OP_S3_EQUATOR_GUARD, OP_V5_VALUATION, OP_CHI5_CHARACTER):
                cost = 4
            elif op in (OP_APOPTOSIS_HALT, OP_REFUSE_ABSTAIN):
                cost = 1
            else:
                if mt_mode:
                    cost = 1
                    op = OP_NOP_JUNK
                    mutation_flags |= 8
                else:
                    return finalize("REFUSED", "ILLEGAL_INSTRUCTION_HALT", strand_hex)

            if not debit(cost) or (gene_atp_used + cost > effective_gene_cap):
                return finalize("APOPTOSIS", "METABOLIC_EXHAUSTION", strand_hex)
            gene_atp_used += cost

            # Execute instruction
            if op == OP_NOP_JUNK or op in (OP_OPERON_BOUNDARY, OP_EPIGENETIC_ANCHOR, OP_MEMBRANE_ENTER, OP_MEMBRANE_EXIT):
                continue
            elif op == OP_APOPTOSIS_HALT:
                return finalize("APOPTOSIS", "EXPLICIT_APOPTOSIS_HALT", strand_hex)
            elif op == OP_REFUSE_ABSTAIN:
                return finalize("ABSTAIN", "EPISTEMIC_ABSTAIN", strand_hex)
            elif op == OP_IMM_32:
                if pc + 4 > n:
                    if mt_mode:
                        raw4 = payload[pc:] + bytes(4 - (n - pc))
                        pc = n
                        mutation_flags |= 16
                    else:
                        return finalize("REFUSED", "FATAL_TRUNCATION_FAULT", strand_hex)
                else:
                    raw4 = payload[pc : pc + 4]
                    pc += 4
                val = struct.unpack("<i", raw4)[0]
                if not push(val):
                    return finalize("APOPTOSIS", "STACK_OVERFLOW", strand_hex)
            elif op == OP_IMM_64:
                if pc + 8 > n:
                    if mt_mode:
                        raw8 = payload[pc:] + bytes(8 - (n - pc))
                        pc = n
                        mutation_flags |= 16
                    else:
                        return finalize("REFUSED", "FATAL_TRUNCATION_FAULT", strand_hex)
                else:
                    raw8 = payload[pc : pc + 8]
                    pc += 8
                val = struct.unpack("<q", raw8)[0]
                if not push(val):
                    return finalize("APOPTOSIS", "STACK_OVERFLOW", strand_hex)
            elif op == OP_SLOT_GET:
                if pc >= n:
                    if mt_mode:
                        mutation_flags |= 16
                        continue
                    return finalize("REFUSED", "FATAL_TRUNCATION_FAULT", strand_hex)
                idx = payload[pc] & 31
                pc += 1
                if not push(slots[idx]):
                    return finalize("APOPTOSIS", "STACK_OVERFLOW", strand_hex)
            elif op == OP_SLOT_SET:
                if pc >= n:
                    if mt_mode:
                        mutation_flags |= 16
                        continue
                    return finalize("REFUSED", "FATAL_TRUNCATION_FAULT", strand_hex)
                idx = payload[pc] & 31
                pc += 1
                v = pop1()
                if v is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                slots[idx] = v
            elif op == OP_DUP:
                if not stack:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                if not push(stack[-1]):
                    return finalize("APOPTOSIS", "STACK_OVERFLOW", strand_hex)
            elif op == OP_DROP:
                if pop1() is None and not mt_mode:
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
            elif op == OP_SWAP:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(pair[1])
                push(pair[0])
            elif op == OP_I32_ADD:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                a, b = pair
                push(NONE_SENTINEL if (a == NONE_SENTINEL or b == NONE_SENTINEL) else wrap_i32(a + b))
            elif op == OP_I32_SUB:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                a, b = pair
                push(NONE_SENTINEL if (a == NONE_SENTINEL or b == NONE_SENTINEL) else wrap_i32(a - b))
            elif op == OP_I32_MUL:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                a, b = pair
                push(NONE_SENTINEL if (a == NONE_SENTINEL or b == NONE_SENTINEL) else wrap_i32(a * b))
            elif op == OP_I32_DIV_EXACT:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                a, b = pair
                if a == NONE_SENTINEL or b == NONE_SENTINEL:
                    push(NONE_SENTINEL)
                elif b == 0 or (a % b) != 0:
                    if mt_mode:
                        push(NONE_SENTINEL)
                    else:
                        return finalize("ABSTAIN", "EXACT_DIV_REFUSAL", strand_hex)
                else:
                    # Exact integer quotient (sign-consistent since a % b == 0)
                    push(wrap_i32(a // b))
            elif op == OP_I64_ADD:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                a, b = pair
                push(NONE_SENTINEL if (a == NONE_SENTINEL or b == NONE_SENTINEL) else wrap_i64(a + b))
            elif op == OP_I64_SUB:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                a, b = pair
                push(NONE_SENTINEL if (a == NONE_SENTINEL or b == NONE_SENTINEL) else wrap_i64(a - b))
            elif op == OP_Q16_ADD_SAT:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(q16_add_sat(pair[0], pair[1]))
            elif op == OP_Q16_SUB_SAT:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(q16_sub_sat(pair[0], pair[1]))
            elif op == OP_Q16_MUL_TIE_EVEN:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(q16_mul_tie_even(pair[0], pair[1]))
            elif op == OP_Q16_MAC_TIE_EVEN:
                if len(stack) < 3:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                acc = stack.pop()
                b = stack.pop()
                a = stack.pop()
                push(q16_add_sat(acc, q16_mul_tie_even(a, b)))
            elif op == OP_OPT_IS_NONE:
                v = pop1()
                if v is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(1 if v == NONE_SENTINEL else 0)
            elif op == OP_OPT_UNWRAP_OR_REFUSE:
                v = pop1()
                if v is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                if v == NONE_SENTINEL:
                    return finalize("ABSTAIN", "NONE_UNWRAP_REFUSAL", strand_hex)
                push(v)
            elif op == OP_BIT_XOR:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(wrap_i64((pair[0] & 0xFFFFFFFFFFFFFFFF) ^ (pair[1] & 0xFFFFFFFFFFFFFFFF)))
            elif op == OP_BIT_AND:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(wrap_i64((pair[0] & 0xFFFFFFFFFFFFFFFF) & (pair[1] & 0xFFFFFFFFFFFFFFFF)))
            elif op == OP_BIT_OR:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(wrap_i64((pair[0] & 0xFFFFFFFFFFFFFFFF) | (pair[1] & 0xFFFFFFFFFFFFFFFF)))
            elif op == OP_BIT_POPCNT:
                v = pop1()
                if v is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push((v & 0xFFFFFFFFFFFFFFFF).bit_count())
            elif op == OP_GF256_MUL:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(gf256_mul(pair[0] & 0xFF, pair[1] & 0xFF))
            elif op == OP_FWHT_BUTTERFLY:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                a, b = pair
                push(wrap_i64(a + b))
                push(wrap_i64(a - b))
            elif op == OP_2I_MUL:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(TWOI_CAYLEY[pair[0] % 120][pair[1] % 120])
            elif op == OP_2I_INV:
                v = pop1()
                if v is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(TWOI_INV[v % 120])
            elif op == OP_2I_COMMUTATOR:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                a, b = pair[0] % 120, pair[1] % 120
                ab = TWOI_CAYLEY[a][b]
                ai = TWOI_INV[a]
                bi = TWOI_INV[b]
                push(TWOI_CAYLEY[TWOI_CAYLEY[ab][ai]][bi])
            elif op == OP_FEISTEL_FWD:
                k = pop1()
                if k is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                feistel_L, feistel_R = feistel_2i_round_fwd(feistel_L, feistel_R, k & 0xFFFFFFFF)
            elif op == OP_FEISTEL_REV:
                k = pop1()
                if k is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                feistel_L, feistel_R = feistel_2i_round_rev(feistel_L, feistel_R, k & 0xFFFFFFFF)
            elif op == OP_S3_EQUATOR_GUARD:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                if not s3_equator_guard_ok(pair[0], pair[1]):
                    return finalize("REFUSED", "EQUATOR_GUARD_REFUSAL", strand_hex)
                push(1)
            elif op == OP_V5_VALUATION:
                v = pop1()
                if v is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(v5_valuation(v))
            elif op == OP_CHI5_CHARACTER:
                v = pop1()
                if v is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(chi5_character(v))
            elif op == OP_TROP_MAX_ADD:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(pair[0] if pair[0] >= pair[1] else pair[1])
            elif op == OP_TROP_MIN_ADD:
                pair = pop2()
                if pair is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                push(pair[0] if pair[0] <= pair[1] else pair[1])
            elif op == OP_ATP_CHECK:
                push(atp_budget - atp_used)
            elif op == OP_ATP_DEBIT:
                v = pop1()
                if v is None:
                    if mt_mode:
                        continue
                    return finalize("APOPTOSIS", "STACK_UNDERFLOW", strand_hex)
                if v < 0 or not debit(v):
                    return finalize("APOPTOSIS", "METABOLIC_EXHAUSTION", strand_hex)

        if not closed_orf:
            if mt_mode:
                mutation_flags |= 32
            else:
                return finalize("REFUSED", "UNTERMINATED_ORF_FAULT", strand_hex)

        # Update WAL64 chain at gene boundary
        grec = struct.pack("<16sIQ", wal_tip, motif_id, atp_used)
        wal_tip = sha256_domain("vdna.wal64.gene.v1", grec)[:16]

    return finalize("OK", "NONE", strand_hex)
