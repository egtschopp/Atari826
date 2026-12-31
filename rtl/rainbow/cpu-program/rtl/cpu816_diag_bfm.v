`timescale 1ns/1ps
// Qualification-only executable subset, NOT a general 65C816 RTL core.
// Fetch every opcode/operand via real PHI2/RDY byte-bus transactions.
// WDC instruction operation table: native long data accesses 6 cycles;
// 16-bit immediate 3, implied 2, REP 3, native taken branch 3.
// No reset sequence, interrupt/ABORT, BE or MLB modeling.
module cpu816_diag_bfm(
    input wire phi2,reset,run_enable,
    input wire rdy_low,data_oe,
    input wire [7:0] data_out,
    output reg [15:0] a=0,
    output reg [7:0] pin_data=0,
    output reg vda=0,vpa=0,rwb=1,dram_select=0,
    output reg active=0
);
    reg [15:0] pc,acc;
    reg e,m,xflag,c,z,nflag;
    reg [7:0] opcode,b0,b1,b2,discard;
    reg [23:0] ea;
    integer instructions=0,loops=0,reads=0,writes=0,idles=0,total_cycles=0,max_cycles=0;
    integer fetches=0,data_reads=0;
    integer lifetime_reads=0,lifetime_writes=0,lifetime_instructions=0,lifetime_loops=0,lifetime_max=0;
    task bus_cycle;
        input [23:0] addr;
        input integer kind; // 0 invalid/internal, 1 opcode, 2 operand, 3 data read, 4 write
        input [7:0] value;
        output [7:0] result;
        integer cycles;
        begin
            // Caller arrives during PHI2 low, after previous falling edge.
            if(phi2!==0)$fatal(1,"CPU launch not low");
            a=addr[15:0];pin_data=addr[23:16];dram_select=kind!=0;
            vda=(kind==1||kind==3||kind==4);vpa=(kind==1||kind==2);rwb=kind!=4;
            cycles=0; result=0;
            begin: wait_cycle
                forever begin
                    @(posedge phi2);#20;
                    pin_data=kind==4?value:8'hff;
                    #40;
                    if(kind==0&&(rdy_low||data_oe))$fatal(1,"invalid CPU cycle stalled");
                    if((rdy_low||kind==4)&&data_oe)$fatal(1,"CPU data bus contention");
                    if(kind!=0&&kind!=4&&!rdy_low)begin
                        if(!data_oe||(^data_out===1'bx))$fatal(1,"missing CPU read");
                        result=data_out;
                    end
                    @(negedge phi2);cycles=cycles+1;total_cycles=total_cycles+1;
                    if(!rdy_low)begin
                        #0.001;
                        if(kind==0)idles=idles+1;
                        else begin
                            if(cycles>max_cycles)max_cycles=cycles;
                            if(cycles>lifetime_max)lifetime_max=cycles;
                            if(kind==4)begin writes=writes+1;lifetime_writes=lifetime_writes+1;end
                            else begin
                                reads=reads+1;lifetime_reads=lifetime_reads+1;
                                if(kind==3)data_reads=data_reads+1;else fetches=fetches+1;
                            end
                        end
                        vpa=0;vda=0;dram_select=0;
                        disable wait_cycle;
                    end
                    #0.001;pin_data=addr[23:16];
                    if(cycles>=12)$fatal(1,"CPU 12-clock budget exceeded addr=%h kind=%0d",addr,kind);
                end
            end
        end
    endtask
    task fetch;
        input integer kind;
        output [7:0] value;
        begin bus_cycle({8'b0,pc},kind,0,value);pc=pc+1'b1;end
    endtask
    task internal_cycle;
        begin bus_cycle({8'b0,pc},0,0,discard);end
    endtask
    task execute;
        begin
            fetch(1,opcode);
            case(opcode)
                8'h18: begin c=0;internal_cycle;end
                8'hfb: begin {e,c}={c,e};if(e)begin m=1;xflag=1;end internal_cycle;end
                8'hc2: begin fetch(2,b0);if(!e)begin if(b0[5])m=0;if(b0[4])xflag=0;end internal_cycle;end
                8'ha9,8'h49,8'hc9:begin
                    if(e||m||xflag)$fatal(1,"not native 16-bit diagnostic");
                    fetch(2,b0);fetch(2,b1);
                    case(opcode)
                        8'ha9:begin acc={b1,b0};z=acc==0;nflag=acc[15];end
                        8'h49:begin acc=acc^{b1,b0};z=acc==0;nflag=acc[15];end
                        8'hc9:begin z=acc=={b1,b0};c=acc>={b1,b0};nflag=((acc-{b1,b0})&16'h8000)!=0;end
                    endcase
                end
                8'haf,8'h8f:begin
                    if(e||m||xflag)$fatal(1,"not native 16-bit diagnostic");
                    fetch(2,b0);fetch(2,b1);fetch(2,b2);ea={b2,b1,b0};
                    if(ea!=24'h020000&&ea!=24'h020002)$fatal(1,"unexpected data address %h",ea);
                    if(opcode==8'haf)begin
                        bus_cycle(ea,3,0,b0);bus_cycle(ea+1,3,0,b1);
                        acc={b1,b0};z=acc==0;nflag=acc[15];
                        if((ea==24'h020000&&acc!==16'h1234)||(ea==24'h020002&&acc!==16'hb76e))
                            $fatal(1,"diagnostic readback %h %h",ea,acc);
                    end else begin
                        bus_cycle(ea,4,acc[7:0],discard);bus_cycle(ea+1,4,acc[15:8],discard);
                    end
                end
                8'hd0,8'h80:begin
                    fetch(2,b0);
                    if(opcode==8'h80||!z)begin
                        internal_cycle;pc=pc+{{8{b0[7]}},b0};
                        if(opcode==8'h80)begin
                            if(pc!=16'he004||acc!==16'hb76e||!z)$fatal(1,"loop state");
                            loops=loops+1;lifetime_loops=lifetime_loops+1;
                        end
                    end
                end
                default:$fatal(1,"unsupported/fail opcode %h at %h",opcode,pc-1);
            endcase
            instructions=instructions+1;lifetime_instructions=lifetime_instructions+1;
        end
    endtask
    initial begin
        wait(!reset);
        forever begin
            wait(run_enable);
            @(negedge phi2);#0.001;
            active=1;
            // Independent window starts at same architectural state.
            pc=16'he000;acc=0;e=1;m=1;xflag=1;c=0;z=0;nflag=0;
            instructions=0;loops=0;reads=0;writes=0;idles=0;total_cycles=0;max_cycles=0;fetches=0;data_reads=0;
            while(run_enable)execute;
            active=0;
        end
    end
endmodule
