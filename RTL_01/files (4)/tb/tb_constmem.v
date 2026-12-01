// =====================================================================
// tb_constmem.v : test of the constants memory
// A "testbench" is a Verilog file that drives a design and checks its answers.
// It is not hardware; it only runs in the simulator.
// =====================================================================
`timescale 1ns/1ps                      // time unit = 1 ns, precision = 1 ps
`include "noc_defs.vh"                  // shared names (ADDR_ALPHA, ...)

module tb_constmem;                     // a testbench has no ports

    reg clk   = 1'b0;                   // clock, starts low
    reg rst_n = 1'b0;                   // reset starts ACTIVE (low)
    always #5 clk = ~clk;               // flip the clock every 5 ns -> 10 ns period

    reg         we    = 1'b0;           // write enable, driven by this test
    reg  [4:0]  addr  = 5'd0;           // register address, driven by this test
    reg  [31:0] wdata = 32'd0;          // data to write, driven by this test
    wire [31:0] rdata;                  // data read back, driven by the memory
    reg  [31:0] st_cycle = 32'd77;      // a fake status value to read back
    wire [15:0] cfg_alpha;              // memory output we want to look at
    wire        cfg_route_order;        // memory output we want to look at
    wire [4:0]  cfg_width;              // memory output we want to look at

    const_memory dut (                  // place the memory; "dut" = design under test
        .clk(clk), .rst_n(rst_n),       // connect clock and reset
        .we(we), .addr(addr), .wdata(wdata), .rdata(rdata),   // connect the bus
        .st_generated(32'd0), .st_delivered(32'd0), .st_dropped(32'd0),   // unused status = 0
        .st_normal_ok(32'd0), .st_crit_ok(32'd0), .st_evap_elig(32'd0),   // unused status = 0
        .st_cycle(st_cycle),            // fake cycle count
        .cfg_alpha(cfg_alpha),          // watch alpha
        .cfg_route_order(cfg_route_order),   // watch route order
        .cfg_width(cfg_width)           // watch width
    );                                  // (outputs we do not name are left unconnected)

    integer errors = 0;                 // counts failed checks
    reg [31:0] d;                       // holds a value read from the memory

    // check: prints PASS or FAIL. "name" holds up to 32 characters of text.
    task check;
        input cond;                     // 1 = test passed
        input [255:0] name;             // description text
        begin
            if (cond) $display("   PASS  %0s", name);                       // print PASS line
            else begin
                $display("   FAIL  %0s", name);                             // print FAIL line
                errors = errors + 1;                                        // count the failure
            end
        end
    endtask

    // bus_write: write one value over the bus
    task bus_write;
        input [4:0]  a;                 // address to write
        input [31:0] data;              // value to write
        begin
            @(negedge clk);             // wait for the clock to fall (safe time to change inputs)
            we = 1'b1; addr = a; wdata = data;   // present the write
            @(posedge clk);             // the memory stores it at this rising edge
            #1;                         // wait 1 ns so the new value has settled
            we = 1'b0;                  // stop writing
        end
    endtask

    // bus_read: read one value over the bus
    task bus_read;
        input  [4:0]  a;                // address to read
        output [31:0] data;             // where to put the answer
        begin
            @(negedge clk);             // wait for the clock to fall
            addr = a;                   // present the address
            @(posedge clk);             // the memory looks it up at this edge
            #1;                         // wait 1 ns for rdata to update
            data = rdata;               // take the answer
        end
    endtask

    initial begin                       // the main test sequence runs once
        repeat (2) @(posedge clk);      // let two clock edges pass while in reset
        #2 rst_n = 1'b1;                // release reset

        $display("== start values come from the hex file ==");
        bus_read(`ADDR_MESH_WIDTH, d);          check(d == 32'd3,    "WIDTH start value is 3");
        bus_read(`ADDR_INIT_PHEROMONE, d); check(d == 32'h8000, "INIT_PHEROMONE is 0x8000");
        bus_read(`ADDR_ALPHA, d);          check(d == 32'd2,    "ALPHA is 2");
        bus_read(`ADDR_WINDOW_LEN, d);     check(d == 32'd10,   "WINDOW_LEN is 10");

        $display("== a write changes the register and the output wire ==");
        bus_write(`ADDR_ALPHA, 32'h1234);                                  // write 0x1234 to ALPHA
        bus_read(`ADDR_ALPHA, d);          check(d == 32'h1234, "ALPHA reads back 0x1234");
        check(cfg_alpha == 16'h1234,                          "cfg_alpha wire follows");
        bus_write(`ADDR_ROUTE_ORDER, 32'd1);                               // set route order to 1
        check(cfg_route_order == 1'b1,                        "route order is now 1");
        bus_write(`ADDR_MESH_WIDTH, 32'd3);                                     // set width to 3
        check(cfg_width == 5'd3,                              "cfg_width is now 3");

        $display("== status registers are read-only ==");
        bus_read(`ADDR_STATUS_CYCLE, d);       check(d == 32'd77,   "status reads 77");
        bus_write(`ADDR_STATUS_CYCLE, 32'd5);                                  // try to overwrite it
        bus_read(`ADDR_STATUS_CYCLE, d);       check(d == 32'd77,   "write to status is ignored");

        $display("== unused address ==");
        bus_write(5'h1F, 32'hDEAD);                                      // write to an unused address
        bus_read(5'h1F, d);              check(d == 32'd0,    "unused address reads 0");

        $display("== reset restores the start values ==");
        @(negedge clk); rst_n = 1'b0;   // drive reset active
        @(posedge clk); #2; rst_n = 1'b1;    // hold one edge, then release
        bus_read(`ADDR_ALPHA, d);          check(d == 32'd2,    "ALPHA back to 2");
        check(cfg_route_order == 1'b0,                        "route order back to 0");

        if (errors == 0) $display("\nTB_CONSTMEM: ALL PASSED");           // final verdict
        else             $display("\nTB_CONSTMEM: FAILURES, %0d error(s)", errors);
        $finish;                        // stop the simulation
    end
endmodule