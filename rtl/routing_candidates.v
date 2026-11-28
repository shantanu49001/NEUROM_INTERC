module routing_candidates(
    input [3:0] position_x,
    input [3:0] position_y,
    input [3:0] destination_x,
    input [3:0] destination_y,

    output valid_north,
    output valid_east,
    output valid_south,
    output valid_west,
    output arrived
);

    assign arrived = (position_x == destination_x) &&
                     (position_y == destination_y);

    assign valid_north = !arrived && (destination_y < position_y);
    assign valid_east  = !arrived && (destination_x > position_x);
    assign valid_south = !arrived && (destination_y > position_y);
    assign valid_west  = !arrived && (destination_x < position_x);

endmodule