#!/usr/bin/env python3
"""Instrument temporary copies only. Original bench assertions remain active."""
from pathlib import Path
import sys
tb,bfm,out_tb,out_bfm=map(Path,sys.argv[1:])
s=tb.read_text()
ts="time'($realtime*1000.0)"
def replace(old,new):
    global s
    assert s.count(old)==1,old
    s=s.replace(old,new)
def log(tag,fields,indent=""):
    return indent+'$fdisplay(csi_trace,"'+tag+' %0d'+' %0d'*len(fields.split())+'",'+ts+(','+','.join(fields.split()) if fields else '')+');'
replace("    initial begin\n        if(!$value$plusargs", "    integer csi_trace;\n    initial csi_trace=$fopen(\"csi03.trace\",\"w\");\n    always @(posedge clk)\n        "+log("M","reset gfx_req gfx_addr cpu_req cpu_write cpu_addr cpu_lanes cpu_wdata grant owner complete_now done completed_owner rdata page_valid open_page refresh_pending refresh_row cpu_wait cpu_run refresh_overrun")+"\n    always @(posedge phi2)\n        "+log("U","4 reset cpu_active cpu_a cpu_pin_data cpu_vda cpu_vpa cpu_rwb cpu_select cpu_stall cpu_data_out")+"\n    always @(negedge phi2)\n        "+log("U","8 reset cpu_active cpu_a cpu_pin_data cpu_vda cpu_vpa cpu_rwb cpu_select cpu_stall cpu_data_out")+"\n    initial begin\n        if(!$value$plusargs")
replace("if(y==0 || case_name==\"directed\")memory.mem[mi]=map_values[l*64+j];",
        "if(y==0 || case_name==\"directed\")begin memory.mem[mi]=map_values[l*64+j]; "+log("P","mi memory.mem[mi]")+" end")
replace("for(j=0;j<n;j=j+1)if(kinds[j])memory.mem[words[j]]=data_word(logical_words[j]);",
        "for(j=0;j<n;j=j+1)if(kinds[j])begin memory.mem[words[j]]=data_word(logical_words[j]); "+log("P","words[j] memory.mem[words[j]]")+" end")
replace("memory.mem[18'h10000]=16'hdead;memory.mem[18'h10001]=16'hbeef;",
        "memory.mem[18'h10000]=16'hdead;memory.mem[18'h10001]=16'hbeef; "+log("P","18'h10000 16'hdead")+" "+log("P","18'h10001 16'hbeef"))
replace("run_enable=1;\n            for(tick", "run_enable=1; "+log("S","windows")+"\n            for(tick")
# Snapshot after original counter sampling, no delay. D is after drain.
fields="cpu.instructions cpu.loops cpu.reads cpu.writes cpu.data_reads cpu.total_cycles cpu.max_cycles cpu.pc cpu.acc cpu.e cpu.m cpu.xflag cpu.c cpu.z cpu.nflag max_grant max_retire line_retired"
replace("total_loops=total_loops+saved_loops;",log("C",fields)+"\n            total_loops=total_loops+saved_loops;")
replace("windows=windows+1;",log("D",fields+" memory.mem[18'h10000] memory.mem[18'h10001]")+"\n            windows=windows+1;")
replace("repeat(8)@(negedge clk);reset=0;wait(init_done);", "repeat(8)@(negedge clk);reset=0;"+log("R","")+"wait(init_done);")
replace('$display("PASS: real diagnostic',log("Z","windows cpu.lifetime_instructions cpu.lifetime_loops cpu.lifetime_reads cpu.lifetime_writes cpu.lifetime_max life_max_grant life_max_retire")+"\n        "+'$display("PASS: real diagnostic')
out_tb.write_text(s)
s=bfm.read_text()
old="#0.001;\n                        if(kind==0)"
assert s.count(old)==1
s=s.replace(old,"#0.001;\n                        $fdisplay(tb_cpu_program.csi_trace,\"T %0d %0d %0d %0d %0d %0d\","+ts+",addr,kind,value,result,cycles);\n                        if(kind==0)")
out_bfm.write_text(s)
