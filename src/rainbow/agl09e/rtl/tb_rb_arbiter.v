`timescale 1ns/1ps
module tb_rb_arbiter;
    reg clk=0, reset=1, ready=0, done=0;
    reg [2:0] req=0;
    wire [2:0] grant, owner;
    integer fd, rc, n, rq, rd, dn, rs, eg, eo;
    rb_arbiter dut(clk,reset,req,ready,done,grant,owner);
    initial begin
        #5 clk=1; #5 clk=0;
        fd=$fopen("arbiter-vectors.txt","r");
        if(fd==0) $fatal(1,"cannot open vectors");
        n=0;
        while (!$feof(fd)) begin
            rc=$fscanf(fd,"%d %d %d %d %d %d\n",rq,rd,dn,rs,eg,eo);
            if(rc==6) begin
                req=rq;ready=rd;done=dn;reset=rs;
                #4;
                if(grant !== eg[2:0]) $fatal(1,"grant mismatch vector %0d",n);
                #1 clk=1;
                #4;
                if(owner !== eo[2:0]) $fatal(1,"owner mismatch vector %0d",n);
                #1 clk=0;
                n=n+1;
            end else if(!$feof(fd)) $fatal(1,"malformed vector");
        end
        if(n!=16384) $fatal(1,"wrong test count");
        $display("PASS: %0d RTL vectors",n);
        $fclose(fd);$finish;
    end
endmodule
