// SystemVerilog Subsystem for OpenHW CVA6 (cv32a65x profile) on PolarFire / PolarFire SoC
//
// Integrates:
// 1. CVA6 CPU core (cv32a65x profile, MEM_OBI) + selectable CV-X-IF example coprocessor
// 2. Selectable internal RISC-V v0.13.2 JTAG DTM + Execution-Based Debug Module
//    (INTERNAL_JTAG_DM = 1 decodes DM_REGION_START..DM_REGION_END at 0xF000_0000 with
//     HaltAddress = 0x800 and ExceptionAddress = 0x810; INTERNAL_JTAG_DM = 0 exposes raw debug_req_i)
// 3. Selectable internal 64-bit RISC-V CLINT timer & MSIP at 0x0200_0000..0x0200_FFFF
//    (INTERNAL_CLINT = 1 drives ipi_i and time_irq_i)
// 4. Protocol-safe OBI-to-AXI4 Instruction Master bridge (M_AXI_INSTR, handling obi_fetch_flush)
//    and Store-Priority Arbitrated OBI-to-AXI4 Data Master bridge (M_AXI_DATA, enforcing
//    store-before-load hazard ordering and preserving load transaction IDs).

module cv32a65x_pf_subsys
  import cv32a65x_pf_types_pkg::*;
