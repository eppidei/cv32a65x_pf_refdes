// Pure Verilog-2001 SmartDesign HDL+ Core Top Wrapper for OpenHW CVA6 (cv32a65x) on PolarFire
//
// Using IEEE 1364-2001 ports and parameters on this outer shell ensures 100%
// compatibility with Libero SoC HDL+ Core creation and SmartDesign AXI4 BIF packaging.
//
// Bus Interfaces (mapped in src/components/cv32a65x_pf_top.tcl):
//   - M_AXI_INSTR : AMBA AXI4 Master (32-bit Instruction Fetch)
//   - M_AXI_DATA  : AMBA AXI4 Master (32-bit Arbitrated Data Load / Store)
//
// Debug Modes (controlled by parameter INTERNAL_JTAG_DM):
//   - INTERNAL_JTAG_DM = 1 (default): Connects jtag_tck_i / jtag_tms_i /
//     jtag_tdi_i / jtag_tdo_o / jtag_trstn_i directly to CoreJTAGDebug
//     (TGT_TCK_0, TGT_TMS_0, TGT_TDI_0, TGT_TDO_0, TGT_TRSTB_0) or external JTAG pins
//     using the built-in RISC-V v0.13.2 DTM + Execution-Based Debug Module at 0xF0000000.
//   - INTERNAL_JTAG_DM = 0: Bypasses internal JTAG DTM/DM and uses raw debug_req_i.

