// =============================================================================
// File        : cv32a65x_fab_irq_lsram_periph.v
// Description : Pure-Fabric APB3 Stimulus & Verification Peripheral for OpenHW
//               CVA6 (cv32a65x) on PolarFire and PolarFire SoC FPGAs.
//
// Capabilities:
//   1. APB3 Control & Scratch Registers (0 wait states, registered PRDATA) to
//      verify AXI4 -> APB3 fabric register reads/writes while the CPU fetches
//      instructions and stack data concurrently from main AXI4 LSRAM.
//   2. 17-Channel Programmable Fabric Interrupt Controller aggregated onto
//      CVA6's standard Machine External Interrupt input (cpu_irq_o[0] -> irq_i[0],
//      MEIP mcause = 0x8000_000B; cpu_irq_o[1] = 1'b0):
//        - Channels [15:0] : 16 prioritized fabric interrupt sources
//        - Channel  [16]   : Direct external interrupt source
//      Supports individual channel assertion, simultaneous 17-way assertion
//      with deterministic priority claim readout (IRQ_CLAIM_TOP: ch 16 > 15..0),
//      and explicit W1C acknowledgment via APB3 IRQ_CLEAR.
//   3. Hardware Periodic / One-Shot Timer + Autonomous Dual-Port PolarFire
//      LSRAM (RAM1K20, 256 x 32-bit = 1 KB, 64 x 4-word frames) Producer:
//      On each timer tick (when auto_lsram_en=1), hardware writes a structured
//      4-word frame into fabric LSRAM:
//        Word 0 : {16'hF00D, seq[15:0]}         (Frame magic + sequence number)
//        Word 1 : free_cycle_cnt[31:0]          (Exact PCLK tick timestamp)
//        Word 2 : galois_lfsr32[31:0]           (Deterministic rotating payload)
//        Word 3 : word0 ^ word1 ^ word2 ^ slot  (Hardware XOR integrity tag)
//      and asserts the selected (or round-robin rotating 0..15) fabric IRQ
//      channel only after all 4 words are committed to RAM1K20.
//
// Memory Map (Base 0x7700_0000 on CoreAPB3 Slot 7):
//   0x000 : ID_VERSION     (RO)  32'hFAB1_A650
//   0x004 : SCRATCH0       (RW)  32-bit scratch register 0 (reset 0x0000_0000)
//   0x008 : SCRATCH1       (RW)  32-bit scratch register 1 (reset 0xA5A5_5A5A)
//   0x00C : SCRATCH_XOR    (RO)  Live (~SCRATCH0) ^ SCRATCH1
//   0x010 : IRQ_ENABLE     (RW)  [15:0] = Fabric_IRQ[15:0], [16] = Ext_IRQ16
//   0x014 : IRQ_PENDING    (RO)  [16:0] raw latched pending bits
//   0x018 : IRQ_FORCE_SET  (W1S) Write 1s to assert any subset of [16:0] at once
//   0x01C : IRQ_CLEAR      (W1C) Write 1s in ISR to clear pending bits [16:0]
//   0x020 : TMR_CTRL       (RW)  [0]=timer_en, [1]=auto_lsram_en,
//                                [2]=rotate_irq_en, [3]=oneshot_en,
//                                [7:4]=irq_line_sel, [8]=ext_irq_on_tick,
//                                [31]=soft_rst (W1P self-clearing)
//   0x024 : TMR_PERIOD     (RW)  Timer reload period in PCLK cycles (min 8)
//   0x028 : TMR_COUNT      (RO)  Live 32-bit timer counter
//   0x02C : PRODUCER_SEQ   (RO)  Total LSRAM frames produced by hardware timer
//   0x030 : LAST_FRAME_IDX (RO)  Most recently committed frame slot (0..63)
//   0x034 : FREE_CYCLE_LO  (RO)  Free-running 32-bit PCLK cycle counter
//   0x038 : APB_STATS      (RO)  [15:0] APB write count, [31:16] APB read count
//   0x03C : IRQ_CLAIM_TOP  (RO)  [31]=any_active, [28:24]=top_channel_id (16..0),
//                                [16:0]=(IRQ_PENDING & IRQ_ENABLE)
//   0x400..0x7FC : FAB_LSRAM[0..255] (RW, 1 KB RAM1K20, 1 APB wait-state on RD)
// =============================================================================

