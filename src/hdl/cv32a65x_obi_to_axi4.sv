// OBI v1.5 to AMBA AXI4 Master Bridge for CVA6 (cv32a65x, MEM_OBI) on PolarFire / PolarFire SoC
//
// Features:
// - Registered AXI4 address and write-data channels (zero combinational loop between
//   OBI req/gnt and AXI4 VALID/READY).
// - Supports 64-bit OBI instruction fetch (OBI_DATA_WIDTH = 64, READ_ONLY = 1) over a
//   32-bit AMBA AXI4 fabric via 2-beat INCR bursts (ARLEN = 1, ARSIZE = 32-bit),
//   delivering a full 64-bit fetch block ({word_hi, word_lo}) per OBI response.
// - 2-entry in-order response FIFO preserving OBI transaction IDs (obi_aid_i -> obi_rid_o),
//   required by CVA6 load_unit when NrLoadBufEntries = 2.
// - Protocol-safe handling of CVA6 speculative fetch cancellation (obi_flush_presented_i)
//   in READ_ONLY mode: ungranted presented fetches marked flushed are retired in-order
//   without issuing unnecessary AXI4 AR transactions.
// - Strict read/write serialization on the Data master so independent AXI4 R and B
//   channels always complete in program order.

module cv32a65x_obi_to_axi4 #(
  parameter int unsigned AXI_ID_WIDTH   = 1,
  parameter int unsigned AXI_LOCK_WIDTH = 1,
  parameter int unsigned OBI_ID_WIDTH   = 1,
  parameter int unsigned OBI_DATA_WIDTH = 32,
  parameter bit          READ_ONLY      = 1'b0
) (
  input  logic                      clk_i,
  input  logic                      rst_ni,

  // OBI Slave side
  input  logic                      obi_req_i,
  output logic                      obi_gnt_o,
  input  logic [31:0]               obi_addr_i,
  input  logic                      obi_we_i,
  input  logic [ 3:0]               obi_be_i,
  input  logic [31:0]               obi_wdata_i,
  input  logic [OBI_ID_WIDTH-1:0]   obi_aid_i,
  input  logic [ 1:0]               obi_memtype_i,
  input  logic [ 2:0]               obi_prot_i,
  input  logic [ 5:0]               obi_atop_i,
  input  logic                      obi_flush_inflight_i,
  input  logic                      obi_flush_presented_i,
  input  logic                      obi_rready_i,
  output logic                      obi_rvalid_o,
  output logic [OBI_DATA_WIDTH-1:0] obi_rdata_o,
  output logic [OBI_ID_WIDTH-1:0]   obi_rid_o,
  output logic                      obi_err_o,
  output logic                      obi_exokay_o,
  output logic                      busy_o,

  // AMBA AXI4 Master interface (32-bit AXI4 data fabric)
  output logic [AXI_ID_WIDTH-1:0]   m_axi_awid_o,
  output logic [31:0]               m_axi_awaddr_o,
  output logic [ 7:0]               m_axi_awlen_o,
  output logic [ 2:0]               m_axi_awsize_o,
  output logic [ 1:0]               m_axi_awburst_o,
  output logic [AXI_LOCK_WIDTH-1:0] m_axi_awlock_o,
  output logic [ 3:0]               m_axi_awcache_o,
  output logic [ 2:0]               m_axi_awprot_o,
  output logic [ 3:0]               m_axi_awqos_o,
  output logic [ 3:0]               m_axi_awregion_o,
  output logic                      m_axi_awvalid_o,
  input  logic                      m_axi_awready_i,

  output logic [31:0]               m_axi_wdata_o,
  output logic [ 3:0]               m_axi_wstrb_o,
  output logic                      m_axi_wlast_o,
  output logic                      m_axi_wvalid_o,
  input  logic                      m_axi_wready_i,

  input  logic [AXI_ID_WIDTH-1:0]   m_axi_bid_i,
  input  logic [ 1:0]               m_axi_bresp_i,
  input  logic                      m_axi_bvalid_i,
  output logic                      m_axi_bready_o,

  output logic [AXI_ID_WIDTH-1:0]   m_axi_arid_o,
  output logic [31:0]               m_axi_araddr_o,
  output logic [ 7:0]               m_axi_arlen_o,
  output logic [ 2:0]               m_axi_arsize_o,
  output logic [ 1:0]               m_axi_arburst_o,
  output logic [AXI_LOCK_WIDTH-1:0] m_axi_arlock_o,
  output logic [ 3:0]               m_axi_arcache_o,
  output logic [ 2:0]               m_axi_arprot_o,
  output logic [ 3:0]               m_axi_arqos_o,
  output logic [ 3:0]               m_axi_arregion_o,
  output logic                      m_axi_arvalid_o,
  input  logic                      m_axi_arready_i,

  input  logic [AXI_ID_WIDTH-1:0]   m_axi_rid_i,
  input  logic [31:0]               m_axi_rdata_i,
  input  logic [ 1:0]               m_axi_rresp_i,
  input  logic                      m_axi_rlast_i,
  input  logic                      m_axi_rvalid_i,
  output logic                      m_axi_rready_o
);

  localparam logic [31:0] RV_NOP       = 32'h0000_0013;
  localparam bit          BURST64_MODE = READ_ONLY && (OBI_DATA_WIDTH == 64);

  logic is_excl_req;
  assign is_excl_req = (!READ_ONLY) && (obi_atop_i[5:3] == 3'b011);

  // Derive natural AXI4 transfer size and aligned byte address
  logic [ 2:0] req_axsize;
  logic [31:0] req_axaddr;

  always_comb begin
    if (BURST64_MODE) begin
      req_axsize = 3'b010;
      req_axaddr = {obi_addr_i[31:3], 3'b000};
    end else if (READ_ONLY) begin
      req_axsize = 3'b010;
      req_axaddr = {obi_addr_i[31:2], 2'b00};
    end else begin
      unique case (obi_be_i)
        4'b0001: begin req_axsize = 3'b000; req_axaddr = {obi_addr_i[31:2], 2'b00}; end
        4'b0010: begin req_axsize = 3'b000; req_axaddr = {obi_addr_i[31:2], 2'b01}; end
        4'b0100: begin req_axsize = 3'b000; req_axaddr = {obi_addr_i[31:2], 2'b10}; end
        4'b1000: begin req_axsize = 3'b000; req_axaddr = {obi_addr_i[31:2], 2'b11}; end
        4'b0011: begin req_axsize = 3'b001; req_axaddr = {obi_addr_i[31:2], 2'b00}; end
        4'b1100: begin req_axsize = 3'b001; req_axaddr = {obi_addr_i[31:2], 2'b10}; end
        default: begin req_axsize = 3'b010; req_axaddr = {obi_addr_i[31:2], 2'b00}; end
      endcase
    end
  end

  // Map OBI memtype/prot to AXI4 AxCACHE & AxPROT
  logic [3:0] req_axcache;
  logic [2:0] req_axprot;
  assign req_axcache = {2'b00, obi_memtype_i[1], obi_memtype_i[0]};
  assign req_axprot  = {READ_ONLY ? 1'b1 : ~obi_prot_i[0], 1'b0, obi_prot_i[2]};

  // AXI4 request channel registers
  logic        arvalid_q;
  logic        awvalid_q;
  logic        wvalid_q;
  logic [31:0] addr_q;
  logic [ 2:0] size_q;
  logic [ 3:0] cache_q;
  logic [ 2:0] prot_q;
  logic        lock_q;
  logic [31:0] wdata_q;
  logic [ 3:0] wstrb_q;

  // 2-entry in-order response tracking FIFO
  logic [OBI_ID_WIDTH-1:0] slot_aid_q      [0:1];
  logic [             1:0] slot_is_write_q;
  logic [             1:0] slot_is_dummy_q;
  logic                    wr_ptr_q;
  logic                    rd_ptr_q;
  logic [             1:0] cnt_q;
  logic                    inflight_write_q;
  logic                    abort_presented_q;

  // 2-beat burst lower-word assembly registers (used when BURST64_MODE == 1)
  logic                    r_beat1_q;
  logic [31:0]             rdata_lo_q;
  logic                    r_err_lo_q;

  logic req_channels_busy;
  logic eff_we;
  logic can_accept_read;
  logic can_accept_write;

  assign eff_we            = READ_ONLY ? 1'b0 : obi_we_i;
  assign req_channels_busy = arvalid_q | awvalid_q | wvalid_q;

  assign can_accept_read   = (!inflight_write_q) && (cnt_q < 2'd2) &&
                             (!req_channels_busy || (READ_ONLY && abort_presented_q));
  assign can_accept_write  = (!READ_ONLY) && !req_channels_busy && (cnt_q == 2'd0);

  assign obi_gnt_o = obi_req_i && (eff_we ? can_accept_write : can_accept_read);

  logic accept_req;
  logic req_is_aborted;
  assign accept_req     = obi_req_i && obi_gnt_o;
  assign req_is_aborted = READ_ONLY && (abort_presented_q || obi_flush_presented_i);

  // Head-of-queue retirement decode
  logic head_valid;
  logic head_is_dummy;
  logic head_is_write;
  logic head_is_axi_read;

  assign head_valid       = (cnt_q != 2'd0);
  assign head_is_dummy    = READ_ONLY && head_valid && slot_is_dummy_q[rd_ptr_q];
  assign head_is_write    = (!READ_ONLY) && head_valid && slot_is_write_q[rd_ptr_q];
  assign head_is_axi_read = head_valid && !head_is_dummy && !head_is_write;

  logic r_final_beat;
  logic r_beat0_fire;
  logic dummy_fire;
  logic r_fire;
  logic b_fire;
  logic resp_fire;

  assign r_final_beat = !BURST64_MODE || r_beat1_q || m_axi_rlast_i;
  assign r_beat0_fire = BURST64_MODE && head_is_axi_read && !r_beat1_q &&
                        m_axi_rvalid_i && m_axi_rready_o && !m_axi_rlast_i;

  assign dummy_fire   = head_is_dummy && obi_rready_i;
  assign r_fire       = head_is_axi_read && r_final_beat && m_axi_rvalid_i && m_axi_rready_o;
  assign b_fire       = (!READ_ONLY) && head_is_write && m_axi_bvalid_i && m_axi_bready_o;
  assign resp_fire    = dummy_fire || r_fire || b_fire;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      arvalid_q         <= 1'b0;
      awvalid_q         <= 1'b0;
      wvalid_q          <= 1'b0;
      addr_q            <= 32'h0;
      size_q            <= 3'b010;
      cache_q           <= 4'h0;
      prot_q            <= 3'h0;
      lock_q            <= 1'b0;
      wdata_q           <= 32'h0;
      wstrb_q           <= 4'h0;
      slot_aid_q[0]     <= '0;
      slot_aid_q[1]     <= '0;
      slot_is_write_q   <= 2'b00;
      slot_is_dummy_q   <= 2'b00;
      wr_ptr_q          <= 1'b0;
      rd_ptr_q          <= 1'b0;
      cnt_q             <= 2'd0;
      inflight_write_q  <= 1'b0;
      abort_presented_q <= 1'b0;
      r_beat1_q         <= 1'b0;
      rdata_lo_q        <= 32'h0;
      r_err_lo_q        <= 1'b0;
    end else begin
      // Clear AXI4 request valid flags on channel handshakes
      if (arvalid_q && m_axi_arready_i) begin
        arvalid_q <= 1'b0;
      end
      if (!READ_ONLY) begin
        if (awvalid_q && m_axi_awready_i) begin
          awvalid_q <= 1'b0;
        end
        if (wvalid_q && m_axi_wready_i) begin
          wvalid_q <= 1'b0;
        end
      end

      // Capture Beat 0 of a 2-beat 64-bit instruction fetch burst
      if (BURST64_MODE) begin
        if (r_beat0_fire) begin
          r_beat1_q  <= 1'b1;
          rdata_lo_q <= m_axi_rdata_i;
          r_err_lo_q <= m_axi_rresp_i[1];
        end else if (r_fire) begin
          r_beat1_q  <= 1'b0;
          r_err_lo_q <= 1'b0;
        end
      end

      // Remember speculative cancellation of a fetch waiting for grant
      if (READ_ONLY) begin
        if (accept_req) begin
          abort_presented_q <= 1'b0;
        end else if (obi_req_i && !obi_gnt_o && obi_flush_presented_i) begin
          abort_presented_q <= 1'b1;
        end else if (!obi_req_i) begin
          abort_presented_q <= 1'b0;
        end
      end

      // Enqueue accepted OBI request
      if (accept_req) begin
        slot_aid_q[wr_ptr_q]      <= obi_aid_i;
        slot_is_write_q[wr_ptr_q] <= eff_we;
        slot_is_dummy_q[wr_ptr_q] <= req_is_aborted;
        wr_ptr_q                  <= ~wr_ptr_q;

        if (!req_is_aborted) begin
          addr_q  <= req_axaddr;
          size_q  <= req_axsize;
          cache_q <= req_axcache;
          prot_q  <= req_axprot;
          lock_q  <= is_excl_req;
          if (eff_we) begin
            awvalid_q        <= 1'b1;
            wvalid_q         <= 1'b1;
            wdata_q          <= obi_wdata_i;
            wstrb_q          <= obi_be_i;
            inflight_write_q <= 1'b1;
          end else begin
            arvalid_q        <= 1'b1;
          end
        end
      end else if (b_fire) begin
        inflight_write_q <= 1'b0;
      end

      if (resp_fire) begin
        rd_ptr_q <= ~rd_ptr_q;
      end

      unique case ({accept_req, resp_fire})
        2'b10:   cnt_q <= cnt_q + 2'd1;
        2'b01:   cnt_q <= cnt_q - 2'd1;
        default: cnt_q <= cnt_q;
      endcase
    end
  end

  assign busy_o = head_valid || req_channels_busy;

  // ---------------------------------------------------------------------------
  // AXI4 Read Channels
  // ---------------------------------------------------------------------------
  assign m_axi_arid_o     = '0;
  assign m_axi_araddr_o   = addr_q;
  assign m_axi_arlen_o    = BURST64_MODE ? 8'd1 : 8'd0;
  assign m_axi_arsize_o   = size_q;
  assign m_axi_arburst_o  = 2'b01;
  always_comb begin
    m_axi_arlock_o    = '0;
    m_axi_arlock_o[0] = lock_q;
  end
  assign m_axi_arcache_o  = cache_q;
  assign m_axi_arprot_o   = prot_q;
  assign m_axi_arqos_o    = 4'h0;
  assign m_axi_arregion_o = 4'h0;
  assign m_axi_arvalid_o  = arvalid_q;

  assign m_axi_rready_o   = head_is_axi_read && ((BURST64_MODE && !r_beat1_q) || obi_rready_i);

  // ---------------------------------------------------------------------------
  // AXI4 Write Channels
  // ---------------------------------------------------------------------------
  generate
    if (READ_ONLY) begin : gen_read_only_tieoff
      assign m_axi_awid_o     = '0;
      assign m_axi_awaddr_o   = 32'h0;
      assign m_axi_awlen_o    = 8'd0;
      assign m_axi_awsize_o   = 3'b010;
      assign m_axi_awburst_o  = 2'b01;
      assign m_axi_awlock_o   = '0;
      assign m_axi_awcache_o  = 4'h0;
      assign m_axi_awprot_o   = 3'h0;
      assign m_axi_awqos_o    = 4'h0;
      assign m_axi_awregion_o = 4'h0;
      assign m_axi_awvalid_o  = 1'b0;

      assign m_axi_wdata_o    = 32'h0;
      assign m_axi_wstrb_o    = 4'h0;
      assign m_axi_wlast_o    = 1'b0;
      assign m_axi_wvalid_o   = 1'b0;

      assign m_axi_bready_o   = 1'b0;
    end else begin : gen_read_write
      assign m_axi_awid_o     = '0;
      assign m_axi_awaddr_o   = addr_q;
      assign m_axi_awlen_o    = 8'd0;
      assign m_axi_awsize_o   = size_q;
      assign m_axi_awburst_o  = 2'b01;
      always_comb begin
        m_axi_awlock_o    = '0;
        m_axi_awlock_o[0] = lock_q;
      end
      assign m_axi_awcache_o  = cache_q;
      assign m_axi_awprot_o   = prot_q;
      assign m_axi_awqos_o    = 4'h0;
      assign m_axi_awregion_o = 4'h0;
      assign m_axi_awvalid_o  = awvalid_q;

      assign m_axi_wdata_o    = wdata_q;
      assign m_axi_wstrb_o    = wstrb_q;
      assign m_axi_wlast_o    = 1'b1;
      assign m_axi_wvalid_o   = wvalid_q;

      assign m_axi_bready_o   = head_is_write && obi_rready_i;
    end
  endgenerate

  // ---------------------------------------------------------------------------
  // OBI Response Channel
  // ---------------------------------------------------------------------------
  assign obi_rvalid_o = head_is_dummy ||
                        ((!READ_ONLY) && head_is_write && m_axi_bvalid_i) ||
                        (head_is_axi_read && r_final_beat && m_axi_rvalid_i);

  generate
    if (BURST64_MODE) begin : gen_rdata_64
      assign obi_rdata_o = head_is_dummy
                             ? {RV_NOP, RV_NOP}
                             : {m_axi_rdata_i, (r_beat1_q ? rdata_lo_q : m_axi_rdata_i)};
    end else begin : gen_rdata_32
      assign obi_rdata_o = head_is_dummy ? RV_NOP : m_axi_rdata_i;
    end
  endgenerate

  assign obi_rid_o    = head_valid ? slot_aid_q[rd_ptr_q] : '0;
  assign obi_err_o    = head_is_dummy ? 1'b0 :
                        (head_is_write ? m_axi_bresp_i[1] :
                                         (m_axi_rresp_i[1] || (BURST64_MODE && r_beat1_q && r_err_lo_q)));
  assign obi_exokay_o = head_is_dummy ? 1'b0 :
                        (head_is_write ? (m_axi_bresp_i == 2'b01) : (m_axi_rresp_i == 2'b01));

  wire _unused_axi = &{1'b0, m_axi_bid_i, m_axi_rid_i, m_axi_rlast_i,
                       obi_prot_i[1], obi_atop_i[2:0], obi_flush_inflight_i};

endmodule : cv32a65x_obi_to_axi4
