// =====================================================================
// noc_defs.vh : the "layout" file shared by every other file
//
// WHY THIS FILE EXISTS, WHEN const_init.hex ALREADY HOLDS CONSTANTS
//   const_init.hex  holds VALUES   (mesh width = 3, alpha = 2, ...).
//                   Values are read while the simulation RUNS, so they can
//                   be edited or changed over the bus at any time.
//   noc_defs.vh     holds LAYOUT   (the spike is 100 bits, dst_x sits in
//                   bits 7:4, register 0x06 is called ALPHA, ...).
//                   Layout is needed when the code is COMPILED, because it
//                   decides how wide every wire is. It can never change
//                   while the simulation runs.

//   Rule of thumb: if a number can change during a run, it belongs in the
//   hex file. 

//If it describes the shape of the design, it belongs here.
//   (Start values are NOT repeated here, so they can never disagree.)
//
// NAMING CONVENTION used in every file
//   UPPER_CASE      names that are fixed: macros from this file (`SPIKE_WIDTH)
//                   and module parameters (W, H)
//   lower_case      wires and registers (valid, slot, in_spike)
//   prefix cfg_     a setting coming out of the constants memory (cfg_width)
//   prefix st_      a read-only status value going into the constants memory
//   prefix in_ out_ spikes going into / coming out of the mesh
//   suffix _n       signal is active LOW (rst_n: 0 means "reset now")
//   suffix _HI _LO  top bit and bottom bit of a field, e.g. SPIKE_DST_X_HI
//   suffix _WIDTH   number of bits
//   prefix SPIKE_   something about the spike layout
//   prefix PORT_    a router port number
//   prefix ADDR_    a register address in the constants memory
//   prefix ADDR_STATUS_  address of a read-only status register
//
// HOW TO USE A NAME
//   `define NAME 5    creates the name (this file does that).
//   `NAME             uses it; the compiler pastes in 5. The backtick ` is
//                     required when USING a name, not when defining it.
// =====================================================================

`ifndef NOC_DEFS_VH             // if this file has not been included yet...
`define NOC_DEFS_VH             // ...mark it as included, so a second include does nothing

// ---------------------------------------------------------------------
// SPIKE LAYOUT: one spike is a single 100-bit register.
// Bit 0 is the lowest bit. For each field, _HI is its top bit and _LO its
// bottom bit. Example: destination x is bits 7 down to 4, so in Verilog
// spike[7:4] is dst_x.



// TODO : CONVERT TO STRUCTURE!!!!
//   bit 99..84  83..52     51..36   35..20   19..16  15..12  11..8   7..4    3..1     0
//       hop     gen cycle  id       data     src_y   src_x   dst_y   dst_x   in port  critical
// ---------------------------------------------------------------------
`define SPIKE_WIDTH          100   // total bits in one spike

`define SPIKE_CRITICAL_BIT   0     // bit 0 alone: 1 = critical spike, 0 = normal spike

`define SPIKE_IN_PORT_HI     3     // bits 3:1  - the port the spike entered through
`define SPIKE_IN_PORT_LO     1     //             (a port number, see PORT_ below)

`define SPIKE_DST_X_HI       7     // bits 7:4  - destination column (0..15)
`define SPIKE_DST_X_LO       4

`define SPIKE_DST_Y_HI       11    // bits 11:8 - destination row (0..15)
`define SPIKE_DST_Y_LO       8

`define SPIKE_SRC_X_HI       15    // bits 15:12 - source column (where it was created)
`define SPIKE_SRC_X_LO       12

`define SPIKE_SRC_Y_HI       19    // bits 19:16 - source row
`define SPIKE_SRC_Y_LO       16

`define SPIKE_DATA_HI        35    // bits 35:20 - the payload (16 bits of data)
`define SPIKE_DATA_LO        20

`define SPIKE_ID_HI          51    // bits 51:36 - spike number, used to follow one spike
`define SPIKE_ID_LO          36

`define SPIKE_GEN_CYCLE_HI   83    // bits 83:52 - clock cycle when the spike was created
`define SPIKE_GEN_CYCLE_LO   52    //              (latency = arrival cycle - this)

`define SPIKE_HOP_COUNT_HI   99    // bits 99:84 - how many router hops so far
`define SPIKE_HOP_COUNT_LO   84




// ---------------------------------------------------------------------
// PORT NUMBERS: the five connections of a router.
// 3'd4 means "a 3-bit number, written in decimal, value 4".
// ---------------------------------------------------------------------
`define PORT_NORTH           3'd0  // towards the row above (y - 1)
`define PORT_SOUTH           3'd1  // towards the row below (y + 1)
`define PORT_EAST            3'd2  // towards the column on the right (x + 1)
`define PORT_WEST            3'd3  // towards the column on the left  (x - 1)
`define PORT_LOCAL           3'd4  // where a spike is injected into the router

// ---------------------------------------------------------------------
// CONSTANTS MEMORY ADDRESSES: which register is which.
// 5'h0A means "a 5-bit number, written in hex, value 0A".
// The VALUES of these registers are in rtl/const_init.hex, line by line.
// The line number in that file is the address (first line = 0x00).
// ---------------------------------------------------------------------
`define ADDR_MESH_WIDTH        5'h00   // mesh width in routers
`define ADDR_MESH_HEIGHT       5'h01   // mesh height in routers
`define ADDR_VTH               5'h02   // hits a neuron needs before it fires
`define ADDR_INIT_PHEROMONE    5'h03   // starting pheromone of every path (Q0.16 fraction)
`define ADDR_PHEROMONE_DECAY   5'h04   // fraction removed when a path is not used (Q0.16)
`define ADDR_EVAP_PERIOD       5'h05   // evaporation period in ticks (1 = every unused tick)
`define ADDR_ALPHA             5'h06   // weight of the pheromone part of the route score
`define ADDR_BETA              5'h07   // weight of the free-space part of the route score
`define ADDR_KAPPA             5'h08   // how many times more a critical spike deposits
`define ADDR_WINDOW_LEN        5'h09   // length of the observation window in clocks
`define ADDR_PHERO_DEPOSIT     5'h0A   // pheromone added each time a spike uses a path (Q0.16)
`define ADDR_PHERO_MAX         5'h0B   // highest pheromone a path may reach (Q0.16)
`define ADDR_TRACE_ROUTER      5'h0C   // router number to trace
`define ADDR_TRACE_ENABLE      5'h0D   // 1 = tracing on
`define ADDR_RUN_CTRL          5'h0E   // run-control bits (reserved)
`define ADDR_ROUTE_ORDER       5'h0F   // 0 = fix X first, 1 = fix Y first




// Status registers: READ-ONLY, they show counters from other blocks.
`define ADDR_STATUS_GENERATED  5'h10   // spikes created so far
`define ADDR_STATUS_DELIVERED  5'h11   // spikes that arrived
`define ADDR_STATUS_DROPPED    5'h12   // spikes that were dropped
`define ADDR_STATUS_NORMAL_OK  5'h13   // normal spikes forwarded
`define ADDR_STATUS_CRIT_OK    5'h14   // critical spikes forwarded
`define ADDR_STATUS_EVAP_ELIG  5'h15   // decay events
`define ADDR_STATUS_CYCLE      5'h16   // clock cycle count

`endif                                 // end of the "include only once" block
