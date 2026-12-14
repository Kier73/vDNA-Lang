// vDNA-Lang Stage 1 Canonical Zero-Float Verilog-2001 Q16.16 Ties-To-Even Multiplier
// Synthesizable Verilog-2001 (0 latches, 0 floats, bit-exact with Python/C11/WASM/Rust/WGSL).
`timescale 1ns/1ps

module vdna_q16_mul_tie_even (
    input  wire signed [31:0] a,
    input  wire signed [31:0] b,
    output reg  signed [31:0] out_q16
);
    reg        neg;
    reg [31:0] ua;
    reg [31:0] ub;
    reg [63:0] prod;
    reg [47:0] q;
    reg [15:0] rem;
    reg        round_up;

    always @(*) begin
        neg = (a[31] ^ b[31]);
        ua  = a[31] ? (~a + 32'd1) : a;
        ub  = b[31] ? (~b + 32'd1) : b;
        prod = ua * ub;
        q    = prod[63:16];
        rem  = prod[15:0];
        round_up = (rem > 16'h8000) || ((rem == 16'h8000) && (q[0] == 1'b1));
        if (round_up) begin
            q = q + 48'd1;
        end
        if (neg) begin
            if (q >= 48'h000080000000) begin
                out_q16 = 32'sh80000000;
            end else begin
                out_q16 = -$signed(q[31:0]);
            end
        end else begin
            if (q >= 48'h00007FFFFFFF) begin
                out_q16 = 32'sh7FFFFFFF;
            end else begin
                out_q16 = $signed(q[31:0]);
            end
        end
    end
endmodule
