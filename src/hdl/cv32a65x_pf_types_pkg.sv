// Derived Package Types for OpenHW CVA6 (cv32a65x, MEM_OBI) PolarFire Wrapper
//
// Hosting CVA6Cfg and the derived OBI / CV-X-IF packed struct typedefs in a
// SystemVerilog package (rather than as module-scope localparams) prevents
// Synplify Pro from serializing the multi-kilobit CVA6Cfg constant as an
// oversized (* CVA6Cfg="..." *) attribute on unparameterized wrapper modules
// in the post-synthesis .vm netlist.

`include "rvfi_types.svh"
`include "cvxif_types.svh"
`include "obi/typedef.svh"

package cv32a65x_pf_types_pkg;

  import config_pkg::*;
  import cva6_config_pkg::*;
  import build_config_pkg::*;
  import obi_pkg::*;
  import ariane_pkg::*;

  localparam config_pkg::cva6_cfg_t CVA6Cfg = build_config_pkg::build_config(
      cva6_config_pkg::cva6_cfg
  );

  typedef struct packed {
    logic csr;
    logic instr;
  } rvfi_probes_lite_t;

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

  typedef `READREGFLAGS_T(CVA6Cfg)                                       readregflags_t;
  typedef `WRITEREGFLAGS_T(CVA6Cfg)                                      writeregflags_t;
  typedef `ID_T(CVA6Cfg)                                                 id_t;
  typedef `HARTID_T(CVA6Cfg)                                             hartid_t;
  typedef `X_COMPRESSED_REQ_T(CVA6Cfg, hartid_t)                         x_compressed_req_t;
  typedef `X_COMPRESSED_RESP_T(CVA6Cfg)                                  x_compressed_resp_t;
  typedef `X_ISSUE_REQ_T(CVA6Cfg, hartid_t, id_t)                        x_issue_req_t;
  typedef `X_ISSUE_RESP_T(CVA6Cfg, writeregflags_t, readregflags_t)      x_issue_resp_t;
  typedef `X_REGISTER_T(CVA6Cfg, hartid_t, id_t, readregflags_t)         x_register_t;
  typedef `X_COMMIT_T(CVA6Cfg, hartid_t, id_t)                           x_commit_t;
  typedef `X_RESULT_T(CVA6Cfg, hartid_t, id_t, writeregflags_t)          x_result_t;
  typedef `CVXIF_REQ_T(CVA6Cfg, x_compressed_req_t, x_issue_req_t, x_register_t, x_commit_t) cvxif_req_t;
  typedef `CVXIF_RESP_T(CVA6Cfg, x_compressed_resp_t, x_issue_resp_t, x_result_t)            cvxif_resp_t;

  localparam int unsigned CVXIF_REQ_BITS  = $bits(cvxif_req_t);
  localparam int unsigned CVXIF_RESP_BITS = $bits(cvxif_resp_t);

endpackage
