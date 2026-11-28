module port_score(
    input [15:0] tau,
    input [15:0] freespace,
    output [31:0] score
);

    parameter [3:0] ALPHA = 4'd1;   // temporary
    parameter [3:0] BETA  = 4'd1;   // temporary

    assign score = (ALPHA * tau) + (BETA * freespace);

endmodule