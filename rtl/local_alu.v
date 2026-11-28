module local_alu(
    input [15:0] tau,
    input [15:0] freespace,
    input [15:0] pheromone_decay,
    input [15:0] deposit_amount,

    output [31:0] score,
    output [15:0] decayed_tau,
    output [15:0] deposited_tau
);

    // temporary constants until Alpha and Beta are fixed through simulation
    parameter [3:0] ALPHA = 4'd1;
    parameter [3:0] BETA  = 4'd1;

    wire [31:0] decay_product;
    wire [16:0] deposit_sum;


    // routing score = Alpha*Tau + Beta*FreeSpace
    assign score = (ALPHA * tau) + (BETA * freespace);


    // pheromone evaporation/decay
    assign decay_product = tau * pheromone_decay;

    // Q0.16 * Q0.16 gives a 32-bit product
    // divide by 2^16 to return the result to Q0.16
    assign decayed_tau = decay_product[31:16];


    // pheromone reinforcement/deposit
    assign deposit_sum = tau + deposit_amount;

    // saturate at maximum value instead of allowing overflow
    assign deposited_tau = deposit_sum[16] ?
                           16'hFFFF :
                           deposit_sum[15:0];

endmodule