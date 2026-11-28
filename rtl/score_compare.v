module score_compare(
    input [31:0] score_north,
    input [31:0] score_east,
    input [31:0] score_south,
    input [31:0] score_west,

    input valid_north,
    input valid_east,
    input valid_south,
    input valid_west,

    output reg [1:0] output_port,
    output reg output_valid
);

    reg [31:0] max_score;

    always @(*) begin

        max_score = 0;
        output_port = 2'b00;
        output_valid = 0;

        if (valid_north) begin
            max_score = score_north;
            output_port = 2'b00;
            output_valid = 1;
        end

        if (valid_east && (!output_valid || score_east > max_score)) begin
            max_score = score_east;
            output_port = 2'b01;
            output_valid = 1;
        end

        if (valid_south && (!output_valid || score_south > max_score)) begin
            max_score = score_south;
            output_port = 2'b10;
            output_valid = 1;
        end

        if (valid_west && (!output_valid || score_west > max_score)) begin
            max_score = score_west;
            output_port = 2'b11;
            output_valid = 1;
        end

    end

endmodule