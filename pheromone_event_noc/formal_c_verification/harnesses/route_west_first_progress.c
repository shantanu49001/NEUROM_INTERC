
/*
 * Verify that the actual ACO route-selection implementation:
 *
 * 1. Selects a route when the router is not at the destination.
 * 2. Marks the selected route as valid.
 * 3. Selects a legal compass output port.
 * 4. Selects a neighbour inside the mesh.
 * 5. Reduces Manhattan distance to the destination by exactly one.
 * 6. Stores the correct neighbour as the cached route target.
 *
 * Mesh configuration:
 *       3 x 3 mesh
 *
 * Router and destination coordinates are symbolic inputs.
 * ESBMC explores all coordinate combinations permitted
 * by the assumptions.
 *
 * This harness calls the actual production functions:
 *   1. route_select_choose()
 *   2. route_neighbor_id()
 *
 */

// Include router structures and route-selection function declarations.
#include "route_select.h"

// Declares a function that generates arbitrary integer values for ESBMC.
extern int nondet_int(void);
extern unsigned int nondet_uint(void);
extern void __ESBMC_assume(_Bool);
extern void __ESBMC_assert(_Bool, const char *);
static int abs_int(int value)
{
    // Returns the positive value whether the input is positive or negative.
    return value < 0 ? -value : value;
}

int main(void)
{
    // C model initialisatin
    Router router = {0};
    QueueItem item = {0};
    GlobalConfig cfg = {0};

    // Generates the symbolic  coordinate of the current router.
    int rx = nondet_int();
    int ry = nondet_int();
    int dx = nondet_int();
    int dy = nondet_int();

    // Declares variables for distance calculations and neighbour ID.
    int before, after, next;

    // random-number-generator state.
    uint32_t rng = nondet_uint();

    // Declares a loop variable for initializing pheromone entries.
    int p;

    // esbmc assumption for 3x3 mesh.
    __ESBMC_assume(rx >= 0 && rx < 3);
    __ESBMC_assume(ry >= 0 && ry < 3);
    __ESBMC_assume(dx >= 0 && dx < 3);
    __ESBMC_assume(dy >= 0 && dy < 3);
    __ESBMC_assume(rx != dx || ry != dy);

    // Assigns the symbolic coordinate to the router.
    router.x = rx;
    router.y = ry;
    cfg.mesh_w = 3;
    cfg.mesh_h = 3;
    cfg.hop_limit = 64;
    cfg.alpha = 1.0;
    cfg.beta = 0.5;
    cfg.rho = 0.05;
    cfg.tau_min = 0.10;
    cfg.tau_max = 5.0;



    // router's unique ID from its coordinates=> c mocdel setip reqrmt
    router.id = router.y * cfg.mesh_w + router.x;

    for (p = 0; p < DIRECTION_COUNT; ++p)
    {
        // Sets the destination's pheromone value for this direction to 1.0.
        router.tau_table.entry[dy * cfg.mesh_w + dx][p].tau = 1.0;
        router.tau_table.entry[dy * cfg.mesh_w + dx][p].last_cycle = 0;
    }

    //  queue event as a spike.
    item.event.type = EVENT_SPIKE;
    item.event.src = router.id;
    item.event.dest = dy * cfg.mesh_w + dx;
    item.event.hops = 0;

    // Calculates the initial Manhattan distance to the destination.
    before = abs_int(router.x - dx) + abs_int(router.y - dy);

     //ALL ASSERTIONS CHECKED!
   
    // Calls the actual route selector and checks that it finds a route.
    __ESBMC_assert(
        //c model invoked function
        route_select_choose(&router, &item, &cfg, 0, &rng),
        "RT-C-01: a non-destination router obtains a route");
    // Verifies that the selected route is marked as valid.
    __ESBMC_assert(
        item.route_valid,
        "RT-C-01: selected route is marked valid");
    // Verifies that the selected output is one of the four compass ports.
    __ESBMC_assert(
        item.route_port >= PORT_NORTH && item.route_port <= PORT_WEST,
        "RT-C-01: selected output is a compass port");
    // Calculates the router ID of the neighbour in the selected direction.
    next = route_neighbor_id(&router, item.route_port, &cfg);
    // Checks that the selected neighbour exists inside the 3x3 mesh.
    __ESBMC_assert(
        next >= 0 && next < 9,
        "RT-C-01: selected neighbour remains inside the mesh");
    // Calculates the Manhattan distance from the selected neighbour to the destination.
    after = abs_int((next % 3) - dx) + abs_int((next / 3) - dy);
    // Verifies that the selected hop reduces Manhattan distance by exactly one.
    __ESBMC_assert(
        after == before - 1,
        "RT-C-01: actual selected minimal route reduces Manhattan distance");
    // Checks that the cached route target matches the calculated neighbour ID.
    __ESBMC_assert(
        item.route_target == next,
        "RT-C-01: cached target matches actual neighbour calculation");
    // Ends the verification harness.
    return 0;
}
