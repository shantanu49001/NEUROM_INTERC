module vth_counter #(
    parameter COUNTER_WIDTH = 8,
    parameter VTH = 8'd4
)(
    input clk,
    input reset,
    input spike_received,
    input clear,

    output reg [COUNTER_WIDTH-1:0] count,
    output threshold_reached
);

    assign threshold_reached = (count >= VTH);

    always @(posedge clk or posedge reset) begin

        if (reset) begin
            count <= 0;
        end

        else if (clear) begin
            count <= 0;
        end

        else if (spike_received) begin
            count <= count + 1;
        end

    end

endmodule