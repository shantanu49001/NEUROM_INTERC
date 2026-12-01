// =====================================================================
// const_memory.v : a small memory of 16 settings that you can edit while
//                  the simulation runs
//
// WHAT IT DOES, IN FOUR LINES
//   1. At reset it loads 16 start values from rtl/const_init.hex.
//   2. Other blocks read the settings from the cfg_* output wires.
//   3. You can change a setting by writing to it over the bus.
//   4. You can read any setting, or a status value, back over the bus.
//
// VERILOG WORDS USED IN THIS FILE (quick guide)
//   module ... endmodule   one block of hardware, with a name and ports
//   input / output         a connection going into / out of the block
//   wire                   a plain connection, it has no memory of its own
//   reg                    a place that HOLDS a value (like a variable)
//   always @(posedge clk)  "do this at every rising edge of the clock"
//   <=                     "store this value just after the clock edge"
//   assign a = b;          a permanent connection: a always equals b
//   if / else / case       choose what to do
//   for                    repeat something several times
//   initial                runs ONCE, at the very start of the simulation
//   `include               paste in another file
//   `NAME                  use a name defined in noc_defs.vh
//   5'd16                  a 5-bit number written in decimal, value 16
//   32'd0                  a 32-bit number, written in decimal, value 0
//
// ADDRESS MAP
//   0x00 - 0x0F   16 settings you can read AND write
//   0x10 - 0x16    7 status values you can only read
//   anything else  reads as 0, writes are ignored
//
// BUS RULES (how to talk to this block)
//   WRITE : before a clock edge set  we = 1, addr, wdata.
//           The value is stored AT that edge.
//   READ  : before a clock edge set  addr.
//           The answer is on rdata just AFTER that edge (one clock delay).
//           If a read and a write hit the same edge, the read gets the OLD value.
// =====================================================================