module cv32a65x_pf_top #(
  parameter integer      CVXIF_COPRO_EN     = 1,            // 1: Enable CV-X-IF example coprocessor, 0: Tie off
  parameter integer      INTERNAL_JTAG_DM   = 1,            // 1: Built-in JTAG DTM+DM at 0xF0000000, 0: Raw debug_req_i
  parameter [31:0]       JTAG_IDCODE        = 32'h10E31913, // JTAG IDCODE when INTERNAL_JTAG_DM = 1
  parameter [31:0]       DM_REGION_START    = 32'hF0000000, // Must match CVA6 DmBaseAddress (0xF0000000)
  parameter [31:0]       DM_REGION_END      = 32'hF0003FFF,
  parameter integer      INTERNAL_CLINT     = 1,            // 1: Built-in 64-bit CLINT at 0x02000000, 0: External timer
  parameter [31:0]       CLINT_REGION_START = 32'h02000000,
  parameter [31:0]       CLINT_REGION_END   = 32'h0200FFFF,
  parameter [31:0]       CLINT_PRESCALER    = 32'd100,
  parameter integer      AXI_ID_WIDTH       = 3,
  parameter integer      AXI_LOCK_WIDTH     = 1
) (
  // Clock and Reset (shared with M_AXI_INSTR and M_AXI_DATA)
  input  wire                      clk_i,
  input  wire                      rst_ni,

  // Static Configuration
  input  wire [31:0]               boot_addr_i,
  input  wire [31:0]               hart_id_i,

  // ===========================================================================
  // M_AXI_INSTR : AMBA AXI4 Master Interface (Instruction Fetch)
  // ===========================================================================
  output wire [AXI_ID_WIDTH-1:0]   m_axi_instr_awid,
  output wire [31:0]               m_axi_instr_awaddr,
  output wire [ 7:0]               m_axi_instr_awlen,
  output wire [ 2:0]               m_axi_instr_awsize,
  output wire [ 1:0]               m_axi_instr_awburst,
  output wire [AXI_LOCK_WIDTH-1:0] m_axi_instr_awlock,
  output wire [ 3:0]               m_axi_instr_awcache,
  output wire [ 2:0]               m_axi_instr_awprot,
  output wire [ 3:0]               m_axi_instr_awqos,
  output wire [ 3:0]               m_axi_instr_awregion,
  output wire                      m_axi_instr_awvalid,
  input  wire                      m_axi_instr_awready,

  output wire [31:0]               m_axi_instr_wdata,
  output wire [ 3:0]               m_axi_instr_wstrb,
  output wire                      m_axi_instr_wlast,
  output wire                      m_axi_instr_wvalid,
  input  wire                      m_axi_instr_wready,

  input  wire [AXI_ID_WIDTH-1:0]   m_axi_instr_bid,
  input  wire [ 1:0]               m_axi_instr_bresp,
  input  wire                      m_axi_instr_bvalid,
  output wire                      m_axi_instr_bready,

  output wire [AXI_ID_WIDTH-1:0]   m_axi_instr_arid,
  output wire [31:0]               m_axi_instr_araddr,
  output wire [ 7:0]               m_axi_instr_arlen,
  output wire [ 2:0]               m_axi_instr_arsize,
  output wire [ 1:0]               m_axi_instr_arburst,
  output wire [AXI_LOCK_WIDTH-1:0] m_axi_instr_arlock,
  output wire [ 3:0]               m_axi_instr_arcache,
  output wire [ 2:0]               m_axi_instr_arprot,
  output wire [ 3:0]               m_axi_instr_arqos,
  output wire [ 3:0]               m_axi_instr_arregion,
  output wire                      m_axi_instr_arvalid,
  input  wire                      m_axi_instr_arready,

  input  wire [AXI_ID_WIDTH-1:0]   m_axi_instr_rid,
  input  wire [31:0]               m_axi_instr_rdata,
  input  wire [ 1:0]               m_axi_instr_rresp,
  input  wire                      m_axi_instr_rlast,
  input  wire                      m_axi_instr_rvalid,
  output wire                      m_axi_instr_rready,

  // ===========================================================================
  // M_AXI_DATA : AMBA AXI4 Master Interface (Data Load / Store)
  // ===========================================================================
  output wire [AXI_ID_WIDTH-1:0]   m_axi_data_awid,
  output wire [31:0]               m_axi_data_awaddr,
  output wire [ 7:0]               m_axi_data_awlen,
  output wire [ 2:0]               m_axi_data_awsize,
  output wire [ 1:0]               m_axi_data_awburst,
  output wire [AXI_LOCK_WIDTH-1:0] m_axi_data_awlock,
  output wire [ 3:0]               m_axi_data_awcache,
  output wire [ 2:0]               m_axi_data_awprot,
  output wire [ 3:0]               m_axi_data_awqos,
  output wire [ 3:0]               m_axi_data_awregion,
  output wire                      m_axi_data_awvalid,
  input  wire                      m_axi_data_awready,

  output wire [31:0]               m_axi_data_wdata,
  output wire [ 3:0]               m_axi_data_wstrb,
  output wire                      m_axi_data_wlast,
  output wire                      m_axi_data_wvalid,
  input  wire                      m_axi_data_wready,

  input  wire [AXI_ID_WIDTH-1:0]   m_axi_data_bid,
  input  wire [ 1:0]               m_axi_data_bresp,
  input  wire                      m_axi_data_bvalid,
  output wire                      m_axi_data_bready,

  output wire [AXI_ID_WIDTH-1:0]   m_axi_data_arid,
  output wire [31:0]               m_axi_data_araddr,
  output wire [ 7:0]               m_axi_data_arlen,
  output wire [ 2:0]               m_axi_data_arsize,
  output wire [ 1:0]               m_axi_data_arburst,
  output wire [AXI_LOCK_WIDTH-1:0] m_axi_data_arlock,
  output wire [ 3:0]               m_axi_data_arcache,
  output wire [ 2:0]               m_axi_data_arprot,
  output wire [ 3:0]               m_axi_data_arqos,
  output wire [ 3:0]               m_axi_data_arregion,
  output wire                      m_axi_data_arvalid,
  input  wire                      m_axi_data_arready,

  input  wire [AXI_ID_WIDTH-1:0]   m_axi_data_rid,
  input  wire [31:0]               m_axi_data_rdata,
  input  wire [ 1:0]               m_axi_data_rresp,
  input  wire                      m_axi_data_rlast,
  input  wire                      m_axi_data_rvalid,
  output wire                      m_axi_data_rready,

  // Interrupts & CLINT Timebase
  input  wire [ 1:0]               irq_i,
  input  wire                      ipi_i,
  input  wire                      time_irq_i,
  output wire [63:0]               mtime_o,

  // Raw Hart Debug & Status Ports
  input  wire                      debug_req_i,
  output wire                      debug_havereset_o,
  output wire                      debug_running_o,
  output wire                      debug_halted_o,

  // CoreJTAGDebug / External JTAG Target Pins
  input  wire                      jtag_tck_i,
  input  wire                      jtag_tms_i,
  input  wire                      jtag_tdi_i,
  output wire                      jtag_tdo_o,
  output wire                      jtag_tdo_oe_o,
  input  wire                      jtag_trstn_i,
  output wire                      ndmreset_o
);

  cv32a65x_pf_subsys #(
    .CVXIF_COPRO_EN     ( CVXIF_COPRO_EN   ? 1'b1 : 1'b0 ),
    .INTERNAL_JTAG_DM   ( INTERNAL_JTAG_DM ? 1'b1 : 1'b0 ),
    .JTAG_IDCODE        ( JTAG_IDCODE                    ),
    .DM_REGION_START    ( DM_REGION_START                ),
    .DM_REGION_END      ( DM_REGION_END                  ),
    .INTERNAL_CLINT     ( INTERNAL_CLINT   ? 1'b1 : 1'b0 ),
    .CLINT_REGION_START ( CLINT_REGION_START             ),
    .CLINT_REGION_END   ( CLINT_REGION_END               ),
    .CLINT_PRESCALER    ( CLINT_PRESCALER                ),
    .AXI_ID_WIDTH       ( AXI_ID_WIDTH                   ),
    .AXI_LOCK_WIDTH     ( AXI_LOCK_WIDTH                 )
  ) u_subsys (
    .clk_i                  ( clk_i                ),
    .rst_ni                 ( rst_ni               ),

    .boot_addr_i            ( boot_addr_i          ),
    .hart_id_i              ( hart_id_i            ),

    .m_axi_instr_awid_o     ( m_axi_instr_awid     ),
    .m_axi_instr_awaddr_o   ( m_axi_instr_awaddr   ),
    .m_axi_instr_awlen_o    ( m_axi_instr_awlen    ),
    .m_axi_instr_awsize_o   ( m_axi_instr_awsize   ),
    .m_axi_instr_awburst_o  ( m_axi_instr_awburst  ),
    .m_axi_instr_awlock_o   ( m_axi_instr_awlock   ),
    .m_axi_instr_awcache_o  ( m_axi_instr_awcache  ),
    .m_axi_instr_awprot_o   ( m_axi_instr_awprot   ),
    .m_axi_instr_awqos_o    ( m_axi_instr_awqos    ),
    .m_axi_instr_awregion_o ( m_axi_instr_awregion ),
    .m_axi_instr_awvalid_o  ( m_axi_instr_awvalid  ),
    .m_axi_instr_awready_i  ( m_axi_instr_awready  ),

    .m_axi_instr_wdata_o    ( m_axi_instr_wdata    ),
    .m_axi_instr_wstrb_o    ( m_axi_instr_wstrb    ),
    .m_axi_instr_wlast_o    ( m_axi_instr_wlast    ),
    .m_axi_instr_wvalid_o   ( m_axi_instr_wvalid   ),
    .m_axi_instr_wready_i   ( m_axi_instr_wready   ),

    .m_axi_instr_bid_i      ( m_axi_instr_bid      ),
    .m_axi_instr_bresp_i    ( m_axi_instr_bresp    ),
    .m_axi_instr_bvalid_i   ( m_axi_instr_bvalid   ),
    .m_axi_instr_bready_o   ( m_axi_instr_bready   ),

    .m_axi_instr_arid_o     ( m_axi_instr_arid     ),
    .m_axi_instr_araddr_o   ( m_axi_instr_araddr   ),
    .m_axi_instr_arlen_o    ( m_axi_instr_arlen    ),
    .m_axi_instr_arsize_o   ( m_axi_instr_arsize   ),
    .m_axi_instr_arburst_o  ( m_axi_instr_arburst  ),
    .m_axi_instr_arlock_o   ( m_axi_instr_arlock   ),
    .m_axi_instr_arcache_o  ( m_axi_instr_arcache  ),
    .m_axi_instr_arprot_o   ( m_axi_instr_arprot   ),
    .m_axi_instr_arqos_o    ( m_axi_instr_arqos    ),
    .m_axi_instr_arregion_o ( m_axi_instr_arregion ),
    .m_axi_instr_arvalid_o  ( m_axi_instr_arvalid  ),
    .m_axi_instr_arready_i  ( m_axi_instr_arready  ),

    .m_axi_instr_rid_i      ( m_axi_instr_rid      ),
    .m_axi_instr_rdata_i    ( m_axi_instr_rdata    ),
    .m_axi_instr_rresp_i    ( m_axi_instr_rresp    ),
    .m_axi_instr_rlast_i    ( m_axi_instr_rlast    ),
    .m_axi_instr_rvalid_i   ( m_axi_instr_rvalid   ),
    .m_axi_instr_rready_o   ( m_axi_instr_rready   ),

    .m_axi_data_awid_o      ( m_axi_data_awid      ),
    .m_axi_data_awaddr_o    ( m_axi_data_awaddr    ),
    .m_axi_data_awlen_o     ( m_axi_data_awlen     ),
    .m_axi_data_awsize_o    ( m_axi_data_awsize    ),
    .m_axi_data_awburst_o   ( m_axi_data_awburst   ),
    .m_axi_data_awlock_o    ( m_axi_data_awlock    ),
    .m_axi_data_awcache_o   ( m_axi_data_awcache   ),
    .m_axi_data_awprot_o    ( m_axi_data_awprot    ),
    .m_axi_data_awqos_o     ( m_axi_data_awqos     ),
    .m_axi_data_awregion_o  ( m_axi_data_awregion  ),
    .m_axi_data_awvalid_o   ( m_axi_data_awvalid   ),
    .m_axi_data_awready_i   ( m_axi_data_awready   ),

    .m_axi_data_wdata_o     ( m_axi_data_wdata     ),
    .m_axi_data_wstrb_o     ( m_axi_data_wstrb     ),
    .m_axi_data_wlast_o     ( m_axi_data_wlast     ),
    .m_axi_data_wvalid_o    ( m_axi_data_wvalid    ),
    .m_axi_data_wready_i    ( m_axi_data_wready    ),

    .m_axi_data_bid_i       ( m_axi_data_bid       ),
    .m_axi_data_bresp_i     ( m_axi_data_bresp     ),
    .m_axi_data_bvalid_i    ( m_axi_data_bvalid    ),
    .m_axi_data_bready_o    ( m_axi_data_bready    ),

    .m_axi_data_arid_o      ( m_axi_data_arid      ),
    .m_axi_data_araddr_o    ( m_axi_data_araddr    ),
    .m_axi_data_arlen_o     ( m_axi_data_arlen     ),
    .m_axi_data_arsize_o    ( m_axi_data_arsize    ),
    .m_axi_data_arburst_o   ( m_axi_data_arburst   ),
    .m_axi_data_arlock_o    ( m_axi_data_arlock    ),
    .m_axi_data_arcache_o   ( m_axi_data_arcache   ),
    .m_axi_data_arprot_o    ( m_axi_data_arprot    ),
    .m_axi_data_arqos_o     ( m_axi_data_arqos     ),
    .m_axi_data_arregion_o  ( m_axi_data_arregion  ),
    .m_axi_data_arvalid_o   ( m_axi_data_arvalid   ),
    .m_axi_data_arready_i   ( m_axi_data_arready   ),

    .m_axi_data_rid_i       ( m_axi_data_rid       ),
    .m_axi_data_rdata_i     ( m_axi_data_rdata     ),
    .m_axi_data_rresp_i     ( m_axi_data_rresp     ),
    .m_axi_data_rlast_i     ( m_axi_data_rlast     ),
    .m_axi_data_rvalid_i    ( m_axi_data_rvalid    ),
    .m_axi_data_rready_o    ( m_axi_data_rready    ),

    .irq_i                  ( irq_i                ),
    .ipi_i                  ( ipi_i                ),
    .time_irq_i             ( time_irq_i           ),
    .mtime_o                ( mtime_o              ),

    .debug_req_i            ( debug_req_i          ),
    .debug_havereset_o      ( debug_havereset_o    ),
    .debug_running_o        ( debug_running_o      ),
    .debug_halted_o         ( debug_halted_o       ),

    .jtag_tck_i             ( jtag_tck_i           ),
    .jtag_tms_i             ( jtag_tms_i           ),
    .jtag_tdi_i             ( jtag_tdi_i           ),
    .jtag_tdo_o             ( jtag_tdo_o           ),
    .jtag_tdo_oe_o          ( jtag_tdo_oe_o        ),
    .jtag_trstn_i           ( jtag_trstn_i         ),
    .ndmreset_o             ( ndmreset_o           )
  );

endmodule
