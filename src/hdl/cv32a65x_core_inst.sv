// Fixed-Profile Zero-Parameter Wrapper for OpenHW CVA6 (cv32a65x, MEM_OBI)
//
// Encapsulating the compile-time-constant CVA6Cfg specialization inside a
// zero-parameter module ensures Libero SoC's design-hierarchy AST elaborator
// elaborates the CVA6 core tree cleanly across SmartDesign variants while
// keeping zero module-scope localparams so Synplify Pro emits clean .vm
// attributes for downstream PolarFire Place-and-Route.

module cv32a65x_core_inst
  import cv32a65x_pf_types_pkg::*;
(
  input  logic         clk_i,
  input  logic         rst_ni,
  input  logic [31:0]  boot_addr_i,
  input  logic [31:0]  hart_id_i,
  input  logic [ 1:0]  irq_i,
  input  logic         ipi_i,
  input  logic         time_irq_i,
  input  logic         debug_req_i,

  // Unpacked OBI Instruction Fetch Channel
  output logic         fetch_req_o,
  input  logic         fetch_gnt_i,
  output logic [31:0]  fetch_addr_o,
  output logic         fetch_aid_o,
  output logic [ 1:0]  fetch_memtype_o,
  output logic [ 2:0]  fetch_prot_o,
  output logic         fetch_rready_o,
  output logic         fetch_flush_inflight_o,
  output logic         fetch_flush_presented_o,
  input  logic         fetch_rvalid_i,
  input  logic [63:0]  fetch_rdata_i,
  input  logic         fetch_rid_i,
  input  logic         fetch_err_i,

  // Unpacked OBI Data Store Channel
  output logic         store_req_o,
  input  logic         store_gnt_i,
  output logic [31:0]  store_addr_o,
  output logic [ 3:0]  store_be_o,
  output logic [31:0]  store_wdata_o,
  output logic         store_aid_o,
  output logic [ 1:0]  store_memtype_o,
  output logic [ 2:0]  store_prot_o,
  output logic         store_rready_o,
  input  logic         store_rvalid_i,
  input  logic         store_rid_i,
  input  logic         store_err_i,

  // Unpacked OBI Data Load Channel
  output logic         load_req_o,
  input  logic         load_gnt_i,
  output logic [31:0]  load_addr_o,
  output logic [ 3:0]  load_be_o,
  output logic         load_aid_o,
  output logic [ 1:0]  load_memtype_o,
  output logic [ 2:0]  load_prot_o,
  output logic         load_rready_o,
  input  logic         load_rvalid_i,
  input  logic [31:0]  load_rdata_i,
  input  logic         load_rid_i,
  input  logic         load_err_i,

  // Packed CV-X-IF Offload Interface (zero-padded fixed vectors)
  output logic [319:0] cvxif_req_pad_o,
  input  logic [191:0] cvxif_resp_pad_i
);

  rvfi_probes_lite_t rvfi_probes_unused;
  cvxif_req_t        cvxif_req;
  cvxif_resp_t       cvxif_resp;
  noc_req_t          noc_req;
  noc_resp_t         noc_resp;

  assign fetch_req_o             = noc_req.obi_fetch_req.req;
  assign fetch_addr_o            = noc_req.obi_fetch_req.a.addr[31:0];
  assign fetch_aid_o             = noc_req.obi_fetch_req.a.aid[0];
  assign fetch_memtype_o         = noc_req.obi_fetch_req.a.a_optional.memtype;
  assign fetch_prot_o            = noc_req.obi_fetch_req.a.a_optional.prot;
  assign fetch_rready_o          = noc_req.obi_fetch_req.rready;
  assign fetch_flush_inflight_o  = noc_req.obi_fetch_flush.inflight;
  assign fetch_flush_presented_o = noc_req.obi_fetch_flush.presented;

  assign store_req_o             = noc_req.obi_store_req.req;
  assign store_addr_o            = noc_req.obi_store_req.a.addr[31:0];
  assign store_be_o              = noc_req.obi_store_req.a.be;
  assign store_wdata_o           = noc_req.obi_store_req.a.wdata;
  assign store_aid_o             = noc_req.obi_store_req.a.aid[0];
  assign store_memtype_o         = noc_req.obi_store_req.a.a_optional.memtype;
  assign store_prot_o            = noc_req.obi_store_req.a.a_optional.prot;
  assign store_rready_o          = noc_req.obi_store_req.rready;

  assign load_req_o              = noc_req.obi_load_req.req;
  assign load_addr_o             = noc_req.obi_load_req.a.addr[31:0];
  assign load_be_o               = noc_req.obi_load_req.a.be;
  assign load_aid_o              = noc_req.obi_load_req.a.aid[0];
  assign load_memtype_o          = noc_req.obi_load_req.a.a_optional.memtype;
  assign load_prot_o             = noc_req.obi_load_req.a.a_optional.prot;
  assign load_rready_o           = noc_req.obi_load_req.rready;

  always_comb begin
    noc_resp = '0;

    noc_resp.obi_fetch_rsp.gnt       = fetch_gnt_i;
    noc_resp.obi_fetch_rsp.gntpar    = !fetch_gnt_i;
    noc_resp.obi_fetch_rsp.rvalid    = fetch_rvalid_i;
    noc_resp.obi_fetch_rsp.rvalidpar = !fetch_rvalid_i;
    noc_resp.obi_fetch_rsp.r.rdata   = fetch_rdata_i;
    noc_resp.obi_fetch_rsp.r.rid     = fetch_rid_i;
    noc_resp.obi_fetch_rsp.r.err     = fetch_err_i;

    noc_resp.obi_store_rsp.gnt       = store_gnt_i;
    noc_resp.obi_store_rsp.gntpar    = !store_gnt_i;
    noc_resp.obi_store_rsp.rvalid    = store_rvalid_i;
    noc_resp.obi_store_rsp.rvalidpar = !store_rvalid_i;
    noc_resp.obi_store_rsp.r.rdata   = 32'h0;
    noc_resp.obi_store_rsp.r.rid     = store_rid_i;
    noc_resp.obi_store_rsp.r.err     = store_err_i;

    noc_resp.obi_load_rsp.gnt        = load_gnt_i;
    noc_resp.obi_load_rsp.gntpar     = !load_gnt_i;
    noc_resp.obi_load_rsp.rvalid     = load_rvalid_i;
    noc_resp.obi_load_rsp.rvalidpar  = !load_rvalid_i;
    noc_resp.obi_load_rsp.r.rdata    = load_rdata_i;
    noc_resp.obi_load_rsp.r.rid      = load_rid_i;
    noc_resp.obi_load_rsp.r.err      = load_err_i;
  end

  assign cvxif_req_pad_o = 320'(cvxif_req);
  assign cvxif_resp      = cvxif_resp_t'(cvxif_resp_pad_i[CVXIF_RESP_BITS-1:0]);
  wire _unused_resp_pad  = &{1'b0, cvxif_resp_pad_i[191:CVXIF_RESP_BITS]};

  cva6 #(
    .CVA6Cfg            ( CVA6Cfg            ),
    .rvfi_probes_t      ( rvfi_probes_lite_t ),
    .noc_req_t          ( noc_req_t          ),
    .noc_resp_t         ( noc_resp_t         ),
    .readregflags_t     ( readregflags_t     ),
    .writeregflags_t    ( writeregflags_t    ),
    .id_t               ( id_t               ),
    .hartid_t           ( hartid_t           ),
    .x_compressed_req_t ( x_compressed_req_t ),
    .x_compressed_resp_t( x_compressed_resp_t),
    .x_issue_req_t      ( x_issue_req_t      ),
    .x_issue_resp_t     ( x_issue_resp_t     ),
    .x_register_t       ( x_register_t       ),
    .x_commit_t         ( x_commit_t         ),
    .x_result_t         ( x_result_t         ),
    .cvxif_req_t        ( cvxif_req_t        ),
    .cvxif_resp_t       ( cvxif_resp_t       )
  ) i_cva6 (
    .clk_i              ( clk_i              ),
    .rst_ni             ( rst_ni             ),
    .boot_addr_i        ( boot_addr_i        ),
    .hart_id_i          ( hart_id_i          ),
    .irq_i              ( irq_i              ),
    .ipi_i              ( ipi_i              ),
    .time_irq_i         ( time_irq_i         ),
    .debug_req_i        ( debug_req_i        ),
    .rvfi_probes_o      ( rvfi_probes_unused ),
    .cvxif_req_o        ( cvxif_req          ),
    .cvxif_resp_i       ( cvxif_resp         ),
    .noc_req_o          ( noc_req            ),
    .noc_resp_i         ( noc_resp           ),
    .dcls_from_common_i ( '0                 ),
    .dcls_to_common_o   (                    )
  );

endmodule : cv32a65x_core_inst
