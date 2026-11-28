module spike_array #(
    parameter SPIKE_WIDTH = 18
)(
    input clk,
    input reset,

    input [SPIKE_WIDTH-1:0] spike_in,
    input [1:0] input_port,
    input write_en,

    input [1:0] read_port,

    output reg [SPIKE_WIDTH-1:0] spike_out,

    output reg valid_north,
    output reg valid_east,
    output reg valid_south,
    output reg valid_west
);

    reg [SPIKE_WIDTH-1:0] spike_memory [0:3];

    always @(posedge clk or posedge reset) begin

        if (reset) begin
            valid_north <= 0;
            valid_east <= 0;
            valid_south <= 0;
            valid_west <= 0;
        end

        else if (write_en) begin

            spike_memory[input_port] <= spike_in;

            case (input_port)

                2'b00: valid_north <= 1;
                2'b01: valid_east <= 1;
                2'b10: valid_south <= 1;
                2'b11: valid_west <= 1;

            endcase
        end
    end

    always @(*) begin
        spike_out = spike_memory[read_port];
    end

endmodule