module routing_unit(
    input [3:0] position_x,
    input [3:0] position_y,

    input [3:0] destination_x,
    input [3:0] destination_y,

    input [15:0] tau_north,
    input [15:0] tau_east,
    input [15:0] tau_south,
    input [15:0] tau_west,

    input [15:0] freespace_north,
    input [15:0] freespace_east,
    input [15:0] freespace_south,
    input [15:0] freespace_west,

    output [1:0] output_port,
    output output_valid,
    output arrived
);

    // legal directions towards destination
    wire valid_north;
    wire valid_east;
    wire valid_south;
    wire valid_west;

    // calculated routing score for each port
    wire [31:0] score_north;
    wire [31:0] score_east;
    wire [31:0] score_south;
    wire [31:0] score_west;


    // finds which directions can move the spike towards its destination
    routing_candidates candidates (
        .position_x(position_x),
        .position_y(position_y),
        .destination_x(destination_x),
        .destination_y(destination_y),

        .valid_north(valid_north),
        .valid_east(valid_east),
        .valid_south(valid_south),
        .valid_west(valid_west),

        .arrived(arrived)
    );


    // calculate score for NORTH port
    port_score north_score (
        .tau(tau_north),
        .freespace(freespace_north),
        .score(score_north)
    );

    // calculate score for EAST port
    port_score east_score (
        .tau(tau_east),
        .freespace(freespace_east),
        .score(score_east)
    );

    // calculate score for SOUTH port
    port_score south_score (
        .tau(tau_south),
        .freespace(freespace_south),
        .score(score_south)
    );

    // calculate score for WEST port
    port_score west_score (
        .tau(tau_west),
        .freespace(freespace_west),
        .score(score_west)
    );


    // choose highest scoring legal output port
    score_compare compare (
        .score_north(score_north),
        .score_east(score_east),
        .score_south(score_south),
        .score_west(score_west),

        .valid_north(valid_north),
        .valid_east(valid_east),
        .valid_south(valid_south),
        .valid_west(valid_west),

        .output_port(output_port),
        .output_valid(output_valid)
    );

endmodule