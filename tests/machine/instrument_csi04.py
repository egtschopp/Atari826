#!/usr/bin/env python3
"""Temporary trace-only instrumentation. Preserve original qualification assertions."""
from pathlib import Path
import subprocess,sys
mode,src,bfm,out,bfm_out=sys.argv[1:]
path=Path(out)
if mode=="program":
    subprocess.run([sys.executable,str(Path(__file__).with_name("instrument_csi03.py")),src,bfm,out,bfm_out],check=True)
    s=path.read_text().replace("csi03.trace","csi04.trace")
else:
    s=Path(src).read_text()
ts="time'($realtime*1000.0)"
def rep(old,new):
    global s
    assert s.count(old)==1,old
    s=s.replace(old,new)
def log(tag,fields):
    f=fields.split()
    return '$fdisplay(csi_trace,"'+tag+' %0d'+' %0d'*len(f)+'",'+ts+(','+','.join(f) if f else '')+');'
if mode=="fixed":
    rep("    initial begin\n        if(!$value$plusargs", '    integer csi_trace;\n    initial csi_trace=$fopen("csi04.trace","w");\n    always @(posedge clk)\n        '+log("M","reset gfx_req gfx_addr cpu_req 0 cpu_addr 3 0 grant owner complete_now done completed_owner rdata page_valid open_page refresh_pending refresh_row cpu_wait cpu_run refresh_overrun")+"\n    initial begin\n        if(!$value$plusargs")
    rep("if(y==0 || case_name==\"directed\")memory.mem[mi]=map_values[l*64+j];",
        "if(y==0 || case_name==\"directed\")begin memory.mem[mi]=map_values[l*64+j]; "+log("P","mi memory.mem[mi]")+" end")
    rep("for(j=0;j<n;j=j+1)if(kinds[j])memory.mem[words[j]]=data_word(logical_words[j]);",
        "for(j=0;j<n;j=j+1)if(kinds[j])begin memory.mem[words[j]]=data_word(logical_words[j]); "+log("P","words[j] memory.mem[words[j]]")+" end")
    rep("repeat(3)@(negedge clk);reset=0;wait(init_done);","repeat(3)@(negedge clk);reset=0;"+log("R","")+"wait(init_done);")
    rep("windows=windows+1;",log("D","cpu_done cpu_arrived cpu_issued")+"\n            windows=windows+1;")
    rep('$display("PASS: page layout',log("Z","windows")+"\n        "+'$display("PASS: page layout')
# Common fixture metadata and per-edge input/output observations.
rep("    integer csi_trace;", "    integer csi_trace;\n    always @(posedge clk)\n        "+log("G","reset start invalidate invalidate_art layer mbase abase atlas_tiles tile_count wide_q first_word last_word select_bg spr_valid spr_id spr_row spr_word page_bias spr_slots first_rows row_in atlas_in is_wide bg_busy bg_done bg_error bg_valid bg_art bg_addr peek_en peek_addr peek_valid peek_data peek_take early_offer prefetch_art_offer transition_boundary prepared_valid speculative blocked src_ready src_valid src_addr req_valid req_art req_addr req_ready rsp_valid rsp_art rsp_addr rsp_data dependency_stall art_valid art_data art_tile art_bank art_pos art_word cache.count cache.valid look.pending_valid look.pending_transition look.release_d")+"\n")
# Explicit window metadata before launch. Case code avoids string parsing
# 0 repeated400, 1 repeated800, 2 distinct400, 3 distinct800, 4 directed.
case_code='(case_name=="repeat-cpu400"?0:case_name=="repeat-cpu800"?1:case_name=="distinct-cpu400"?2:case_name=="distinct-cpu800"?3:4)'
rep("            for(tick=0;tick<1143;tick=tick+1)step(tick,1,1);",
    "            "+log("W",f"windows {case_code} period n bg_words WARM")+"\n            for(tick=0;tick<1143;tick=tick+1)step(tick,1,1);")
# Cutoff count includes edge 1143, just as original.
rep("saved_finish=retired==n?finish_tick:0;",
    "saved_finish=retired==n?finish_tick:0; "+log("K","saved_done saved_sprite bg_finish hits misses overlaps chains gfx_ticks cpu_ticks refresh_bus_ticks idle_ticks"))
if mode=="fixed":
    rep("saved_pending=cpu_done<cpu_arrived?1143-cpu_done*period:0;",
        "saved_pending=cpu_done<cpu_arrived?1143-cpu_done*period:0; "+log("F","saved_cpu max_cpu saved_pending cpu_arrived"))
# snapshot/restore is test-only: C saves its own map state at cutoff,
# then restores that state at the same boundary, not RTL-supplied data.
rep("cache.valid[31:0]=cutoff_valid;","cache.valid[31:0]=cutoff_valid; "+log("I",""))
rep("windows=windows+1;",log("L","accepted retired spr_sent art_count")+"\n            windows=windows+1;")
path.write_text(s)
