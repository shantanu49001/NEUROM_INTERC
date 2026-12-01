// =====================================================================
// tb_simple.v : sends spikes into a 3x3 mesh and watches them come out.
// The mesh size and the routing order are EDITED over the constants-memory bus.
//
//   router numbers:  0 1 2        coordinates (x,y):  (0,0) (1,0) (2,0)
//                    3 4 5                            (0,1) (1,1) (2,1)
//                    6 7 8                            (0,2) (1,2) (2,2)
//
//   Latency: a spike loaded at one clock edge and moved k times is visible at
//   its destination k edges later, so latency = number of hops if it never waits.
// =====================================================================
`timescale 1ns/1ps                      // time unit 1 ns
`include "noc_defs.vh"                  // shared names (SPIKE_WIDTH, SPIKE_DST_X_HI, ...)

module tb_simple;

    localparam W = 3;                   // mesh width used by this test
    localparam H = 3;                   // mesh height used by this test
    localparam R = 9;                   // number of routers = W*H

    // ---------------- clock and reset ----------------
    reg clk   = 1'b0;                   // clock, starts low
    reg rst_n = 1'b0;                   // reset starts active (low)
    always #5 clk = ~clk;               // flip every 5 ns -> 10 ns period
    integer cyc = 0;                    // counts clock edges
    always @(posedge clk) cyc <= cyc + 1;   // add 1 at every rising edge

    // ---------------- constants memory and its bus ----------------
    reg         we    = 1'b0;           // bus write enable
    reg  [4:0]  addr  = 5'd0;           // bus address
    reg  [31:0] wdata = 32'd0;          // bus write data
    wire [31:0] rdata;                  // bus read data
    wire [4:0]  cfg_width;              // mesh width setting
    wire [4:0]  cfg_height;             // mesh height setting
    wire        cfg_route_order;        // routing order setting
    integer n_gen = 0;                  // spikes this test has generated
    integer n_del = 0;                  // spikes this test has seen arrive

    const_memory cm (                   // place the constants memory
        .clk(clk), .rst_n(rst_n),       // clock and reset
        .we(we), .addr(addr), .wdata(wdata), .rdata(rdata),   // the bus
        .st_generated(n_gen), .st_delivered(n_del),           // status: our own counters
        .st_dropped(32'd0), .st_normal_ok(32'd0),             // unused status = 0
        .st_crit_ok(32'd0), .st_evap_elig(32'd0),             // unused status = 0
        .st_cycle(cyc),                 // status: clock count
        .cfg_width(cfg_width), .cfg_height(cfg_height),       // settings out to the mesh
        .cfg_route_order(cfg_route_order)
    );

    // ---------------- the mesh ----------------
    reg  [R-1:0]            in_valid = 0;    // which routers are offered a spike
    reg  [R*`SPIKE_WIDTH-1:0]   in_spike = 0;    // the spikes offered (100 bits each)
    wire [R-1:0]            in_accepted;     // which offers were taken
    wire [R-1:0]            out_valid;       // which routers have a spike at its destination
    wire [R*`SPIKE_WIDTH-1:0]   out_spike;       // those spikes

    simple_mesh #(.W(W), .H(H)) dut (        // place the mesh; "dut" = design under test
        .clk(clk), .rst_n(rst_n),            // clock and reset
        .cfg_width(cfg_width), .cfg_height(cfg_height),       // size from the memory
        .cfg_route_order(cfg_route_order),                    // routing order from the memory
        .in_valid(in_valid), .in_spike(in_spike), .in_accepted(in_accepted),   // spikes in
        .out_valid(out_valid), .out_spike(out_spike)          // spikes out
    );

    // ---------------- helpers ----------------
    integer errors  = 0;                // counts failed checks
    integer next_id = 0;                // spike number given to the next spike

    // check: prints PASS or FAIL (name holds up to 32 characters)
    task check;
        input cond;                     // 1 = test passed
        input [255:0] name;             // description text
        begin
            if (cond) $display("   PASS  %0s", name);          // print PASS
            else begin
                $display("   FAIL  %0s", name);                // print FAIL
                errors = errors + 1;                           // count it
            end
        end
    endtask

    // bus_write: write a setting into the constants memory
    task bus_write;
        input [4:0]  a;                 // address
        input [31:0] data;              // value
        begin
            @(negedge clk);             // wait for the clock to fall
            we = 1'b1; addr = a; wdata = data;     // present the write
            @(posedge clk); #1;         // memory stores it at this edge, then wait 1 ns
            we = 1'b0;                  // stop writing
        end
    endtask

    // bus_read: read a setting back
    task bus_read;
        input  [4:0]  a;                // address
        output [31:0] data;             // answer
        begin
            @(negedge clk);             // wait for the clock to fall
            addr = a;                   // present the address
            @(posedge clk); #1;         // memory looks it up, then wait 1 ns
            data = rdata;               // take the answer
        end
    endtask

    // put: offer one spike to router "r" (call it just after a clock edge)
    task put;
        input integer r;                // router to load
        input integer dx;               // destination x
        input integer dy;               // destination y
        input [15:0]  data;             // payload
        reg [`SPIKE_WIDTH-1:0] t;           // the spike being built
        begin
            t = {`SPIKE_WIDTH{1'b0}};                          // start with all zeros
            t[`SPIKE_DST_X_HI:`SPIKE_DST_X_LO] = dx;               // set destination x
            t[`SPIKE_DST_Y_HI:`SPIKE_DST_Y_LO] = dy;               // set destination y
            t[`SPIKE_SRC_X_HI:`SPIKE_SRC_X_LO] = r % W;            // set source x
            t[`SPIKE_SRC_Y_HI:`SPIKE_SRC_Y_LO] = r / W;            // set source y
            t[`SPIKE_DATA_HI:`SPIKE_DATA_LO] = data;             // set payload
            t[`SPIKE_ID_HI:`SPIKE_ID_LO]     = next_id;          // set spike number
            t[`SPIKE_GEN_CYCLE_HI:`SPIKE_GEN_CYCLE_LO]   = cyc;              // set creation time
            t[`SPIKE_IN_PORT_HI:`SPIKE_IN_PORT_LO] = `PORT_LOCAL;      // entered through the local port
            in_valid[r] = 1'b1;                            // offer it to router r
            in_spike[r*`SPIKE_WIDTH +: `SPIKE_WIDTH] = t;          // place it in router r's slice of the bus
            next_id = next_id + 1;                         // next spike gets the next number
            n_gen   = n_gen + 1;                           // count it as generated
        end
    endtask

    // go: let the clock edge take the offered spikes, then stop offering
    task go;
        begin
            @(posedge clk); #1;                            // the mesh takes the spikes at this edge
            if ((in_valid & ~in_accepted) != 0)            // offered but not taken?
                $display("   note: a spike was not accepted");
            in_valid = 0;                                  // stop offering
        end
    endtask

    // count_spikes: how many routers currently hold a spike
    function integer count_spikes;
        input dummy;                    // a function needs at least one input
        integer k;                      // loop counter
        begin
            count_spikes = 0;                              // start at zero
            for (k = 0; k < R; k = k + 1)                  // look at every router
                if (dut.valid[k]) count_spikes = count_spikes + 1;   // count the occupied ones
        end
    endfunction

    // ---------------- what we record about arrivals ----------------
    integer seen  [0:R-1];              // 1 = a spike arrived at this router
    integer ahops [0:R-1];              // its hop count
    integer alat  [0:R-1];              // its latency in clocks
    integer visit [0:R-1];              // 1 = some spike has been in this router
    reg [15:0] adata [0:R-1];           // its payload
    integer mr;                         // loop counter over routers
    integer my;                         // loop counter over rows
    integer mx;                         // loop counter over columns
    reg [`SPIKE_WIDTH-1:0] msp;             // one arrived spike
    reg [R-1:0] occ_view = 0;           // copy of "which routers hold a spike", so the waveform viewer can show it

    // new_test: clear the records and print a heading
    task new_test;
        input [255:0] name;             // heading text
        begin
            for (mr = 0; mr < R; mr = mr + 1) begin
                seen[mr]  = 0;          // nothing arrived yet
                ahops[mr] = -1;         // -1 = unknown
                alat[mr]  = -1;         // -1 = unknown
                visit[mr] = 0;          // no router visited yet
                adata[mr] = 0;          // no payload yet
            end
            $display("\n== %0s ==", name);                 // print the heading
        end
    endtask

    // ---------------- the monitor: runs at every falling clock edge ----------------
    always @(negedge clk) begin
        if (rst_n) begin                                   // ignore the reset period
            for (mr = 0; mr < R; mr = mr + 1) begin
                occ_view[mr] = dut.valid[mr];              // copy the occupancy bit for the waveform
                if (dut.valid[mr]) visit[mr] = 1;          // remember routers a spike has been in
                if (out_valid[mr]) begin                   // a spike is at its destination
                    msp = out_spike[mr*`SPIKE_WIDTH +: `SPIKE_WIDTH];       // pick router mr's spike off the bus
                    seen[mr]  = 1;                                  // note that it arrived
                    ahops[mr] = msp[`SPIKE_HOP_COUNT_HI:`SPIKE_HOP_COUNT_LO];         // note its hop count
                    alat[mr]  = cyc - msp[`SPIKE_GEN_CYCLE_HI:`SPIKE_GEN_CYCLE_LO] - 1;   // latency = now - creation - 1
                    adata[mr] = msp[`SPIKE_DATA_HI:`SPIKE_DATA_LO];       // note its payload
                    n_del = n_del + 1;                              // count the arrival
                    $display("t=%0d  OUT  router %0d (%0d,%0d)  data=%h  hops=%0d  latency=%0d",
                             cyc, mr, mr % W, mr / W, adata[mr], ahops[mr], alat[mr]);
                end
            end
            if (count_spikes(0) != 0) begin                // any spike inside the mesh?
                $write("t=%0d  mesh ", cyc);               // start the picture line
                for (my = 0; my < H; my = my + 1) begin    // each row
                    for (mx = 0; mx < W; mx = mx + 1)      // each column
                        $write("%s", dut.valid[my*W+mx] ? "*" : ".");   // * = spike here, . = empty
                    if (my < H-1) $write(" / ");           // row separator
                end
                $write("\n");                              // end of line
            end
        end
    end

    reg [31:0] d;                       // holds a value read over the bus

    // ---------------- the tests ----------------
    initial begin
        $dumpfile("tb_simple.vcd");     // name of the waveform file
        $dumpvars(0, tb_simple);        // record every signal into it
        repeat (2) @(posedge clk);      // two clock edges in reset
        #2 rst_n = 1'b1;                // release reset

        // ---- edit the constants: make the active mesh 3x3
        $display("== edit constants over the bus ==");
        bus_write(`ADDR_MESH_WIDTH, 3);        // width  = 3
        bus_write(`ADDR_MESH_HEIGHT, 3);       // height = 3
        bus_read(`ADDR_MESH_WIDTH, d);   check(d == 3, "WIDTH reads back 3");
        bus_read(`ADDR_MESH_HEIGHT, d);  check(d == 3, "HEIGHT reads back 3");
        check(cfg_width == 3 && cfg_height == 3, "mesh sees 3x3");

        // ---- T1: one spike, corner to corner, X first
        new_test("T1: (0,0) -> (2,2), X first");
        @(negedge clk); put(0, 2, 2, 16'hA5A5); go;        // load a spike at router 0
        repeat (10) @(negedge clk);                        // let it travel
        check(seen[8] == 1,                                   "T1: arrived at router 8");
        check(ahops[8] == 4 && alat[8] == 4,                  "T1: 4 hops, latency 4");
        check(adata[8] == 16'hA5A5,                           "T1: data unchanged");
        check(visit[1] && visit[2] && visit[5] && !visit[3],  "T1: path 0-1-2-5-8 (X first)");
        check(count_spikes(0) == 0,                           "T1: mesh empty again");

        // ---- T2: two spikes crossing in opposite directions
        new_test("T2: opposite corners at once");
        @(negedge clk); put(0, 2, 2, 16'h1111); put(8, 0, 0, 16'h2222); go;   // load two spikes
        repeat (10) @(negedge clk);
        check(seen[8] && ahops[8] == 4 && alat[8] == 4,       "T2: spike to r8, 4 hops");
        check(seen[0] && ahops[0] == 4 && alat[0] == 4,       "T2: spike to r0, 4 hops");
        check(adata[8] == 16'h1111 && adata[0] == 16'h2222,   "T2: data not mixed up");

        // ---- T3: both want router 4 at the same clock; the lower number wins
        new_test("T3: conflict for router 4");
        @(negedge clk); put(1, 1, 2, 16'hCCCC); put(3, 2, 1, 16'hDDDD); go;
        repeat (10) @(negedge clk);
        check(seen[7] && ahops[7] == 2 && alat[7] == 2,       "T3: C not delayed (latency 2)");
        check(seen[5] && ahops[5] == 2 && alat[5] == 4,       "T3: D waited 2 clocks (lat 4)");

        // ---- T4: edit the routing order to Y first, same trip as T1
        $display("\n== edit constants: ROUTE_ORDER = 1 (Y first) ==");
        bus_write(`ADDR_ROUTE_ORDER, 1);  // change the setting while running
        new_test("T4: (0,0) -> (2,2), Y first");
        @(negedge clk); put(0, 2, 2, 16'hB6B6); go;
        repeat (10) @(negedge clk);
        check(seen[8] && ahops[8] == 4 && alat[8] == 4,       "T4: 4 hops, latency 4");
        check(visit[3] && visit[6] && visit[7] && !visit[1],  "T4: path 0-3-6-7-8 (Y first)");

        // ---- T5: edit the mesh size to 2x2
        $display("\n== edit constants: 2x2 mesh, X first ==");
        bus_write(`ADDR_ROUTE_ORDER, 0);  // back to X first
        bus_write(`ADDR_MESH_WIDTH, 2);        // width  = 2
        bus_write(`ADDR_MESH_HEIGHT, 2);       // height = 2
        new_test("T5a: (0,0) -> (1,1) inside 2x2");
        @(negedge clk); put(0, 1, 1, 16'hE1E1); go;
        repeat (8) @(negedge clk);
        check(seen[4] && ahops[4] == 2 && alat[4] == 2,       "T5a: delivered to r4, 2 hops");
        new_test("T5b: (0,0) -> (2,2) outside 2x2");
        @(negedge clk); put(0, 2, 2, 16'hE2E2); go;
        repeat (8) @(negedge clk);
        check(seen[8] == 0 && dut.valid[0] == 1,              "T5b: never moves, stays at r0");

        // ---- status registers counted by this test
        bus_read(`ADDR_STATUS_GENERATED, d); check(d == 8,          "status: 8 spikes generated");
        bus_read(`ADDR_STATUS_DELIVERED, d); check(d == 7,          "status: 7 spikes delivered");

        if (errors == 0) $display("\nTB_SIMPLE: ALL PASSED");               // final verdict
        else             $display("\nTB_SIMPLE: FAILURES, %0d error(s)", errors);
        $finish;                        // stop the simulation
    end
endmodule