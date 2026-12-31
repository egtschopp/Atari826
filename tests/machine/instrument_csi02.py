#!/usr/bin/env python3
"""Instrument a temporary copy of an original bench; never modify RTL."""
import sys
from pathlib import Path
mode, source, target = sys.argv[1:]
bridge = mode in ("bridge", "boundary")
gfx_write = "gfx_write" if mode == "memory" else "0"
gfx_data = "gfx_wdata" if mode == "memory" else "0"
inputs = ["reset", "cpu_req", "cpu_write", "cpu_addr", "cpu_lanes", "cpu_wdata",
          "gfx_req", gfx_write, "gfx_addr", gfx_data]
if bridge:
    inputs += ["a", "pin_data", "vda", "vpa", "rwb", "dram_select",
               "bridge_grant", "bridge_done", "bridge_data"]
else:
    inputs += ["0"] * 9
outputs = ["dut.dram.state", "dut.dram.power_ticks", "dut.dram.init_cycles",
           "dut.dram.row_age", "refresh_row", "open_page", "dram_addr",
           "dut.dram.column", "dut.dram.mask", "init_done", "page_valid",
           "dut.dram.is_refresh", "dut.dram.is_write", "done",
           "ras_n", "lcas_n", "ucas_n", "we_n", "oe_n", "dut.dq_drive",
           "dut.dram.saved_data", "dut.dq_out", "rdata", "owner", "completed_owner",
           "cpu_wait", "cpu_run", "dut.refresh_ticks", "dut.arb.last_cpu",
           "refresh_pending", "refresh_overrun", "dut.candidate", "grant",
           "complete_now", "chain_ok", "ready", "cpu_urgent", "cpu_page_hit"]
if bridge:
    outputs += ["bridge."+f for f in
                "selected saved_write busy fall_toggle read_toggle req_meta req_sync inflight ack_toggle ack_meta rdy_low byte_addr saved_data response cpu_d_out".split()]
else:
    outputs += ["0"]*15
# The timestamp represents integer ps; cast rounds realtime, not $time (ns).
# All observations are pre-NBA. No #delay or writes to DUT / model state.
def log(edge):
    args = ["$rtoi($realtime*1000.0+0.5)", str(edge)] + inputs + outputs
    # long refresh run is 8.3ms => > signed 32-bit ps. use 64bit time cast.
    args[0] = "time'($realtime*1000.0)"
    return '    always @('+{1:'posedge clk',4:'posedge phi2',8:'negedge phi2'}[edge]+')\n' + \
        '        $fdisplay(csi_trace, "'+' '.join(['%0d']*len(args))+'", '+', '.join(args)+');\n'
s=Path(source).read_text()
pos=s.rfind("endmodule")
assert pos>=0
fragment='    integer csi_trace;\n    initial csi_trace=$fopen("trace.txt","w");\n'+log(1)
if bridge:
    fragment+=log(4)+log(8)
Path(target).write_text(s[:pos]+fragment+s[pos:])
