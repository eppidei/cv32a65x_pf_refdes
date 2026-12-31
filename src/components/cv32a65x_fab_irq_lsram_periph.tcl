# HDL+ Core definition for cv32a65x_fab_irq_lsram_periph (S_APB APB3 Slave)
create_hdl_core -file {hdl/cv32a65x_fab_irq_lsram_periph.v} -module {cv32a65x_fab_irq_lsram_periph} -library {work} -package {}
hdl_core_add_bif -hdl_core_name {cv32a65x_fab_irq_lsram_periph} -bif_definition {APB:AMBA:AMBA2:slave} -bif_name {S_APB} -signal_map {\
"PADDR:s_apb_paddr" \
"PSELx:s_apb_psel" \
"PENABLE:s_apb_penable" \
"PWRITE:s_apb_pwrite" \
"PRDATA:s_apb_prdata" \
"PWDATA:s_apb_pwdata" \
"PREADY:s_apb_pready" \
"PSLVERR:s_apb_pslverr" }
