// =====================================================================
// simple_mesh.v : a W x H grid of routers. Each router holds ONE spike.
//
//   Router number = y*W + x.  For a 3x3 mesh:   0 1 2
//                                               3 4 5
//                                               6 7 8
//   * Every clock edge, each spike moves ONE router closer to its destination.
//   * When a spike is at its destination router it is "out" for one clock,
//     then it is removed at the next clock edge.
//   * A spike moves only if the next router is empty and nobody else with a
//     lower router number is moving into it this clock.
//   * A spike whose destination is outside the mesh never moves.
//
//   Buses carry one spike per router, side by side:
//     in_spike[99:0] is router 0, in_spike[199:100] is router 1, and so on.
// =====================================================================

`include "noc_defs.vh"                  // shared names: SPIKE_WIDTH, SPIKE_DST_X_HI, ...

module simple_mesh #(
    parameter W = 3,                    // routers per row
    parameter H = 3,                    // routers per column
    parameter R = W*H                   // total routers (do not change this one)
)(
    input  wire        clk,             // the clock
    input  wire        rst_n,           // reset, active LOW

    input  wire [4:0]  cfg_width,       // active mesh width  (from const_memory)
    input  wire [4:0]  cfg_height,      // active mesh height (from const_memory)
    input  wire        cfg_route_order, // 0 = X first, 1 = Y first (from const_memory)

    input  wire [R-1:0]            in_valid,     // 1 = offer a spike to this router
    input  wire [R*`SPIKE_WIDTH-1:0]   in_spike,     // the spikes being offered
    output reg  [R-1:0]            in_accepted,  // 1 = the offered spike was taken

    output reg  [R-1:0]            out_valid,    // 1 = spike has arrived at this router
    output reg  [R*`SPIKE_WIDTH-1:0]   out_spike     // the arrived spikes
);

    // ---------------- storage: one entry per router ----------------
    reg                valid    [0:R-1];    // 1 = this router holds a spike
    reg [`SPIKE_WIDTH-1:0] slot     [0:R-1];    // the spike held by this router

    // ---------------- notes made while deciding this clock ----------------
    reg                claimed  [0:R-1];    // 1 = a spike is moving INTO this router
    reg                moving   [0:R-1];    // 1 = the spike in this router moves OUT
    reg                leaving  [0:R-1];    // 1 = the spike in this router is removed (arrived earlier)
    reg [`SPIKE_WIDTH-1:0] incoming [0:R-1];    // the spike that is moving into this router

    integer r;                              // loop counter: which router we look at
    integer x;                              // column of router r
    integer y;                              // row of router r
    integer dst_x;                          // destination column of the spike
    integer dst_y;                          // destination row of the spike
    integer nxt;                           // router number the spike wants to move to
    reg [`SPIKE_WIDTH-1:0] sp;                  // a working copy of one spike

    // Everything happens at the rising clock edge (or at reset).
    always @(posedge clk or negedge rst_n) begin

        if (!rst_n) begin                                   // ---- RESET: empty everything
            for (r = 0; r < R; r = r + 1) begin
                valid[r] = 1'b0;                            // no spike in router r
                slot[r]  = {`SPIKE_WIDTH{1'b0}};                // spike register cleared
            end
            in_accepted = {R{1'b0}};                        // nothing accepted
            out_valid   = {R{1'b0}};                        // nothing arrived
            out_spike   = {(R*`SPIKE_WIDTH){1'b0}};             // arrived spikes cleared
        end

        else begin                                          // ---- NORMAL CLOCK EDGE

            // STEP 1: clear the notes from the last clock
            for (r = 0; r < R; r = r + 1) begin
                claimed[r]  = 1'b0;                         // nobody moving in yet
                moving[r]   = 1'b0;                         // nobody moving out yet
                leaving[r]  = 1'b0;                         // nobody removed yet
                incoming[r] = {`SPIKE_WIDTH{1'b0}};             // no incoming spike yet
            end

            // STEP 2: decide what every spike does (router 0 first, so lower numbers win)
            for (r = 0; r < R; r = r + 1) begin
                if (valid[r]) begin                         // only routers holding a spike
                    sp    = slot[r];                        // copy the spike to work on it
                    x     = r % W;                          // column = remainder of r / W
                    y     = r / W;                          // row = whole part of r / W
                    dst_x = sp[`SPIKE_DST_X_HI:`SPIKE_DST_X_LO];    // read destination x from the spike
                    dst_y = sp[`SPIKE_DST_Y_HI:`SPIKE_DST_Y_LO];    // read destination y from the spike

                    if (dst_x == x && dst_y == y) begin     // already at its destination?
                        leaving[r] = 1'b1;                  // yes: it was shown as "out", remove it now
                    end
                    else if (dst_x < cfg_width && dst_y < cfg_height) begin   // destination inside the mesh?

                        if (cfg_route_order == 1'b0) begin  // X first: fix the column, then the row
                            if      (dst_x > x) nxt = r + 1;   // destination is right: go east
                            else if (dst_x < x) nxt = r - 1;   // destination is left:  go west
                            else if (dst_y > y) nxt = r + W;   // same column, below: go south
                            else                nxt = r - W;   // same column, above: go north
                        end
                        else begin                          // Y first: fix the row, then the column
                            if      (dst_y > y) nxt = r + W;   // destination is below: go south
                            else if (dst_y < y) nxt = r - W;   // destination is above: go north
                            else if (dst_x > x) nxt = r + 1;   // same row, right: go east
                            else                nxt = r - 1;   // same row, left: go west
                        end

                        if (!valid[nxt] && !claimed[nxt]) begin   // next router empty and not taken?
                            claimed[nxt] = 1'b1;           // reserve it
                            moving[r]     = 1'b1;           // this spike will leave router r
                            sp[`SPIKE_HOP_COUNT_HI:`SPIKE_HOP_COUNT_LO] = sp[`SPIKE_HOP_COUNT_HI:`SPIKE_HOP_COUNT_LO] + 1;  // count one hop
                            incoming[nxt] = sp;            // remember the spike to place there
                        end
                        // otherwise the spike simply waits where it is
                    end
                end
            end

            // STEP 3: apply the decisions
            for (r = 0; r < R; r = r + 1) begin
                in_accepted[r] = 1'b0;                      // assume the offered spike is not taken
                if (claimed[r]) begin                       // a spike moves into this router
                    slot[r]  = incoming[r];                 // store it
                    valid[r] = 1'b1;                        // router now holds a spike
                end
                else if (valid[r]) begin                    // router held a spike before
                    if (leaving[r] || moving[r])            // it left or was removed
                        valid[r] = 1'b0;                    // router is now empty
                end
                else if (in_valid[r]) begin                 // router empty and a new spike is offered
                    slot[r]  = in_spike[r*`SPIKE_WIDTH +: `SPIKE_WIDTH];  // take bits for router r (see note below)
                    valid[r] = 1'b1;                        // router now holds it
                    in_accepted[r] = 1'b1;                  // tell the outside it was taken
                end
            end

            // STEP 4: show which spikes are now sitting at their destination
            for (r = 0; r < R; r = r + 1) begin
                x  = r % W;                                 // column of router r
                y  = r / W;                                 // row of router r
                sp = slot[r];                               // the spike held here (if any)
                out_valid[r] = valid[r] &&                  // router holds a spike AND
                               (sp[`SPIKE_DST_X_HI:`SPIKE_DST_X_LO] == x) &&   // its destination x is here AND
                               (sp[`SPIKE_DST_Y_HI:`SPIKE_DST_Y_LO] == y);     // its destination y is here
                out_spike[r*`SPIKE_WIDTH +: `SPIKE_WIDTH] = slot[r];  // copy the spike to the output bus
            end
        end
    end

    // NOTE on  bus[r*100 +: 100]  :  it means "100 bits, starting at bit r*100".
    // For r = 2 that is bits 299 down to 200. We need this form because the
    // bit range must have a fixed width in Verilog.

endmodule                                                   // end of the module