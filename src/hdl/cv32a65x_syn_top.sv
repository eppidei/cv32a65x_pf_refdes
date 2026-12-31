// Flat-port SystemVerilog synthesis top wrapper for CVA6 (cv32a65x profile)
// Instantiates cva6 + cvxif_example_coprocessor and unpacks the active OBI
// buses (obi_fetch, obi_load, obi_store) into flat standard logic vector ports.

`include "rvfi_types.svh"
`include "cvxif_types.svh"
`include "obi/typedef.svh"

module cv32a65x_syn_top
  import config_pkg::*;
  import cva6_config_pkg::*;
  import build_config_pkg::*;
  import obi_pkg::*;
  import ariane_pkg::*;
#(
    parameter bit ConnectCvxifExample = 1'b1
) (
    input  logic        clk_i,
    input  logic        rst_ni,
    input  logic [31:0] boot_addr_i,
    input  logic [31:0] hart_id_i,
    input  logic [1:0]  irq_i,
    input  logic        ipi_i,
    input  logic        time_irq_i,
    input  logic        debug_req_i,

    // OBI Instruction Fetch Master
    output logic        obi_fetch_req_o,
    input  logic        obi_fetch_gnt_i,
    output logic [31:0] obi_fetch_addr_o,
    output logic        obi_fetch_we_o,
    output logic [7:0]  obi_fetch_be_o,
    output logic [63:0] obi_fetch_wdata_o,
    output logic        obi_fetch_aid_o,
    output logic        obi_fetch_rready_o,
    input  logic        obi_fetch_rvalid_i,
    input  logic [63:0] obi_fetch_rdata_i,
    input  logic        obi_fetch_rid_i,
    input  logic        obi_fetch_err_i,
    output logic        obi_fetch_flush_inflight_o,
    output logic        obi_fetch_flush_presented_o,

    // OBI Data Load Master
    output logic        obi_load_req_o,
    input  logic        obi_load_gnt_i,
    output logic [31:0] obi_load_addr_o,
    output logic        obi_load_we_o,
    output logic [3:0]  obi_load_be_o,
    output logic [31:0] obi_load_wdata_o,
    output logic        obi_load_aid_o,
    output logic        obi_load_rready_o,
    input  logic        obi_load_rvalid_i,
    input  logic [31:0] obi_load_rdata_i,
    input  logic        obi_load_rid_i,
    input  logic        obi_load_err_i,

    // OBI Data Store Master
    output logic        obi_store_req_o,
    input  logic        obi_store_gnt_i,
    output logic [31:0] obi_store_addr_o,
    output logic        obi_store_we_o,
    output logic [3:0]  obi_store_be_o,
    output logic [31:0] obi_store_wdata_o,
    output logic        obi_store_aid_o,
    output logic        obi_store_rready_o,
    input  logic        obi_store_rvalid_i,
    input  logic [31:0] obi_store_rdata_i,
    input  logic        obi_store_rid_i,
    input  logic        obi_store_err_i
);

  localparam config_pkg::cva6_cfg_t CVA6Cfg = build_config_pkg::build_config(
      cva6_config_pkg::cva6_cfg
  );

  typedef struct packed {
    logic csr;
    logic instr;
  } rvfi_probes_lite_t;

  // OBI bus types matching cva6_obi_adapter_subsystem
  `OBI_LOCALPARAM_TYPE_ALL(obi_fetch, CVA6Cfg.ObiFetchbusCfg);
  `OBI_LOCALPARAM_TYPE_ALL(obi_store, CVA6Cfg.ObiStorebusCfg);
  `OBI_LOCALPARAM_TYPE_ALL(obi_amo, CVA6Cfg.ObiAmobusCfg);
  `OBI_LOCALPARAM_TYPE_ALL(obi_load, CVA6Cfg.ObiLoadbusCfg);
  `OBI_LOCALPARAM_TYPE_ALL(obi_mmu_ptw, CVA6Cfg.ObiMmuPtwbusCfg);
  `OBI_LOCALPARAM_TYPE_ALL(obi_zcmt, CVA6Cfg.ObiZcmtbusCfg);

  typedef struct packed {
    obi_fetch_req_t   obi_fetch_req;
    obi_store_req_t   obi_store_req;
    obi_load_req_t    obi_load_req;
    obi_amo_req_t     obi_amo_req;
    obi_mmu_ptw_req_t obi_mmu_ptw_req;
    obi_zcmt_req_t    obi_zcmt_req;
    struct packed {
      logic inflight;
      logic presented;
    } obi_fetch_flush;
  } noc_req_t;

  typedef struct packed {
    obi_fetch_rsp_t   obi_fetch_rsp;
    obi_store_rsp_t   obi_store_rsp;
    obi_load_rsp_t    obi_load_rsp;
    obi_amo_rsp_t     obi_amo_rsp;
    obi_mmu_ptw_rsp_t obi_mmu_ptw_rsp;
    obi_zcmt_rsp_t    obi_zcmt_rsp;
  } noc_resp_t;

  // CV-X-IF types matching cva6_top
  localparam type readregflags_t = `READREGFLAGS_T(CVA6Cfg);
  localparam type writeregflags_t = `WRITEREGFLAGS_T(CVA6Cfg);
  localparam type id_t = `ID_T(CVA6Cfg);
  localparam type hartid_t = `HARTID_T(CVA6Cfg);
  localparam type x_compressed_req_t = `X_COMPRESSED_REQ_T(CVA6Cfg, hartid_t);
  localparam type x_compressed_resp_t = `X_COMPRESSED_RESP_T(CVA6Cfg);
  localparam type x_issue_req_t = `X_ISSUE_REQ_T(CVA6Cfg, hartid_t, id_t);
  localparam type x_issue_resp_t = `X_ISSUE_RESP_T(CVA6Cfg, writeregflags_t, readregflags_t);
  localparam type x_register_t = `X_REGISTER_T(CVA6Cfg, hartid_t, id_t, readregflags_t);
  localparam type x_commit_t = `X_COMMIT_T(CVA6Cfg, hartid_t, id_t);
  localparam type x_result_t = `X_RESULT_T(CVA6Cfg, hartid_t, id_t, writeregflags_t);
  localparam type cvxif_req_t =
      `CVXIF_REQ_T(CVA6Cfg, x_compressed_req_t, x_issue_req_t, x_register_t, x_commit_t);
  localparam type cvxif_resp_t =
      `CVXIF_RESP_T(CVA6Cfg, x_compressed_resp_t, x_issue_resp_t, x_result_t);

  rvfi_probes_lite_t rvfi_probes_unused;
  cvxif_req_t        cvxif_req;
  cvxif_resp_t       cvxif_resp;
  noc_req_t          noc_req;
  noc_resp_t         noc_resp;

  cva6 #(
      .CVA6Cfg            (CVA6Cfg),
      .rvfi_probes_t      (rvfi_probes_lite_t),
      .noc_req_t          (noc_req_t),
      .noc_resp_t         (noc_resp_t),
      .readregflags_t     (readregflags_t),
      .writeregflags_t    (writeregflags_t),
      .id_t               (id_t),
      .hartid_t           (hartid_t),
      .x_compressed_req_t (x_compressed_req_t),
      .x_compressed_resp_t(x_compressed_resp_t),
      .x_issue_req_t      (x_issue_req_t),
      .x_issue_resp_t     (x_issue_resp_t),
      .x_register_t       (x_register_t),
      .x_commit_t         (x_commit_t),
      .x_result_t         (x_result_t),
      .cvxif_req_t        (cvxif_req_t),
      .cvxif_resp_t       (cvxif_resp_t)
  ) i_cva6 (
      .clk_i             (clk_i),
      .rst_ni            (rst_ni),
      .boot_addr_i       (boot_addr_i),
      .hart_id_i         (hart_id_i),
      .irq_i             (irq_i),
      .ipi_i             (ipi_i),
      .time_irq_i        (time_irq_i),
      .debug_req_i       (debug_req_i),
      .rvfi_probes_o     (rvfi_probes_unused),
      .cvxif_req_o       (cvxif_req),
      .cvxif_resp_i      (cvxif_resp),
      .noc_req_o         (noc_req),
      .noc_resp_i        (noc_resp),
      .dcls_from_common_i('0),
      .dcls_to_common_o  ()
  );

  if (CVA6Cfg.CvxifEn && ConnectCvxifExample) begin : gen_cvxif_copro
    cvxif_example_coprocessor #(
        .NrRgprPorts        (CVA6Cfg.X_NUM_RS),
        .XLEN               (CVA6Cfg.XLEN),
        .readregflags_t     (readregflags_t),
        .writeregflags_t    (writeregflags_t),
        .id_t               (id_t),
        .hartid_t           (hartid_t),
        .x_compressed_req_t (x_compressed_req_t),
        .x_compressed_resp_t(x_compressed_resp_t),
        .x_issue_req_t      (x_issue_req_t),
        .x_issue_resp_t     (x_issue_resp_t),
        .x_register_t       (x_register_t),
        .x_commit_t         (x_commit_t),
        .x_result_t         (x_result_t),
        .cvxif_req_t        (cvxif_req_t),
        .cvxif_resp_t       (cvxif_resp_t)
    ) i_cvxif_copro (
        .clk_i       (clk_i),
        .rst_ni      (rst_ni),
        .cvxif_req_i (cvxif_req),
        .cvxif_resp_o(cvxif_resp)
    );
  end else begin : gen_no_cvxif_copro
    always_comb begin
      cvxif_resp                  = '0;
      cvxif_resp.compressed_ready = 1'b1;
      cvxif_resp.issue_ready      = 1'b1;
      cvxif_resp.register_ready   = 1'b1;
    end
  end

  // Unpack OBI Fetch
  assign obi_fetch_req_o             = noc_req.obi_fetch_req.req;
  assign obi_fetch_addr_o            = noc_req.obi_fetch_req.a.addr;
  assign obi_fetch_we_o              = noc_req.obi_fetch_req.a.we;
  assign obi_fetch_be_o              = noc_req.obi_fetch_req.a.be;
  assign obi_fetch_wdata_o           = noc_req.obi_fetch_req.a.wdata;
  assign obi_fetch_aid_o             = noc_req.obi_fetch_req.a.aid[0];
  assign obi_fetch_rready_o          = noc_req.obi_fetch_req.rready;
  assign obi_fetch_flush_inflight_o  = noc_req.obi_fetch_flush.inflight;
  assign obi_fetch_flush_presented_o = noc_req.obi_fetch_flush.presented;

  // Unpack OBI Load
  assign obi_load_req_o    = noc_req.obi_load_req.req;
  assign obi_load_addr_o   = noc_req.obi_load_req.a.addr;
  assign obi_load_we_o     = noc_req.obi_load_req.a.we;
  assign obi_load_be_o     = noc_req.obi_load_req.a.be;
  assign obi_load_wdata_o  = noc_req.obi_load_req.a.wdata;
  assign obi_load_aid_o    = noc_req.obi_load_req.a.aid[0];
  assign obi_load_rready_o = noc_req.obi_load_req.rready;

  // Unpack OBI Store
  assign obi_store_req_o    = noc_req.obi_store_req.req;
  assign obi_store_addr_o   = noc_req.obi_store_req.a.addr;
  assign obi_store_we_o     = noc_req.obi_store_req.a.we;
  assign obi_store_be_o     = noc_req.obi_store_req.a.be;
  assign obi_store_wdata_o  = noc_req.obi_store_req.a.wdata;
  assign obi_store_aid_o    = noc_req.obi_store_req.a.aid[0];
  assign obi_store_rready_o = noc_req.obi_store_req.rready;

  // Pack OBI Responses (inactive buses tied to '0)
  always_comb begin
    noc_resp = '0;

    noc_resp.obi_fetch_rsp.gnt    = obi_fetch_gnt_i;
    noc_resp.obi_fetch_rsp.gntpar = !obi_fetch_gnt_i;
    noc_resp.obi_fetch_rsp.rvalid = obi_fetch_rvalid_i;
    noc_resp.obi_fetch_rsp.rvalidpar = !obi_fetch_rvalid_i;
    noc_resp.obi_fetch_rsp.r.rdata = obi_fetch_rdata_i;
    noc_resp.obi_fetch_rsp.r.rid   = obi_fetch_rid_i;
    noc_resp.obi_fetch_rsp.r.err   = obi_fetch_err_i;

    noc_resp.obi_load_rsp.gnt    = obi_load_gnt_i;
    noc_resp.obi_load_rsp.gntpar = !obi_load_gnt_i;
    noc_resp.obi_load_rsp.rvalid = obi_load_rvalid_i;
    noc_resp.obi_load_rsp.rvalidpar = !obi_load_rvalid_i;
    noc_resp.obi_load_rsp.r.rdata = obi_load_rdata_i;
    noc_resp.obi_load_rsp.r.rid   = obi_load_rid_i;
    noc_resp.obi_load_rsp.r.err   = obi_load_err_i;

    noc_resp.obi_store_rsp.gnt    = obi_store_gnt_i;
    noc_resp.obi_store_rsp.gntpar = !obi_store_gnt_i;
    noc_resp.obi_store_rsp.rvalid = obi_store_rvalid_i;
    noc_resp.obi_store_rsp.rvalidpar = !obi_store_rvalid_i;
    noc_resp.obi_store_rsp.r.rdata = obi_store_rdata_i;
    noc_resp.obi_store_rsp.r.rid   = obi_store_rid_i;
    noc_resp.obi_store_rsp.r.err   = obi_store_err_i;
  end

endmodule