`include "noc_defs.vh"          // paste in the shared names: ADDR_STATUS_CYCLE, ...

module const_memory #(          // start of the block; its name is const_memory
    // A parameter is a setting of the block itself, fixed when it is placed.
    // This one is the path of the file holding the start values.
    // The path is counted from the folder where you START the simulator,
    // which is why you must start it from inside the noc_easy folder.
    parameter INIT_FILE = "rtl/const_init.hex"
)(                              // the list of ports (connections) follows
    input  wire        clk,     // the clock: a signal that goes 0,1,0,1... all the time
    input  wire        rst_n,   // reset: 0 means "reset now", 1 means "normal" (_n = active low)

    // ---- the bus: how you read and write the memory ----
    input  wire        we,      // write enable: 1 = store wdata at the next clock edge
    input  wire [4:0]  addr,    // which register: 5 bits, so 0 to 31
    input  wire [31:0] wdata,   // the value to store: 32 bits
    output reg  [31:0] rdata,   // the value read back: 32 bits ("reg" because it holds a value)

    // ---- read-only status values, fed in from other blocks ----
    // These are not stored here. They are just connected through when read.
    input  wire [31:0] st_generated,   // status 0x10: how many spikes were created
    input  wire [31:0] st_delivered,   // status 0x11: how many spikes arrived
    input  wire [31:0] st_dropped,     // status 0x12: how many spikes were dropped
    input  wire [31:0] st_normal_ok,   // status 0x13: normal spikes forwarded
    input  wire [31:0] st_crit_ok,     // status 0x14: critical spikes forwarded
    input  wire [31:0] st_evap_elig,   // status 0x15: decay events
    input  wire [31:0] st_cycle,       // status 0x16: clock cycle count

    // ---- the settings going out ----
    // One output per register. [4:0] means 5 bits, [15:0] means 16 bits, and so on.
    output wire [4:0]  cfg_width,              // 0x00  mesh width in routers
    output wire [4:0]  cfg_height,             // 0x01  mesh height in routers
    output wire [15:0] cfg_vth,                // 0x02  hits a neuron needs before it fires
    output wire [15:0] cfg_initial_pheromone,  // 0x03  starting pheromone (fraction x 65536)
    output wire [15:0] cfg_pheromone_decay,    // 0x04  decay fraction (x 65536)
    output wire [15:0] cfg_evaporation_period, // 0x05  evaporation period in ticks
    output wire [15:0] cfg_alpha,              // 0x06  weight of the pheromone score
    output wire [15:0] cfg_beta,               // 0x07  weight of the free-space score
    output wire [3:0]  cfg_kappa,              // 0x08  critical-spike deposit multiplier
    output wire [31:0] cfg_window_len,         // 0x09  observation window in clocks
    output wire [15:0] cfg_phero_deposit,      // 0x0A  pheromone added per use (x 65536)
    output wire [15:0] cfg_phero_max,          // 0x0B  pheromone ceiling (x 65536)
    output wire [15:0] cfg_trace_router,       // 0x0C  router to trace
    output wire        cfg_trace_enable,       // 0x0D  1 = trace on
    output wire [1:0]  cfg_run_ctrl,           // 0x0E  run-control bits
    output wire        cfg_route_order         // 0x0F  0 = X first, 1 = Y first
);                              // end of the port list

    // ---------------- storage ----------------
    // "reg [31:0] mem [0:15]" = 16 boxes (numbered 0 to 15), each box 32 bits wide.
    reg [31:0] mem      [0:15]; // the LIVE settings. A bus write changes these.
    reg [31:0] init_mem [0:15]; // the START values, loaded once from the hex file.
                                // Reset copies init_mem into mem.
    integer i;                  // a counter for the "for" loops below (a whole number)

    // ---------------- loading the start values ----------------
    initial begin                       // runs once, at time 0
        for (i = 0; i < 16; i = i + 1)  // repeat for i = 0, 1, 2 ... 15
            init_mem[i] = 32'd0;        // first put 0 in every box
        $readmemh(INIT_FILE, init_mem); // then read the hex file: line 1 goes into box 0,
                                        // line 2 into box 1, and so on
    end                                 // (lines missing from the file leave their box at 0)

    // ---------------- WRITE side ----------------
    // This block wakes up at every rising clock edge, and also the moment
    // rst_n drops to 0 (that makes the reset work without waiting for a clock).
    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin                       // "!" means NOT: runs when rst_n is 0 (reset active)
            for (i = 0; i < 16; i = i + 1)      // go through all 16 boxes
                mem[i] <= init_mem[i];          // restore each one to its start value
        end
        else if (we && addr < 5'd16) begin      // a write was requested AND the address is 0..15
            mem[addr] <= wdata;                 // store the new value in the box numbered "addr"
        end                                     // (addresses 16 and up fail the test, so the
    end                                         //  status registers can never be overwritten)

    // ---------------- READ side ----------------
    // Wakes up at every rising clock edge. The answer appears just after the edge.
    always @(posedge clk) begin
        if (addr < 5'd16)                       // address 0..15: a normal setting
            rdata <= mem[addr];                 // give back what is stored in that box
        else begin                              // address 16 or more
            case (addr)                         // look at the address and pick a status input
                `ADDR_STATUS_GENERATED: rdata <= st_generated;  // 0x10: spikes created
                `ADDR_STATUS_DELIVERED: rdata <= st_delivered;  // 0x11: spikes arrived
                `ADDR_STATUS_DROPPED:   rdata <= st_dropped;    // 0x12: spikes dropped
                `ADDR_STATUS_NORMAL_OK: rdata <= st_normal_ok;  // 0x13: normal forwards
                `ADDR_STATUS_CRIT_OK:   rdata <= st_crit_ok;    // 0x14: critical forwards
                `ADDR_STATUS_EVAP_ELIG: rdata <= st_evap_elig;  // 0x15: decay events
                `ADDR_STATUS_CYCLE:     rdata <= st_cycle;      // 0x16: clock count
                default:                rdata <= 32'd0;         // any other address reads 0
            endcase                             // end of the case
        end
    end

    // ---------------- sending the settings out ----------------
    // "assign" is a permanent connection. The moment mem changes, the output changes.
    // A memory box is 32 bits but most outputs are narrower. When a wide value is
    // assigned to a narrower wire, only the LOWEST bits are kept and the upper
    // bits are dropped. That is intended here.
    assign cfg_width              = mem[0];   // lowest 5 bits of box 0
    assign cfg_height             = mem[1];   // lowest 5 bits of box 1
    assign cfg_vth                = mem[2];   // lowest 16 bits of box 2
    assign cfg_initial_pheromone  = mem[3];   // lowest 16 bits of box 3
    assign cfg_pheromone_decay    = mem[4];   // lowest 16 bits of box 4
    assign cfg_evaporation_period = mem[5];   // lowest 16 bits of box 5
    assign cfg_alpha              = mem[6];   // lowest 16 bits of box 6
    assign cfg_beta               = mem[7];   // lowest 16 bits of box 7
    assign cfg_kappa              = mem[8];   // lowest 4 bits of box 8
    assign cfg_window_len         = mem[9];   // all 32 bits of box 9
    assign cfg_phero_deposit      = mem[10];  // lowest 16 bits of box 10
    assign cfg_phero_max          = mem[11];  // lowest 16 bits of box 11
    assign cfg_trace_router       = mem[12];  // lowest 16 bits of box 12
    assign cfg_trace_enable       = mem[13];  // lowest bit of box 13
    assign cfg_run_ctrl           = mem[14];  // lowest 2 bits of box 14
    assign cfg_route_order        = mem[15];  // lowest bit of box 15

endmodule                                     // end of the block