// vDNA-Lang Stage 4 Synthesizable Zero-Latch Moore-Minimized Ribosome Core + K5 Guard RTL (v0.4)
// Strictly adheres to SAVCE T-08 (Moore FSM minimization, zero inferred latches),
// T-14 (zero-trig S3 bit-shift equator guard), and T-25 (zero '*' arithmetic multipliers, zero floats).
// 7 Minimized Moore States:
//   3'd0 S_IDLE       | 3'd1 S_FETCH   | 3'd2 S_DECODE
//   3'd3 S_EXEC       | 3'd4 S_ROLLBACK| 3'd5 S_HALT_OK | 3'd6 S_HALT_FAULT

module vdna_moore_fsm_rtl (
    input  wire        clk,
    input  wire        rst_n,
    input  wire        start,
    input  wire [7:0]  codon_in,
    input  wire [15:0] atp_budget_in,
    input  wire [6:0]  two_i_a,
    input  wire [6:0]  two_i_b,
    input  wire [7:0]  gf_a,
    input  wire [7:0]  gf_b,
    input  wire signed [31:0] s3_qw_q16,
    input  wire signed [31:0] s3_eps_q16,
    input  wire [9:0]  k5_face_mask,
    input  wire        membrane_active,

    output wire [2:0]  moore_state,
    output wire        halted,
    output wire        faulted,
    output wire        rollback_strobe,
    output wire [15:0] atp_remaining,
    output wire [13:0] two_i_bram_addr,
    output wire [7:0]  gf_prod,
    output wire        s3_equator_ok,
    output wire [2:0]  k5_fault_class,
    output wire [3:0]  k5_target_idx
);
    localparam [2:0] S_IDLE       = 3'd0;
    localparam [2:0] S_FETCH      = 3'd1;
    localparam [2:0] S_DECODE     = 3'd2;
    localparam [2:0] S_EXEC       = 3'd3;
    localparam [2:0] S_ROLLBACK   = 3'd4;
    localparam [2:0] S_HALT_OK    = 3'd5;
    localparam [2:0] S_HALT_FAULT = 3'd6;

    reg [2:0]  state_q, state_d;
    reg [15:0] atp_q, atp_d;
    reg [7:0]  op_q, op_d;

    // 1. Multiplier-free 2I 120x120 BRAM address: 120a + b = (a<<7) - (a<<3) + b
    wire [13:0] a_shl7 = {two_i_a, 7'b0000000};
    wire [13:0] a_shl3 = {4'b0000, two_i_a, 3'b000};
    assign two_i_bram_addr = (a_shl7 - a_shl3) + {7'b0000000, two_i_b};

    // 2. Multiplier-free combinational GF(2^8) mod 0x11B
    wire [7:0] s0 = gf_a;
    wire [7:0] s1 = s0[7] ? ({s0[6:0], 1'b0} ^ 8'h1B) : {s0[6:0], 1'b0};
    wire [7:0] s2 = s1[7] ? ({s1[6:0], 1'b0} ^ 8'h1B) : {s1[6:0], 1'b0};
    wire [7:0] s3 = s2[7] ? ({s2[6:0], 1'b0} ^ 8'h1B) : {s2[6:0], 1'b0};
    wire [7:0] s4 = s3[7] ? ({s3[6:0], 1'b0} ^ 8'h1B) : {s3[6:0], 1'b0};
    wire [7:0] s5 = s4[7] ? ({s4[6:0], 1'b0} ^ 8'h1B) : {s4[6:0], 1'b0};
    wire [7:0] s6 = s5[7] ? ({s5[6:0], 1'b0} ^ 8'h1B) : {s5[6:0], 1'b0};
    wire [7:0] s7 = s6[7] ? ({s6[6:0], 1'b0} ^ 8'h1B) : {s6[6:0], 1'b0};
    assign gf_prod = (gf_b[0] ? s0 : 8'h00) ^ (gf_b[1] ? s1 : 8'h00) ^
                     (gf_b[2] ? s2 : 8'h00) ^ (gf_b[3] ? s3 : 8'h00) ^
                     (gf_b[4] ? s4 : 8'h00) ^ (gf_b[5] ? s5 : 8'h00) ^
                     (gf_b[6] ? s6 : 8'h00) ^ (gf_b[7] ? s7 : 8'h00);

    // 3. Zero-trig conservative S3 bit-shift equator guard
    wire signed [31:0] abs_qw   = s3_qw_q16[31] ? -s3_qw_q16 : s3_qw_q16;
    wire signed [31:0] half_eps = s3_eps_q16 >>> 1;
    assign s3_equator_ok = (abs_qw > half_eps);

    // 4. Combinational K5 5-Class Sheaf Fault Classifier (0 latches, 0 multipliers)
    wire [3:0] k5_pop =
        {3'b0, k5_face_mask[0]} + {3'b0, k5_face_mask[1]} + {3'b0, k5_face_mask[2]} +
        {3'b0, k5_face_mask[3]} + {3'b0, k5_face_mask[4]} + {3'b0, k5_face_mask[5]} +
        {3'b0, k5_face_mask[6]} + {3'b0, k5_face_mask[7]} + {3'b0, k5_face_mask[8]} +
        {3'b0, k5_face_mask[9]};

    reg [2:0] k5_fc_c;
    reg [3:0] k5_ti_c;
    always @(*) begin
        k5_fc_c = 3'd4;
        k5_ti_c = 4'hF;
        if (k5_pop == 4'd0) begin
            k5_fc_c = 3'd0;
        end else if (k5_pop == 4'd3) begin
            case (k5_face_mask)
                10'h007: begin k5_fc_c = 3'd1; k5_ti_c = 4'd0; end
                10'h019: begin k5_fc_c = 3'd1; k5_ti_c = 4'd1; end
                10'h02A: begin k5_fc_c = 3'd1; k5_ti_c = 4'd2; end
                10'h034: begin k5_fc_c = 3'd1; k5_ti_c = 4'd3; end
                10'h0C1: begin k5_fc_c = 3'd1; k5_ti_c = 4'd4; end
                10'h142: begin k5_fc_c = 3'd1; k5_ti_c = 4'd5; end
                10'h184: begin k5_fc_c = 3'd1; k5_ti_c = 4'd6; end
                10'h248: begin k5_fc_c = 3'd1; k5_ti_c = 4'd7; end
                10'h290: begin k5_fc_c = 3'd1; k5_ti_c = 4'd8; end
                10'h320: begin k5_fc_c = 3'd1; k5_ti_c = 4'd9; end
                default: begin k5_fc_c = 3'd4; k5_ti_c = 4'hF; end
            endcase
        end else if (k5_pop == 4'd6) begin
            if      ((k5_face_mask & 10'h3C0) == 10'h000) begin k5_fc_c = 3'd3; k5_ti_c = 4'd0; end
            else if ((k5_face_mask & 10'h238) == 10'h000) begin k5_fc_c = 3'd3; k5_ti_c = 4'd1; end
            else if ((k5_face_mask & 10'h126) == 10'h000) begin k5_fc_c = 3'd3; k5_ti_c = 4'd2; end
            else if ((k5_face_mask & 10'h095) == 10'h000) begin k5_fc_c = 3'd3; k5_ti_c = 4'd3; end
            else if ((k5_face_mask & 10'h04B) == 10'h000) begin k5_fc_c = 3'd3; k5_ti_c = 4'd4; end
            else begin k5_fc_c = 3'd2; k5_ti_c = 4'hF; end
        end else if (k5_pop == 4'd4 || k5_pop == 4'd5) begin
            k5_fc_c = 3'd2;
        end else begin
            k5_fc_c = 3'd4;
        end
    end
    assign k5_fault_class = k5_fc_c;
    assign k5_target_idx  = k5_ti_c;

    // 5. Exact Opcode ATP Cost LUT (combinational, default covers all 256 values -> 0 latches)
    reg [15:0] op_cost;
    always @(*) begin
        case (op_q)
            8'h00, 8'h28, 8'h29, 8'h2A, 8'h2B, 8'h2C, 8'hD8, 8'hE8: op_cost = 16'd1;
            8'h18, 8'h1B, 8'h24, 8'h25, 8'h40, 8'h41, 8'h42, 8'h48,
            8'h49, 8'h4A, 8'h4B, 8'hAC, 8'hAD, 8'hE0, 8'hE1:        op_cost = 16'd2;
            8'h4D, 8'h72, 8'h80, 8'h81, 8'h83, 8'h88, 8'h89, 8'h90,
            8'hA0, 8'hA1, 8'hB0, 8'hD4, 8'hE4, 8'hE5:               op_cost = 16'd4;
            8'h4C:                                                  op_cost = 16'd8;
            8'h30, 8'h34, 8'h38, 8'h94:                             op_cost = 16'd16;
            8'h0C:                                                  op_cost = 16'd0;
            default:                                                op_cost = 16'hFFFF; // illegal opcode
        endcase
    end

    // 6. Strict Zero-Latch Moore FSM Next-State Logic
    always @(*) begin
        state_d = state_q;
        atp_d   = atp_q;
        op_d    = op_q;

        case (state_q)
            S_IDLE: begin
                if (start) begin
                    atp_d   = atp_budget_in;
                    state_d = S_FETCH;
                end
            end
            S_FETCH: begin
                op_d    = codon_in;
                state_d = S_DECODE;
            end
            S_DECODE: begin
                if (op_q == 8'h0C) begin
                    state_d = S_HALT_OK;
                end else if (op_cost == 16'hFFFF || atp_q < op_cost) begin
                    state_d = S_HALT_FAULT;
                end else begin
                    atp_d   = atp_q - op_cost;
                    state_d = S_EXEC;
                end
            end
            S_EXEC: begin
                // Check Equator Guard (0x90) or Sheaf H^1 (0x30) fault -> Rollback if inside membrane!
                if ((op_q == 8'h90 && !s3_equator_ok) || (op_q == 8'h30 && (k5_fc_c == 3'd2 || k5_fc_c == 3'd4))) begin
                    state_d = membrane_active ? S_ROLLBACK : S_HALT_FAULT;
                end else begin
                    state_d = S_FETCH;
                end
            end
            S_ROLLBACK: begin
                state_d = S_FETCH;
            end
            S_HALT_OK: begin
                if (!start) state_d = S_IDLE;
            end
            S_HALT_FAULT: begin
                if (!start) state_d = S_IDLE;
            end
            default: begin
                state_d = S_HALT_FAULT;
            end
        endcase
    end

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            state_q <= S_IDLE;
            atp_q   <= 16'd0;
            op_q    <= 8'd0;
        end else begin
            state_q <= state_d;
            atp_q   <= atp_d;
            op_q    <= op_d;
        end
    end

    // Strict Moore outputs: function ONLY of registered state_q & atp_q!
    assign moore_state     = state_q;
    assign halted          = (state_q == S_HALT_OK) || (state_q == S_HALT_FAULT);
    assign faulted         = (state_q == S_HALT_FAULT);
    assign rollback_strobe = (state_q == S_ROLLBACK);
    assign atp_remaining   = atp_q;
endmodule
