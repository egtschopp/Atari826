`timescale 1ns/1ps
module tb_rb_page_arbiter;
    reg clk=0, reset=1, ready=0, done=0, page_valid=0;
    reg [2:0] req=0;
    reg [8:0] open_page=0,cpu_page=0;
    wire [2:0] grant,owner,cpu_run;
    wire [3:0] cpu_wait;
    wire cpu_urgent,cpu_page_hit;
    wire [2:0] rr_grant,rr_owner,old_grant,old_owner;
    wire [3:0] rr_wait;
    wire [2:0] rr_run;
    wire rr_urgent,rr_hit;
    integer fd, rc, n, expected_count;
    integer rs,rq,rd,dn,pv,op,cp,eg,eo,ew,er,rg,ro;
    reg [8*256-1:0] vectors;
    reg [2:0] prev_owner;
    rb_page_arbiter dut(
        .clk(clk),.reset(reset),.req(req),.ready(ready),.done(done),
        .page_valid(page_valid),.open_page(open_page),.cpu_page(cpu_page),
        .grant(grant),.owner(owner),.cpu_wait(cpu_wait),.cpu_run(cpu_run),
        .cpu_urgent(cpu_urgent),.cpu_page_hit(cpu_page_hit));
    rb_page_arbiter #(.CPU_AGE_TICKS(0)) rr(
        .clk(clk),.reset(reset),.req(req),.ready(ready),.done(done),
        .page_valid(page_valid),.open_page(open_page),.cpu_page(cpu_page),
        .grant(rr_grant),.owner(rr_owner),.cpu_wait(rr_wait),.cpu_run(rr_run),
        .cpu_urgent(rr_urgent),.cpu_page_hit(rr_hit));
    rb_arbiter original(clk,reset,req,ready,done,old_grant,old_owner);
    always #25 clk=~clk;
    initial begin
        if (!$value$plusargs("VECTORS=%s", vectors))
            $fatal(1,"missing +VECTORS");
        if (!$value$plusargs("COUNT=%d",expected_count))
            $fatal(1,"missing +COUNT");
        if ($test$plusargs("WAVE")) begin
            $dumpfile("rainbow_page_arbiter.vcd");
            $dumpvars(0,tb_rb_page_arbiter);
        end
        fd=$fopen(vectors,"r");
        if (fd==0) $fatal(1,"cannot open %0s",vectors);
        n=0;
        // First posedge initializes all sequential state.
        while (!$feof(fd)) begin
            rc=$fscanf(fd,"%d %d %d %d %d %d %d %d %d %d %d %d %d\n",
                       rs,rq,rd,dn,pv,op,cp,eg,eo,ew,er,rg,ro);
            if (rc==13) begin
                @(negedge clk);
                reset=rs[0]; req=rq[2:0]; ready=rd[0]; done=dn[0];
                page_valid=pv[0]; open_page=op[8:0]; cpu_page=cp[8:0];
                #1;
                prev_owner=owner;
                if (grant !== eg[2:0])
                    $fatal(1,"vector %0d grant got %b expected %b",n,grant,eg[2:0]);
                if (rr_grant !== rg[2:0] || rr_grant !== old_grant)
                    $fatal(1,"vector %0d original/RR grant mismatch",n);
                if (cpu_page_hit !== (page_valid && open_page==cpu_page))
                    $fatal(1,"vector %0d page comparison mismatch",n);
                if (cpu_urgent !== (req[0] && cpu_wait>=4'd8))
                    $fatal(1,"vector %0d urgency mismatch",n);
                if (grant!=0 && (grant & (grant-3'd1))!=0)
                    $fatal(1,"vector %0d grant not one hot",n);
                if ((grant & ~req)!=0 || ((reset || !ready || prev_owner!=0) && grant!=0))
                    $fatal(1,"vector %0d invalid grant",n);
                if (!reset && ready && prev_owner==0 && req[2] && grant!==3'b100)
                    $fatal(1,"vector %0d refresh priority failure",n);
                @(posedge clk); #1;
                if (owner !== eo[2:0] || cpu_wait !== ew[3:0] || cpu_run !== er[2:0])
                    $fatal(1,"vector %0d state got %b/%d/%d expected %b/%d/%d",
                           n,owner,cpu_wait,cpu_run,eo[2:0],ew,er);
                if (rr_owner !== ro[2:0] || rr_owner !== old_owner || rr_wait!==4'd0)
                    $fatal(1,"vector %0d original/RR state mismatch",n);
                if (!reset && prev_owner!=0 && !done && owner!==prev_owner)
                    $fatal(1,"vector %0d current owner preempted",n);
                if (cpu_wait>8 || cpu_run>4)
                    $fatal(1,"vector %0d counter saturation failure",n);
                n=n+1;
            end else if (!$feof(fd)) $fatal(1,"malformed vector %0d",n);
        end
        if (n!=expected_count) $fatal(1,"read %0d, expected %0d vectors",n,expected_count);
        $display("PASS: %0d page-aware RTL vectors and original round-robin comparisons",n);
        $fclose(fd);
        $finish;
    end
endmodule