#(
  parameter bit          CVXIF_COPRO_EN     = 1'b1,
  parameter bit          INTERNAL_JTAG_DM   = 1'b1,
  parameter logic [31:0] JTAG_IDCODE        = 32'h10E3_1913,
  parameter logic [31:0] DM_REGION_START    = 32'hF000_0000,
  parameter logic [31:0] DM_REGION_END      = 32'hF000_3FFF,
  parameter bit          INTERNAL_CLINT     = 1'b1,
  parameter logic [31:0] CLINT_REGION_START = 32'h0200_0000,
  parameter logic [31:0] CLINT_REGION_END   = 32'h0200_FFFF,
  parameter logic [31:0] CLINT_PRESCALER    = 32'd100,
  parameter int unsigned AXI_ID_WIDTH       = 1,
  parameter int unsigned AXI_LOCK_WIDTH     = 1
) (
  // Clock and reset
  input  logic                      clk_i,
  input  logic                      rst_ni,

  // Static configuration
  input  logic [31:0]               boot_addr_i,
  input  logic [31:0]               hart_id_i,

  // Instruction AXI4 Master Interface (M_AXI_INSTR)
  output logic [AXI_ID_WIDTH-1:0]   m_axi_instr_awid_o,
  output logic [31:0]               m_axi_instr_awaddr_o,
  output logic [ 7:0]               m_axi_instr_awlen_o,
  output logic [ 2:0]               m_axi_instr_awsize_o,
  output logic [ 1:0]               m_axi_instr_awburst_o,
  output logic [AXI_LOCK_WIDTH-1:0] m_axi_instr_awlock_o,
  output logic [ 3:0]               m_axi_instr_awcache_o,
  output logic [ 2:0]               m_axi_instr_awprot_o,
  output logic [ 3:0]               m_axi_instr_awqos_o,
  output logic [ 3:0]               m_axi_instr_awregion_o,
  output logic                      m_axi_instr_awvalid_o,
  input  logic                      m_axi_instr_awready_i,

  output logic [31:0]               m_axi_instr_wdata_o,
  output logic [ 3:0]               m_axi_instr_wstrb_o,
  output logic                      m_axi_instr_wlast_o,
  output logic                      m_axi_instr_wvalid_o,
  input  logic                      m_axi_instr_wready_i,

  input  logic [AXI_ID_WIDTH-1:0]   m_axi_instr_bid_i,
  input  logic [ 1:0]               m_axi_instr_bresp_i,
  input  logic                      m_axi_instr_bvalid_i,
  output logic                      m_axi_instr_bready_o,

  output logic [AXI_ID_WIDTH-1:0]   m_axi_instr_arid_o,
  output logic [31:0]               m_axi_instr_araddr_o,
  output logic [ 7:0]               m_axi_instr_arlen_o,
  output logic [ 2:0]               m_axi_instr_arsize_o,
  output logic [ 1:0]               m_axi_instr_arburst_o,
  output logic [AXI_LOCK_WIDTH-1:0] m_axi_instr_arlock_o,
  output logic [ 3:0]               m_axi_instr_arcache_o,
  output logic [ 2:0]               m_axi_instr_arprot_o,
  output logic [ 3:0]               m_axi_instr_arqos_o,
  output logic [ 3:0]               m_axi_instr_arregion_o,
  output logic                      m_axi_instr_arvalid_o,
  input  logic                      m_axi_instr_arready_i,

  input  logic [AXI_ID_WIDTH-1:0]   m_axi_instr_rid_i,
  input  logic [31:0]               m_axi_instr_rdata_i,
  input  logic [ 1:0]               m_axi_instr_rresp_i,
  input  logic                      m_axi_instr_rlast_i,
  input  logic                      m_axi_instr_rvalid_i,
  output logic                      m_axi_instr_rready_o,

  // Data AXI4 Master Interface (M_AXI_DATA)
  output logic [AXI_ID_WIDTH-1:0]   m_axi_data_awid_o,
  output logic [31:0]               m_axi_data_awaddr_o,
  output logic [ 7:0]               m_axi_data_awlen_o,
  output logic [ 2:0]               m_axi_data_awsize_o,
  output logic [ 1:0]               m_axi_data_awburst_o,
  output logic [AXI_LOCK_WIDTH-1:0] m_axi_data_awlock_o,
  output logic [ 3:0]               m_axi_data_awcache_o,
  output logic [ 2:0]               m_axi_data_awprot_o,
  output logic [ 3:0]               m_axi_data_awqos_o,
  output logic [ 3:0]               m_axi_data_awregion_o,
  output logic                      m_axi_data_awvalid_o,
  input  logic                      m_axi_data_awready_i,

  output logic [31:0]               m_axi_data_wdata_o,
  output logic [ 3:0]               m_axi_data_wstrb_o,
  output logic                      m_axi_data_wlast_o,
  output logic                      m_axi_data_wvalid_o,
  input  logic                      m_axi_data_wready_i,

  input  logic [AXI_ID_WIDTH-1:0]   m_axi_data_bid_i,
  input  logic [ 1:0]               m_axi_data_bresp_i,
  input  logic                      m_axi_data_bvalid_i,
  output logic                      m_axi_data_bready_o,

  output logic [AXI_ID_WIDTH-1:0]   m_axi_data_arid_o,
  output logic [31:0]               m_axi_data_araddr_o,
  output logic [ 7:0]               m_axi_data_arlen_o,
  output logic [ 2:0]               m_axi_data_arsize_o,
  output logic [ 1:0]               m_axi_data_arburst_o,
  output logic [AXI_LOCK_WIDTH-1:0] m_axi_data_arlock_o,
  output logic [ 3:0]               m_axi_data_arcache_o,
  output logic [ 2:0]               m_axi_data_arprot_o,
  output logic [ 3:0]               m_axi_data_arqos_o,
  output logic [ 3:0]               m_axi_data_arregion_o,
  output logic                      m_axi_data_arvalid_o,
  input  logic                      m_axi_data_arready_i,

  input  logic [AXI_ID_WIDTH-1:0]   m_axi_data_rid_i,
  input  logic [31:0]               m_axi_data_rdata_i,
  input  logic [ 1:0]               m_axi_data_rresp_i,
  input  logic                      m_axi_data_rlast_i,
  input  logic                      m_axi_data_rvalid_i,
  output logic                      m_axi_data_rready_o,

  // Interrupts & CLINT Timebase
  input  logic [ 1:0]               irq_i,
  input  logic                      ipi_i,
  input  logic                      time_irq_i,
  output logic [63:0]               mtime_o,

  // Raw Hart Debug & Status Interface
  input  logic                      debug_req_i,
  output logic                      debug_havereset_o,
  output logic                      debug_running_o,
  output logic                      debug_halted_o,

  // JTAG Target Interface (connects to CoreJTAGDebug TGT_* or external JTAG header)
  input  logic                      jtag_tck_i,
  input  logic                      jtag_tms_i,
  input  logic                      jtag_tdi_i,
  output logic                      jtag_tdo_o,
  output logic                      jtag_tdo_oe_o,
  input  logic                      jtag_trstn_i,
  output logic                      ndmreset_o
);

  logic [319:0]      cvxif_req_pad;
  logic [191:0]      cvxif_resp_pad;
  cvxif_req_t        cvxif_req;
  cvxif_resp_t       cvxif_resp;

  // ---------------------------------------------------------------------------
  // Unpacked Core OBI Signals (Fetch, Store, Load)
  // ---------------------------------------------------------------------------
  logic        core_fetch_req;
  logic        core_fetch_gnt;
  logic [31:0] core_fetch_addr;
  logic        core_fetch_aid;
  logic [ 1:0] core_fetch_memtype;
  logic [ 2:0] core_fetch_prot;
  logic        core_fetch_rready;
  logic        core_fetch_flush_inflight;
  logic        core_fetch_flush_presented;
  logic        core_fetch_rvalid;
  logic [63:0] core_fetch_rdata;
  logic        core_fetch_rid;
  logic        core_fetch_err;

  logic        core_store_req;
  logic        core_store_gnt;
  logic [31:0] core_store_addr;
  logic [ 3:0] core_store_be;
  logic [31:0] core_store_wdata;
  logic        core_store_aid;
  logic [ 1:0] core_store_memtype;
  logic [ 2:0] core_store_prot;
  logic        core_store_rready;
  logic        core_store_rvalid;
  logic        core_store_rid;
  logic        core_store_err;

  logic        core_load_req;
  logic        core_load_gnt;
  logic [31:0] core_load_addr;
  logic [ 3:0] core_load_be;
  logic        core_load_aid;
  logic [ 1:0] core_load_memtype;
  logic [ 2:0] core_load_prot;
  logic        core_load_rready;
  logic        core_load_rvalid;
  logic [31:0] core_load_rdata;
  logic        core_load_rid;
  logic        core_load_err;

  assign cvxif_req      = cvxif_req_t'(cvxif_req_pad[CVXIF_REQ_BITS-1:0]);
  assign cvxif_resp_pad = 192'(cvxif_resp);
  wire _unused_req_pad  = &{1'b0, cvxif_req_pad[319:CVXIF_REQ_BITS]};

  // ---------------------------------------------------------------------------
  // Hart & Coprocessor Reset Sequencing on ndmreset
  // ---------------------------------------------------------------------------
  logic       axi_instr_busy;
  logic       axi_data_busy;
  logic       dm_instr_rvalid;
  logic       dm_data_rvalid;
  logic       clint_data_rvalid;
  logic       store_pending_q;
  logic [1:0] load_cnt_q;
  logic       sba_pending_q;

  logic instr_plane_busy;
  logic data_plane_busy;
  logic ndm_core_rst_nq;
  logic core_rst_ni;

  assign instr_plane_busy = axi_instr_busy || dm_instr_rvalid;
  assign data_plane_busy  = axi_data_busy || dm_data_rvalid || clint_data_rvalid ||
                            store_pending_q || (load_cnt_q != 2'd0) || sba_pending_q;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      ndm_core_rst_nq <= 1'b1;
    end else if (ndmreset_o) begin
      if (!instr_plane_busy && !data_plane_busy) begin
        ndm_core_rst_nq <= 1'b0;
      end
    end else begin
      ndm_core_rst_nq <= 1'b1;
    end
  end

  assign core_rst_ni = rst_ni && ndm_core_rst_nq;

  // ---------------------------------------------------------------------------
  // Optional Internal JTAG DTM + Execution-Based Debug Module
  // ---------------------------------------------------------------------------
  logic        int_dm_debug_req;
  logic        dm_instr_req, dm_instr_gnt;
  logic [63:0] dm_instr_rdata;

  logic        dm_data_req, dm_data_gnt;
  logic [31:0] dm_data_rdata;

  logic        sba_req, sba_gnt, sba_we, sba_rvalid, sba_err;
  logic [31:0] sba_addr, sba_wdata, sba_rdata;
  logic [ 3:0] sba_be;

  logic [31:0] arb_data_addr;
  logic        arb_data_we;
  logic [ 3:0] arb_data_be;
  logic [31:0] arb_data_wdata;

  generate
    if (INTERNAL_JTAG_DM && CVA6Cfg.DebugEn) begin : gen_internal_jtag_dm
      logic        dmi_req_valid;
      logic [ 6:0] dmi_req_addr;
      logic [31:0] dmi_req_data;
      logic [ 1:0] dmi_req_op;
      logic [31:0] dmi_resp_data;
      logic [ 1:0] dmi_resp_stat;

      cv32a65x_jtag_dtm #(
        .IDCODE_VALUE ( JTAG_IDCODE )
      ) u_jtag_dtm (
        .jtag_tck_i      ( jtag_tck_i    ),
        .jtag_tms_i      ( jtag_tms_i    ),
        .jtag_tdi_i      ( jtag_tdi_i    ),
        .jtag_tdo_o      ( jtag_tdo_o    ),
        .jtag_tdo_oe_o   ( jtag_tdo_oe_o ),
        .jtag_trstn_i    ( jtag_trstn_i  ),

        .clk_i           ( clk_i         ),
        .rst_ni          ( rst_ni        ),
        .dmi_req_valid_o ( dmi_req_valid ),
        .dmi_req_addr_o  ( dmi_req_addr  ),
        .dmi_req_data_o  ( dmi_req_data  ),
        .dmi_req_op_o    ( dmi_req_op    ),
        .dmi_resp_data_i ( dmi_resp_data ),
        .dmi_resp_stat_i ( dmi_resp_stat )
      );

      cv32a65x_debug_module #(
        .DM_REGION_START ( DM_REGION_START ),
        .DM_REGION_END   ( DM_REGION_END   )
      ) u_debug_module (
        .clk_i             ( clk_i             ),
        .rst_ni            ( rst_ni            ),
        .hart_rst_ni       ( core_rst_ni       ),

        .dmi_req_valid_i   ( dmi_req_valid     ),
        .dmi_req_addr_i    ( dmi_req_addr      ),
        .dmi_req_data_i    ( dmi_req_data      ),
        .dmi_req_op_i      ( dmi_req_op        ),
        .dmi_resp_data_o   ( dmi_resp_data     ),
        .dmi_resp_stat_o   ( dmi_resp_stat     ),

        .debug_req_o       ( int_dm_debug_req  ),
        .debug_havereset_o ( debug_havereset_o ),
        .debug_running_o   ( debug_running_o   ),
        .debug_halted_o    ( debug_halted_o    ),
        .ndmreset_o        ( ndmreset_o        ),

        .dm_instr_req_i    ( dm_instr_req      ),
        .dm_instr_gnt_o    ( dm_instr_gnt      ),
        .dm_instr_addr_i   ( core_fetch_addr   ),
        .dm_instr_rvalid_o ( dm_instr_rvalid   ),
        .dm_instr_rdata_o  ( dm_instr_rdata    ),

        .dm_data_req_i     ( dm_data_req       ),
        .dm_data_gnt_o     ( dm_data_gnt       ),
        .dm_data_addr_i    ( arb_data_addr     ),
        .dm_data_we_i      ( arb_data_we       ),
        .dm_data_be_i      ( arb_data_be       ),
        .dm_data_wdata_i   ( arb_data_wdata    ),
        .dm_data_rvalid_o  ( dm_data_rvalid    ),
        .dm_data_rdata_o   ( dm_data_rdata     ),

        .sba_req_o         ( sba_req           ),
        .sba_gnt_i         ( sba_gnt           ),
        .sba_addr_o        ( sba_addr          ),
        .sba_we_o          ( sba_we            ),
        .sba_be_o          ( sba_be            ),
        .sba_wdata_o       ( sba_wdata         ),
        .sba_rvalid_i      ( sba_rvalid        ),
        .sba_rdata_i       ( sba_rdata         ),
        .sba_err_i         ( sba_err           )
      );
    end else begin : gen_external_raw_dm
      assign int_dm_debug_req  = 1'b0;
      assign debug_havereset_o = 1'b0;
      assign debug_running_o   = core_rst_ni;
      assign debug_halted_o    = 1'b0;
      assign jtag_tdo_o        = 1'b0;
      assign jtag_tdo_oe_o     = 1'b0;
      assign ndmreset_o        = 1'b0;
      assign dm_instr_gnt      = 1'b0;
      assign dm_instr_rvalid   = 1'b0;
      assign dm_instr_rdata    = 64'h0;
      assign dm_data_gnt       = 1'b0;
      assign dm_data_rvalid    = 1'b0;
      assign dm_data_rdata     = 32'h0;
      assign sba_req           = 1'b0;
      assign sba_addr          = 32'h0;
      assign sba_we            = 1'b0;
      assign sba_be            = 4'h0;
      assign sba_wdata         = 32'h0;
      wire _unused_jtag = &{1'b0, jtag_tck_i, jtag_tms_i, jtag_tdi_i, jtag_trstn_i};
    end
  endgenerate

  logic eff_debug_req;
  assign eff_debug_req = (INTERNAL_JTAG_DM && CVA6Cfg.DebugEn) ? (int_dm_debug_req | debug_req_i) : debug_req_i;

  // ---------------------------------------------------------------------------
  // Optional Internal 64-bit RISC-V CLINT (0x0200_0000..0x0200_FFFF)
  // ---------------------------------------------------------------------------
  logic        clint_data_req, clint_data_gnt;
  logic [31:0] clint_data_rdata;
  logic        clint_msip, clint_mtip;
  logic [63:0] clint_mtime;

  generate
    if (INTERNAL_CLINT) begin : gen_internal_clint
      cv32a65x_clint #(
        .RESET_PRESCALER ( CLINT_PRESCALER )
      ) u_clint (
        .clk_i          ( clk_i             ),
        .rst_ni         ( core_rst_ni       ),
        .stop_time_i    ( 1'b0              ),

        .clint_req_i    ( clint_data_req    ),
        .clint_gnt_o    ( clint_data_gnt    ),
        .clint_addr_i   ( arb_data_addr     ),
        .clint_we_i     ( arb_data_we       ),
        .clint_be_i     ( arb_data_be       ),
        .clint_wdata_i  ( arb_data_wdata    ),
        .clint_rvalid_o ( clint_data_rvalid ),
        .clint_rdata_o  ( clint_data_rdata  ),

        .msip_o         ( clint_msip        ),
        .mtip_o         ( clint_mtip        ),
        .mtime_o        ( clint_mtime       )
      );
    end else begin : gen_no_internal_clint
      assign clint_data_gnt    = 1'b0;
      assign clint_data_rvalid = 1'b0;
      assign clint_data_rdata  = 32'h0;
      assign clint_msip        = 1'b0;
      assign clint_mtip        = 1'b0;
      assign clint_mtime       = 64'h0;
    end
  endgenerate

  logic eff_ipi;
  logic eff_time_irq;
  assign eff_ipi      = INTERNAL_CLINT ? (clint_msip | ipi_i)      : ipi_i;
  assign eff_time_irq = INTERNAL_CLINT ? (clint_mtip | time_irq_i) : time_irq_i;
  assign mtime_o      = clint_mtime;

  // ---------------------------------------------------------------------------
  // Instruction Fetch Demux (DM_REGION vs M_AXI_INSTR)
  // ---------------------------------------------------------------------------
  logic        axi_instr_req, axi_instr_gnt, axi_instr_rvalid, axi_instr_rid, axi_instr_err;
  logic [63:0] axi_instr_rdata;
  logic        sel_dm_instr;
  logic        dm_instr_aid_q;

  assign sel_dm_instr      = (INTERNAL_JTAG_DM && CVA6Cfg.DebugEn) &&
                             (core_fetch_addr >= DM_REGION_START) && (core_fetch_addr <= DM_REGION_END);

  assign dm_instr_req      = core_fetch_req &&  sel_dm_instr && !axi_instr_busy && !ndmreset_o;
  assign axi_instr_req     = core_fetch_req && !sel_dm_instr && !dm_instr_rvalid && !ndmreset_o;
  assign core_fetch_gnt    = !ndmreset_o && (sel_dm_instr ? (dm_instr_gnt && !axi_instr_busy)
                                                          : (axi_instr_gnt && !dm_instr_rvalid));

  always_ff @(posedge clk_i or negedge core_rst_ni) begin
    if (!core_rst_ni) begin
      dm_instr_aid_q <= 1'b0;
    end else if (dm_instr_req && dm_instr_gnt) begin
      dm_instr_aid_q <= core_fetch_aid;
    end
  end

  assign core_fetch_rvalid = dm_instr_rvalid | axi_instr_rvalid;
  assign core_fetch_rdata  = dm_instr_rvalid ? dm_instr_rdata : axi_instr_rdata;
  assign core_fetch_rid    = dm_instr_rvalid ? dm_instr_aid_q : axi_instr_rid;
  assign core_fetch_err    = dm_instr_rvalid ? 1'b0           : axi_instr_err;

  // ---------------------------------------------------------------------------
  // Store-Priority Arbitrated Data Plane & In-Order Demux (DM / CLINT / M_AXI_DATA)
  // Priority: 1. CPU Store -> 2. CPU Load -> 3. Debug SBA (zero-halt system bus access)
  // ---------------------------------------------------------------------------
  logic        arb_sel_store;
  logic        arb_sel_sba;
  logic        arb_can_issue;
  logic        arb_data_req;
  logic        arb_data_gnt;
  logic        arb_data_aid;
  logic [ 1:0] arb_data_memtype;
  logic [ 2:0] arb_data_prot;
  logic        arb_data_rready;
  logic        arb_data_rvalid;
  logic [31:0] arb_data_rdata;
  logic        arb_data_rid;
  logic        arb_data_err;

  logic        axi_data_req, axi_data_gnt, axi_data_rvalid, axi_data_rid, axi_data_err;
  logic        unused_axi_data_exokay;
  logic [31:0] axi_data_rdata;

  logic        sel_dm_data;
  logic        sel_clint_data;
  logic        int_data_aid_q;

  // Store wins priority over load by default and Debug SBA takes idle data cycles;
  // a 16-cycle anti-starvation timer bounds SBA wait latency (< 60 cycles) when
  // back-to-back store/load buffers saturate the Data-OBI bus continuously.
  logic [3:0]  sba_wait_q;
  logic        sba_starved;
  logic        sba_hold_cpu;

  assign sba_starved      = (sba_wait_q == 4'd15);
  assign sba_hold_cpu     = sba_req && sba_starved && !sba_pending_q && !ndmreset_o;
  assign arb_sel_sba      = sba_req && !sba_pending_q && !ndmreset_o &&
                            !store_pending_q && (load_cnt_q == 2'd0) &&
                            (sba_starved || (!core_store_req && !core_load_req));
  assign arb_sel_store    = core_store_req && !sba_hold_cpu;
  assign arb_can_issue    = !ndmreset_o && !store_pending_q && !sba_pending_q &&
                            (arb_sel_sba   ? (load_cnt_q == 2'd0) :
                             sba_hold_cpu  ? 1'b0                 :
                             arb_sel_store ? (load_cnt_q == 2'd0) : (load_cnt_q < 2'd2));

  assign arb_data_req     = (arb_sel_sba || (!sba_hold_cpu && (core_store_req || core_load_req))) && arb_can_issue;
  assign arb_data_we      = arb_sel_store ? 1'b1             : (arb_sel_sba ? sba_we    : 1'b0);
  assign arb_data_addr    = arb_sel_store ? core_store_addr  : (arb_sel_sba ? sba_addr  : core_load_addr);
  assign arb_data_be      = arb_sel_store ? core_store_be    : (arb_sel_sba ? sba_be    : core_load_be);
  assign arb_data_wdata   = arb_sel_store ? core_store_wdata : (arb_sel_sba ? sba_wdata : 32'h0);
  assign arb_data_aid     = arb_sel_store ? core_store_aid   : (arb_sel_sba ? 1'b0      : core_load_aid);
  assign arb_data_memtype = arb_sel_store ? core_store_memtype : (arb_sel_sba ? 2'b00   : core_load_memtype);
  assign arb_data_prot    = arb_sel_store ? core_store_prot    : (arb_sel_sba ? 3'b111  : core_load_prot);
  assign arb_data_rready  = sba_pending_q ? 1'b1 : (store_pending_q ? core_store_rready : core_load_rready);

  assign sel_dm_data      = (INTERNAL_JTAG_DM && CVA6Cfg.DebugEn) && !arb_sel_sba &&
                            (arb_data_addr >= DM_REGION_START) && (arb_data_addr <= DM_REGION_END);
  assign sel_clint_data   = INTERNAL_CLINT && !sel_dm_data &&
                            (arb_data_addr >= CLINT_REGION_START) && (arb_data_addr <= CLINT_REGION_END);

  assign dm_data_req      = arb_data_req &&  sel_dm_data    && !axi_data_busy  && !clint_data_rvalid;
  assign clint_data_req   = arb_data_req &&  sel_clint_data && !axi_data_busy  && !dm_data_rvalid;
  assign axi_data_req     = arb_data_req && !sel_dm_data    && !sel_clint_data && !dm_data_rvalid && !clint_data_rvalid;

  assign arb_data_gnt     = arb_can_issue && (
                            sel_dm_data    ? (dm_data_gnt    && !axi_data_busy && !clint_data_rvalid) :
                            sel_clint_data ? (clint_data_gnt && !axi_data_busy && !dm_data_rvalid)    :
                                             (axi_data_gnt   && !dm_data_rvalid && !clint_data_rvalid));

  assign core_store_gnt   =  arb_sel_store && !arb_sel_sba && core_store_req && arb_data_gnt;
  assign core_load_gnt    = !arb_sel_store && !arb_sel_sba && core_load_req  && arb_data_gnt;
  assign sba_gnt          =  arb_sel_sba   && arb_data_gnt;

  assign arb_data_rvalid  = dm_data_rvalid | clint_data_rvalid | axi_data_rvalid;
  assign arb_data_rdata   = dm_data_rvalid    ? dm_data_rdata    :
                            clint_data_rvalid ? clint_data_rdata : axi_data_rdata;
  assign arb_data_rid     = (dm_data_rvalid || clint_data_rvalid) ? int_data_aid_q : axi_data_rid;
  assign arb_data_err     = (dm_data_rvalid || clint_data_rvalid) ? 1'b0           : axi_data_err;

  assign core_store_rvalid = !sba_pending_q &&  store_pending_q && arb_data_rvalid;
  assign core_store_rid    = arb_data_rid;
  assign core_store_err    = arb_data_err;

  assign core_load_rvalid  = !sba_pending_q && !store_pending_q && arb_data_rvalid;
  assign core_load_rdata   = arb_data_rdata;
  assign core_load_rid     = arb_data_rid;
  assign core_load_err     = arb_data_err;

  assign sba_rvalid        =  sba_pending_q && arb_data_rvalid;
  assign sba_rdata         = arb_data_rdata;
  assign sba_err           = arb_data_err;

  logic store_accept, store_retire;
  logic load_accept,  load_retire;
  logic sba_accept;

  assign store_accept = core_store_req && core_store_gnt;
  assign store_retire = core_store_rvalid && core_store_rready;
  assign load_accept  = core_load_req && core_load_gnt;
  assign load_retire  = core_load_rvalid && core_load_rready;
  assign sba_accept   = sba_req && sba_gnt;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      sba_pending_q <= 1'b0;
      sba_wait_q    <= 4'd0;
    end else begin
      if (sba_accept) begin
        sba_pending_q <= 1'b1;
      end else if (sba_rvalid) begin
        sba_pending_q <= 1'b0;
      end

      if (!sba_req || sba_accept || sba_pending_q || ndmreset_o) begin
        sba_wait_q <= 4'd0;
      end else if (sba_wait_q != 4'd15) begin
        sba_wait_q <= sba_wait_q + 4'd1;
      end
    end
  end

  always_ff @(posedge clk_i or negedge core_rst_ni) begin
    if (!core_rst_ni) begin
      store_pending_q <= 1'b0;
      load_cnt_q      <= 2'd0;
      int_data_aid_q  <= 1'b0;
    end else begin
      if ((dm_data_req && dm_data_gnt) || (clint_data_req && clint_data_gnt)) begin
        int_data_aid_q <= arb_data_aid;
      end

      if (store_accept) begin
        store_pending_q <= 1'b1;
      end else if (store_retire) begin
        store_pending_q <= 1'b0;
      end

      unique case ({load_accept, load_retire})
        2'b10:   load_cnt_q <= load_cnt_q + 2'd1;
        2'b01:   load_cnt_q <= load_cnt_q - 2'd1;
        default: load_cnt_q <= load_cnt_q;
      endcase
    end
  end

  // ---------------------------------------------------------------------------
  // Instruction & Data OBI-to-AXI4 Master Bridges
  // ---------------------------------------------------------------------------
  logic unused_instr_exokay;

  cv32a65x_obi_to_axi4 #(
    .AXI_ID_WIDTH   ( AXI_ID_WIDTH   ),
    .AXI_LOCK_WIDTH ( AXI_LOCK_WIDTH ),
    .OBI_ID_WIDTH   ( 1              ),
    .OBI_DATA_WIDTH ( 64             ),
    .READ_ONLY      ( 1'b1           )
  ) u_instr_obi_to_axi4 (
    .clk_i                 ( clk_i                      ),
    .rst_ni                ( rst_ni                     ),

    .obi_req_i             ( axi_instr_req              ),
    .obi_gnt_o             ( axi_instr_gnt              ),
    .obi_addr_i            ( core_fetch_addr            ),
    .obi_we_i              ( 1'b0                       ),
    .obi_be_i              ( 4'b1111                    ),
    .obi_wdata_i           ( 32'h0                      ),
    .obi_aid_i             ( core_fetch_aid             ),
    .obi_memtype_i         ( core_fetch_memtype         ),
    .obi_prot_i            ( core_fetch_prot            ),
    .obi_atop_i            ( 6'h0                       ),
    .obi_flush_inflight_i  ( core_fetch_flush_inflight  ),
    .obi_flush_presented_i ( core_fetch_flush_presented ),
    .obi_rready_i          ( core_fetch_rready          ),
    .obi_rvalid_o          ( axi_instr_rvalid           ),
    .obi_rdata_o           ( axi_instr_rdata            ),
    .obi_rid_o             ( axi_instr_rid              ),
    .obi_err_o             ( axi_instr_err              ),
    .obi_exokay_o          ( unused_instr_exokay        ),
    .busy_o                ( axi_instr_busy             ),

    .m_axi_awid_o          ( m_axi_instr_awid_o         ),
    .m_axi_awaddr_o        ( m_axi_instr_awaddr_o       ),
    .m_axi_awlen_o         ( m_axi_instr_awlen_o        ),
    .m_axi_awsize_o        ( m_axi_instr_awsize_o       ),
    .m_axi_awburst_o       ( m_axi_instr_awburst_o      ),
    .m_axi_awlock_o        ( m_axi_instr_awlock_o       ),
    .m_axi_awcache_o       ( m_axi_instr_awcache_o      ),
    .m_axi_awprot_o        ( m_axi_instr_awprot_o       ),
    .m_axi_awqos_o         ( m_axi_instr_awqos_o        ),
    .m_axi_awregion_o      ( m_axi_instr_awregion_o     ),
    .m_axi_awvalid_o       ( m_axi_instr_awvalid_o      ),
    .m_axi_awready_i       ( m_axi_instr_awready_i      ),

    .m_axi_wdata_o         ( m_axi_instr_wdata_o        ),
    .m_axi_wstrb_o         ( m_axi_instr_wstrb_o        ),
    .m_axi_wlast_o         ( m_axi_instr_wlast_o        ),
    .m_axi_wvalid_o        ( m_axi_instr_wvalid_o       ),
    .m_axi_wready_i        ( m_axi_instr_wready_i       ),

    .m_axi_bid_i           ( m_axi_instr_bid_i          ),
    .m_axi_bresp_i         ( m_axi_instr_bresp_i        ),
    .m_axi_bvalid_i        ( m_axi_instr_bvalid_i       ),
    .m_axi_bready_o        ( m_axi_instr_bready_o       ),

    .m_axi_arid_o          ( m_axi_instr_arid_o         ),
    .m_axi_araddr_o        ( m_axi_instr_araddr_o       ),
    .m_axi_arlen_o         ( m_axi_instr_arlen_o        ),
    .m_axi_arsize_o        ( m_axi_instr_arsize_o       ),
    .m_axi_arburst_o       ( m_axi_instr_arburst_o      ),
    .m_axi_arlock_o        ( m_axi_instr_arlock_o       ),
    .m_axi_arcache_o       ( m_axi_instr_arcache_o      ),
    .m_axi_arprot_o        ( m_axi_instr_arprot_o       ),
    .m_axi_arqos_o         ( m_axi_instr_arqos_o        ),
    .m_axi_arregion_o      ( m_axi_instr_arregion_o     ),
    .m_axi_arvalid_o       ( m_axi_instr_arvalid_o      ),
    .m_axi_arready_i       ( m_axi_instr_arready_i      ),

    .m_axi_rid_i           ( m_axi_instr_rid_i          ),
    .m_axi_rdata_i         ( m_axi_instr_rdata_i        ),
    .m_axi_rresp_i         ( m_axi_instr_rresp_i        ),
    .m_axi_rlast_i         ( m_axi_instr_rlast_i        ),
    .m_axi_rvalid_i        ( m_axi_instr_rvalid_i       ),
    .m_axi_rready_o        ( m_axi_instr_rready_o       )
  );

  cv32a65x_obi_to_axi4 #(
    .AXI_ID_WIDTH   ( AXI_ID_WIDTH   ),
    .AXI_LOCK_WIDTH ( AXI_LOCK_WIDTH ),
    .OBI_ID_WIDTH   ( 1              ),
    .OBI_DATA_WIDTH ( 32             ),
    .READ_ONLY      ( 1'b0           )
  ) u_data_obi_to_axi4 (
    .clk_i                 ( clk_i                  ),
    .rst_ni                ( rst_ni                 ),

    .obi_req_i             ( axi_data_req           ),
    .obi_gnt_o             ( axi_data_gnt           ),
    .obi_addr_i            ( arb_data_addr          ),
    .obi_we_i              ( arb_data_we            ),
    .obi_be_i              ( arb_data_be            ),
    .obi_wdata_i           ( arb_data_wdata         ),
    .obi_aid_i             ( arb_data_aid           ),
    .obi_memtype_i         ( arb_data_memtype       ),
    .obi_prot_i            ( arb_data_prot          ),
    .obi_atop_i            ( 6'h0                   ),
    .obi_flush_inflight_i  ( 1'b0                   ),
    .obi_flush_presented_i ( 1'b0                   ),
    .obi_rready_i          ( arb_data_rready        ),
    .obi_rvalid_o          ( axi_data_rvalid        ),
    .obi_rdata_o           ( axi_data_rdata         ),
    .obi_rid_o             ( axi_data_rid           ),
    .obi_err_o             ( axi_data_err           ),
    .obi_exokay_o          ( unused_axi_data_exokay ),
    .busy_o                ( axi_data_busy          ),

    .m_axi_awid_o          ( m_axi_data_awid_o      ),
    .m_axi_awaddr_o        ( m_axi_data_awaddr_o    ),
    .m_axi_awlen_o         ( m_axi_data_awlen_o     ),
    .m_axi_awsize_o        ( m_axi_data_awsize_o    ),
    .m_axi_awburst_o       ( m_axi_data_awburst_o   ),
    .m_axi_awlock_o        ( m_axi_data_awlock_o    ),
    .m_axi_awcache_o       ( m_axi_data_awcache_o   ),
    .m_axi_awprot_o        ( m_axi_data_awprot_o    ),
    .m_axi_awqos_o         ( m_axi_data_awqos_o     ),
    .m_axi_awregion_o      ( m_axi_data_awregion_o  ),
    .m_axi_awvalid_o       ( m_axi_data_awvalid_o   ),
    .m_axi_awready_i       ( m_axi_data_awready_i   ),

    .m_axi_wdata_o         ( m_axi_data_wdata_o     ),
    .m_axi_wstrb_o         ( m_axi_data_wstrb_o     ),
    .m_axi_wlast_o         ( m_axi_data_wlast_o     ),
    .m_axi_wvalid_o        ( m_axi_data_wvalid_o    ),
    .m_axi_wready_i        ( m_axi_data_wready_i    ),

    .m_axi_bid_i           ( m_axi_data_bid_i       ),
    .m_axi_bresp_i         ( m_axi_data_bresp_i     ),
    .m_axi_bvalid_i        ( m_axi_data_bvalid_i    ),
    .m_axi_bready_o        ( m_axi_data_bready_o    ),

    .m_axi_arid_o          ( m_axi_data_arid_o      ),
    .m_axi_araddr_o        ( m_axi_data_araddr_o    ),
    .m_axi_arlen_o         ( m_axi_data_arlen_o     ),
    .m_axi_arsize_o        ( m_axi_data_arsize_o    ),
    .m_axi_arburst_o       ( m_axi_data_arburst_o   ),
    .m_axi_arlock_o        ( m_axi_data_arlock_o    ),
    .m_axi_arcache_o       ( m_axi_data_arcache_o   ),
    .m_axi_arprot_o        ( m_axi_data_arprot_o    ),
    .m_axi_arqos_o         ( m_axi_data_arqos_o     ),
    .m_axi_arregion_o      ( m_axi_data_arregion_o  ),
    .m_axi_arvalid_o       ( m_axi_data_arvalid_o   ),
    .m_axi_arready_i       ( m_axi_data_arready_i   ),

    .m_axi_rid_i           ( m_axi_data_rid_i       ),
    .m_axi_rdata_i         ( m_axi_data_rdata_i     ),
    .m_axi_rresp_i         ( m_axi_data_rresp_i     ),
    .m_axi_rlast_i         ( m_axi_data_rlast_i     ),
    .m_axi_rvalid_i        ( m_axi_data_rvalid_i    ),
    .m_axi_rready_o        ( m_axi_data_rready_o    )
  );

  // ---------------------------------------------------------------------------
  // CVA6 Core (Unparameterized Shared Instance) + Optional CV-X-IF Coprocessor
  // ---------------------------------------------------------------------------
  cv32a65x_core_inst u_core_inst (
    .clk_i                   ( clk_i                      ),
    .rst_ni                  ( core_rst_ni                ),
    .boot_addr_i             ( boot_addr_i                ),
    .hart_id_i               ( hart_id_i                  ),
    .irq_i                   ( irq_i                      ),
    .ipi_i                   ( eff_ipi                    ),
    .time_irq_i              ( eff_time_irq               ),
    .debug_req_i             ( eff_debug_req              ),

    .fetch_req_o             ( core_fetch_req             ),
    .fetch_gnt_i             ( core_fetch_gnt             ),
    .fetch_addr_o            ( core_fetch_addr            ),
    .fetch_aid_o             ( core_fetch_aid             ),
    .fetch_memtype_o         ( core_fetch_memtype         ),
    .fetch_prot_o            ( core_fetch_prot            ),
    .fetch_rready_o          ( core_fetch_rready          ),
    .fetch_flush_inflight_o  ( core_fetch_flush_inflight  ),
    .fetch_flush_presented_o ( core_fetch_flush_presented ),
    .fetch_rvalid_i          ( core_fetch_rvalid          ),
    .fetch_rdata_i           ( core_fetch_rdata           ),
    .fetch_rid_i             ( core_fetch_rid             ),
    .fetch_err_i             ( core_fetch_err             ),

    .store_req_o             ( core_store_req             ),
    .store_gnt_i             ( core_store_gnt             ),
    .store_addr_o            ( core_store_addr            ),
    .store_be_o              ( core_store_be              ),
    .store_wdata_o           ( core_store_wdata           ),
    .store_aid_o             ( core_store_aid             ),
    .store_memtype_o         ( core_store_memtype         ),
    .store_prot_o            ( core_store_prot            ),
    .store_rready_o          ( core_store_rready          ),
    .store_rvalid_i          ( core_store_rvalid          ),
    .store_rid_i             ( core_store_rid             ),
    .store_err_i             ( core_store_err             ),

    .load_req_o              ( core_load_req              ),
    .load_gnt_i              ( core_load_gnt              ),
    .load_addr_o             ( core_load_addr             ),
    .load_be_o               ( core_load_be               ),
    .load_aid_o              ( core_load_aid              ),
    .load_memtype_o          ( core_load_memtype          ),
    .load_prot_o             ( core_load_prot             ),
    .load_rready_o           ( core_load_rready           ),
    .load_rvalid_i           ( core_load_rvalid           ),
    .load_rdata_i            ( core_load_rdata            ),
    .load_rid_i              ( core_load_rid              ),
    .load_err_i              ( core_load_err              ),

    .cvxif_req_pad_o         ( cvxif_req_pad              ),
    .cvxif_resp_pad_i        ( cvxif_resp_pad             )
  );

  if (CVA6Cfg.CvxifEn && CVXIF_COPRO_EN) begin : gen_cvxif_copro
    cvxif_example_coprocessor #(
      .NrRgprPorts        ( CVA6Cfg.X_NUM_RS    ),
      .XLEN               ( CVA6Cfg.XLEN        ),
      .readregflags_t     ( readregflags_t      ),
      .writeregflags_t    ( writeregflags_t     ),
      .id_t               ( id_t                ),
      .hartid_t           ( hartid_t            ),
      .x_compressed_req_t ( x_compressed_req_t  ),
      .x_compressed_resp_t( x_compressed_resp_t ),
      .x_issue_req_t      ( x_issue_req_t       ),
      .x_issue_resp_t     ( x_issue_resp_t      ),
      .x_register_t       ( x_register_t        ),
      .x_commit_t         ( x_commit_t          ),
      .x_result_t         ( x_result_t          ),
      .cvxif_req_t        ( cvxif_req_t         ),
      .cvxif_resp_t       ( cvxif_resp_t        )
    ) i_cvxif_copro (
      .clk_i        ( clk_i        ),
      .rst_ni       ( core_rst_ni  ),
      .cvxif_req_i  ( cvxif_req    ),
      .cvxif_resp_o ( cvxif_resp   )
    );
  end else begin : gen_no_cvxif_copro
    // Compliant CV-X-IF reject-all tie-off when no coprocessor is attached:
    // assert ready with accept = 0 so unrecognized 16-bit and 32-bit encodings
    // immediately raise ILLEGAL_INSTR instead of stalling ID/Issue.
    always_comb begin
      cvxif_resp                  = '0;
      cvxif_resp.compressed_ready = 1'b1;
      cvxif_resp.issue_ready      = 1'b1;
      cvxif_resp.register_ready   = 1'b1;
    end
    wire _unused_cvxif_req = &{1'b0, cvxif_req};
  end

endmodule : cv32a65x_pf_subsys