`timescale 1ns / 1ps

module cv32a65x_fab_irq_lsram_periph (
    input  wire        pclk,
    input  wire        presetn,
    input  wire        ndmreset_i,

    // -------------------------------------------------------------------------
    // APB3 Slave Interface (S_APB <- CoreAPB3 APBmslave7 @ 0x7700_0000)
    // -------------------------------------------------------------------------
    input  wire [31:0] s_apb_paddr,
    input  wire        s_apb_psel,
    input  wire        s_apb_penable,
    input  wire        s_apb_pwrite,
    input  wire [31:0] s_apb_pwdata,
    output wire [31:0] s_apb_prdata,
    output wire        s_apb_pready,
    output wire        s_apb_pslverr,

    // -------------------------------------------------------------------------
    // 2-Bit External Interrupt Vector -> cv32a65x_pf_top irq_i[1:0]
    //   cpu_irq_o[0] = Machine External IRQ (MEIP, OR of enabled pending [16:0])
    //   cpu_irq_o[1] = Supervisor External IRQ (tied 0 in M-mode profile)
    // -------------------------------------------------------------------------
    output wire [1:0]  cpu_irq_o
);

    localparam [31:0] PERIPH_ID_MAGIC = 32'hFAB1_A650;
    localparam [31:0] LFSR_INIT_SEED  = 32'hACE1_A600;
    localparam [31:0] LFSR_POLY_TAPS  = 32'h8020_0003;

    wire        sel_lsram     = (s_apb_paddr[11:10] == 2'b01);
    wire        sel_ctrl      = (s_apb_paddr[11:10] == 2'b00);
    wire [5:0]  ctrl_word_idx = s_apb_paddr[7:2];
    wire [7:0]  lsram_addr    = s_apb_paddr[9:2];

    wire        apb_setup_rd  = s_apb_psel && !s_apb_penable && !s_apb_pwrite;
    wire        apb_access    = s_apb_psel &&  s_apb_penable;

    reg [31:0] scratch0_q;
    reg [31:0] scratch1_q;
    reg [16:0] irq_enable_q;
    reg [16:0] irq_pending_q;

    reg        tmr_en_q;
    reg        auto_lsram_en_q;
    reg        rotate_irq_en_q;
    reg        oneshot_en_q;
    reg [3:0]  irq_line_sel_q;
    reg        ext_irq_on_tick_q;

    reg [31:0] tmr_period_q;
    reg [31:0] tmr_count_q;
    reg [3:0]  rot_irq_idx_q;

    reg [31:0] prod_seq_q;
    reg [5:0]  last_frame_idx_q;
    reg [31:0] lfsr_q;
    reg [31:0] free_cycle_q;
    reg [15:0] apb_wr_cnt_q;
    reg [15:0] apb_rd_cnt_q;

    reg        prod_active_q;
    reg [1:0]  prod_beat_q;
    reg [5:0]  snap_frame_idx_q;
    reg [3:0]  snap_irq_idx_q;
    reg        snap_ext_irq_q;
    reg [31:0] snap_w0_q;
    reg [31:0] snap_w1_q;
    reg [31:0] snap_w2_q;
    reg [31:0] snap_w3_q;

    reg        lsram_rd_wait_q;
    reg [31:0] prdata_reg_q;

    wire apb_lsram_wr_stall = apb_access && s_apb_pwrite && sel_lsram && prod_active_q;
    wire apb_lsram_rd_stall = apb_access && !s_apb_pwrite && sel_lsram && !lsram_rd_wait_q;

    assign s_apb_pready  = !(apb_lsram_wr_stall || apb_lsram_rd_stall);
    assign s_apb_pslverr = 1'b0;
    assign s_apb_prdata  = prdata_reg_q;

    wire apb_wr_fire = apb_access &&  s_apb_pwrite && s_apb_pready;
    wire apb_rd_fire = apb_access && !s_apb_pwrite && s_apb_pready;

    wire ctrl_wr_fire = apb_wr_fire && sel_ctrl;
    wire soft_rst_req = ctrl_wr_fire && (ctrl_word_idx == 6'h08) && s_apb_pwdata[31];

    wire [31:0] lfsr_safe = (lfsr_q == 32'h0000_0000) ? LFSR_INIT_SEED : lfsr_q;
    wire [31:0] lfsr_next = lfsr_safe[0] ? ((lfsr_safe >> 1) ^ LFSR_POLY_TAPS)
                                         :  (lfsr_safe >> 1);

    wire [31:0] eff_period     = (tmr_period_q < 32'd8) ? 32'd8 : tmr_period_q;
    wire        tmr_tick       = tmr_en_q && (tmr_count_q >= (eff_period - 32'd1));
    wire [3:0]  active_irq_idx = rotate_irq_en_q ? rot_irq_idx_q : irq_line_sel_q;

    // -------------------------------------------------------------------------
    // Dual-Port 1 KB LSRAM (256 x 32-bit -> Hard RAM1K20 Inference)
    // -------------------------------------------------------------------------
    (* syn_ramstyle = "lsram" *) reg [31:0] fab_lsram [0:255];
    reg [31:0] ram_rdata_q;

    reg [31:0] prod_wdata_mux;
    always @(*) begin
        case (prod_beat_q)
            2'd0:    prod_wdata_mux = snap_w0_q;
            2'd1:    prod_wdata_mux = snap_w1_q;
            2'd2:    prod_wdata_mux = snap_w2_q;
            default: prod_wdata_mux = snap_w3_q;
        endcase
    end

    wire        ram_we    = prod_active_q || (apb_wr_fire && sel_lsram);
    wire [7:0]  ram_waddr = prod_active_q ? {snap_frame_idx_q, prod_beat_q} : lsram_addr;
    wire [31:0] ram_wdata = prod_active_q ? prod_wdata_mux                  : s_apb_pwdata;

    always @(posedge pclk) begin
        if (ram_we) begin
            fab_lsram[ram_waddr] <= ram_wdata;
        end
        ram_rdata_q <= fab_lsram[lsram_addr];
    end

    // -------------------------------------------------------------------------
    // Highest-Priority Active IRQ Encoder (Channel 16 > 15 > ... > 0)
    // -------------------------------------------------------------------------
    wire [16:0] irq_active     = irq_pending_q & irq_enable_q;
    wire        irq_any_active = |irq_active;

    reg [4:0] irq_top_id;
    always @(*) begin
        if      (irq_active[16]) irq_top_id = 5'd16;
        else if (irq_active[15]) irq_top_id = 5'd15;
        else if (irq_active[14]) irq_top_id = 5'd14;
        else if (irq_active[13]) irq_top_id = 5'd13;
        else if (irq_active[12]) irq_top_id = 5'd12;
        else if (irq_active[11]) irq_top_id = 5'd11;
        else if (irq_active[10]) irq_top_id = 5'd10;
        else if (irq_active[9])  irq_top_id = 5'd9;
        else if (irq_active[8])  irq_top_id = 5'd8;
        else if (irq_active[7])  irq_top_id = 5'd7;
        else if (irq_active[6])  irq_top_id = 5'd6;
        else if (irq_active[5])  irq_top_id = 5'd5;
        else if (irq_active[4])  irq_top_id = 5'd4;
        else if (irq_active[3])  irq_top_id = 5'd3;
        else if (irq_active[2])  irq_top_id = 5'd2;
        else if (irq_active[1])  irq_top_id = 5'd1;
        else                     irq_top_id = 5'd0;
    end

    // -------------------------------------------------------------------------
    // Control Register Read Mux (latched into prdata_reg_q during APB SETUP)
    // -------------------------------------------------------------------------
    reg [31:0] ctrl_rdata_mux;
    always @(*) begin
        case (ctrl_word_idx)
            6'h00:   ctrl_rdata_mux = PERIPH_ID_MAGIC;
            6'h01:   ctrl_rdata_mux = scratch0_q;
            6'h02:   ctrl_rdata_mux = scratch1_q;
            6'h03:   ctrl_rdata_mux = (~scratch0_q) ^ scratch1_q;
            6'h04:   ctrl_rdata_mux = {15'd0, irq_enable_q};
            6'h05:   ctrl_rdata_mux = {15'd0, irq_pending_q};
            6'h08:   ctrl_rdata_mux = {23'd0, ext_irq_on_tick_q, irq_line_sel_q,
                                       oneshot_en_q, rotate_irq_en_q,
                                       auto_lsram_en_q, tmr_en_q};
            6'h09:   ctrl_rdata_mux = tmr_period_q;
            6'h0A:   ctrl_rdata_mux = tmr_count_q;
            6'h0B:   ctrl_rdata_mux = prod_seq_q;
            6'h0C:   ctrl_rdata_mux = {26'd0, last_frame_idx_q};
            6'h0D:   ctrl_rdata_mux = free_cycle_q;
            6'h0E:   ctrl_rdata_mux = {apb_rd_cnt_q, apb_wr_cnt_q};
            6'h0F:   ctrl_rdata_mux = {irq_any_active, 2'b00, irq_top_id, 7'd0, irq_active};
            default: ctrl_rdata_mux = 32'h0000_0000;
        endcase
    end

    wire unused_apb_addr = &{1'b0, s_apb_paddr[31:12], s_apb_paddr[1:0]};

    wire [16:0] apb_irq_force_mask = (ctrl_wr_fire && (ctrl_word_idx == 6'h06))
                                     ? s_apb_pwdata[16:0] : 17'd0;
    wire [16:0] apb_irq_clear_mask = (ctrl_wr_fire && (ctrl_word_idx == 6'h07))
                                     ? s_apb_pwdata[16:0] : 17'd0;

    reg [16:0] hw_tmr_irq_set_mask;
    always @(*) begin
        hw_tmr_irq_set_mask = 17'd0;
        if (tmr_tick && !auto_lsram_en_q) begin
            hw_tmr_irq_set_mask[active_irq_idx] = 1'b1;
            if (ext_irq_on_tick_q) begin
                hw_tmr_irq_set_mask[16] = 1'b1;
            end
        end
        if (prod_active_q && (prod_beat_q == 2'd3)) begin
            hw_tmr_irq_set_mask[snap_irq_idx_q] = 1'b1;
            if (snap_ext_irq_q) begin
                hw_tmr_irq_set_mask[16] = 1'b1;
            end
        end
    end

    // -------------------------------------------------------------------------
    // Main Sequential Logic (Registers, Timer, Producer & APB Read Pipeline)
    // -------------------------------------------------------------------------
    always @(posedge pclk or negedge presetn) begin
        if (!presetn) begin
            scratch0_q        <= 32'h0000_0000;
            scratch1_q        <= 32'hA5A5_5A5A;
            irq_enable_q      <= 17'd0;
            irq_pending_q     <= 17'd0;

            tmr_en_q          <= 1'b0;
            auto_lsram_en_q   <= 1'b0;
            rotate_irq_en_q   <= 1'b0;
            oneshot_en_q      <= 1'b0;
            irq_line_sel_q    <= 4'd0;
            ext_irq_on_tick_q <= 1'b0;

            tmr_period_q      <= 32'd3000;
            tmr_count_q       <= 32'd0;
            rot_irq_idx_q     <= 4'd0;

            prod_seq_q        <= 32'd0;
            last_frame_idx_q  <= 6'd0;
            lfsr_q            <= LFSR_INIT_SEED;
            free_cycle_q      <= 32'd0;
            apb_wr_cnt_q      <= 16'd0;
            apb_rd_cnt_q      <= 16'd0;

            prod_active_q     <= 1'b0;
            prod_beat_q       <= 2'd0;
            snap_frame_idx_q  <= 6'd0;
            snap_irq_idx_q    <= 4'd0;
            snap_ext_irq_q    <= 1'b0;
            snap_w0_q         <= 32'd0;
            snap_w1_q         <= 32'd0;
            snap_w2_q         <= 32'd0;
            snap_w3_q         <= 32'd0;

            lsram_rd_wait_q   <= 1'b0;
            prdata_reg_q      <= 32'h0000_0000;
        end else begin
            free_cycle_q <= free_cycle_q + 32'd1;

            if (apb_setup_rd && sel_ctrl) begin
                prdata_reg_q <= ctrl_rdata_mux;
            end else if (apb_setup_rd && !sel_ctrl && !sel_lsram) begin
                prdata_reg_q <= 32'h0000_0000;
            end

            if (apb_access && !s_apb_pwrite && sel_lsram) begin
                if (!lsram_rd_wait_q) begin
                    prdata_reg_q    <= ram_rdata_q;
                    lsram_rd_wait_q <= 1'b1;
                end else begin
                    lsram_rd_wait_q <= 1'b0;
                end
            end else begin
                lsram_rd_wait_q <= 1'b0;
            end

            if (apb_wr_fire) begin
                apb_wr_cnt_q <= apb_wr_cnt_q + 16'd1;
            end
            if (apb_rd_fire) begin
                apb_rd_cnt_q <= apb_rd_cnt_q + 16'd1;
            end

            if (ndmreset_i || soft_rst_req) begin
                irq_enable_q      <= 17'd0;
                irq_pending_q     <= 17'd0;
                tmr_en_q          <= 1'b0;
                auto_lsram_en_q   <= 1'b0;
                rotate_irq_en_q   <= 1'b0;
                oneshot_en_q      <= 1'b0;
                irq_line_sel_q    <= 4'd0;
                ext_irq_on_tick_q <= 1'b0;
                tmr_count_q       <= 32'd0;
                rot_irq_idx_q     <= 4'd0;
                prod_seq_q        <= 32'd0;
                last_frame_idx_q  <= 6'd0;
                lfsr_q            <= LFSR_INIT_SEED;
                prod_active_q     <= 1'b0;
                prod_beat_q       <= 2'd0;
            end else begin
                irq_pending_q <= (irq_pending_q & ~apb_irq_clear_mask) |
                                 apb_irq_force_mask |
                                 hw_tmr_irq_set_mask;

                if (ctrl_wr_fire) begin
                    case (ctrl_word_idx)
                        6'h01: scratch0_q   <= s_apb_pwdata;
                        6'h02: scratch1_q   <= s_apb_pwdata;
                        6'h04: irq_enable_q <= s_apb_pwdata[16:0];
                        6'h08: begin
                            tmr_en_q          <= s_apb_pwdata[0];
                            auto_lsram_en_q   <= s_apb_pwdata[1];
                            rotate_irq_en_q   <= s_apb_pwdata[2];
                            oneshot_en_q      <= s_apb_pwdata[3];
                            irq_line_sel_q    <= s_apb_pwdata[7:4];
                            ext_irq_on_tick_q <= s_apb_pwdata[8];
                            if (!s_apb_pwdata[0]) begin
                                tmr_count_q <= 32'd0;
                            end
                        end
                        6'h09: begin
                            tmr_period_q <= s_apb_pwdata;
                            tmr_count_q  <= 32'd0;
                        end
                        default: ;
                    endcase
                end

                if (tmr_en_q) begin
                    if (tmr_tick) begin
                        tmr_count_q <= 32'd0;
                        if (oneshot_en_q) begin
                            tmr_en_q <= 1'b0;
                        end
                        if (rotate_irq_en_q) begin
                            rot_irq_idx_q <= rot_irq_idx_q + 4'd1;
                        end

                        if (auto_lsram_en_q && !prod_active_q) begin
                            prod_active_q    <= 1'b1;
                            prod_beat_q      <= 2'd0;
                            snap_frame_idx_q <= prod_seq_q[5:0];
                            snap_irq_idx_q   <= active_irq_idx;
                            snap_ext_irq_q   <= ext_irq_on_tick_q;
                            snap_w0_q        <= {16'hF00D, prod_seq_q[15:0]};
                            snap_w1_q        <= free_cycle_q;
                            snap_w2_q        <= lfsr_safe;
                            snap_w3_q        <= {16'hF00D, prod_seq_q[15:0]} ^
                                                free_cycle_q ^
                                                lfsr_safe ^
                                                {26'd0, prod_seq_q[5:0]};
                        end
                    end else begin
                        tmr_count_q <= tmr_count_q + 32'd1;
                    end
                end

                if (prod_active_q) begin
                    if (prod_beat_q == 2'd3) begin
                        prod_active_q    <= 1'b0;
                        prod_beat_q      <= 2'd0;
                        last_frame_idx_q <= snap_frame_idx_q;
                        prod_seq_q       <= prod_seq_q + 32'd1;
                        lfsr_q           <= lfsr_next;
                    end else begin
                        prod_beat_q <= prod_beat_q + 2'd1;
                    end
                end
            end
        end
    end

    assign cpu_irq_o = {1'b0, irq_any_active};

endmodule
