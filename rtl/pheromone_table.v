module pheromone_table #(
    parameter TABLE_SIZE = 16
)(
    input clk,
    input reset,

    input [3:0] read_address,
    input [3:0] write_address,

    input [15:0] tau_in,
    input write_en,

    output [15:0] tau_out
);

    reg [15:0] pheromone_mem [0:TABLE_SIZE-1];
    integer i;

    assign tau_out = pheromone_mem[read_address];

    always @(posedge clk or posedge reset) begin
        if (reset) begin
            for (i = 0; i < TABLE_SIZE; i = i + 1) begin
                pheromone_mem[i] <= 0;
            end
        end
        else if (write_en) begin
            pheromone_mem[write_address] <= tau_in;
        end
    end

endmodule