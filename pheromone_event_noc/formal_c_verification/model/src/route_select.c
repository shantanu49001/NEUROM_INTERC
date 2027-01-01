/* Choose a legal next-hop port using the router's pheromone table.
router.c for the head event of each non-empty input VC.
 * USES: tau_table.c for lazy refresh; alpha is the pheromone exponent and beta is the eligibility factor.
 */
#include <math.h>                          /* pow calculates tau raised to alpha. */
#include "route_select.h"                 /* Declare route selection functions. */
#include "tau_table.h"                    /* Read and lazily refresh pheromone entries. */

static uint32_t rng_next(uint32_t *state)  /* Small xorshift generator for repeatable simulations. */
{
    uint32_t x = *state;                   /* Copy the current random state. */
    if (x == 0) x = 0xA341316Cu;           /* Replace zero with a non-zero seed. */
    x ^= x << 13;                          /* Apply the first xorshift operation. */
    x ^= x >> 17;                          /* Apply the second xorshift operation. */
    x ^= x << 5;                           /* Apply the third xorshift operation. */
    *state = x;                            /* Save the next random state. */
    return x;                              /* Return the generated 32-bit value. */
}

static double rng_unit(uint32_t *state)   /* Return a repeatable value in the range [0,1). */
{
    return (double)rng_next(state) / 4294967296.0; /* Scale 32 random bits into a unit interval. */
}

Port port_opposite(Port port)              /* Return the direction pointing back to the previous router. */
{
    if (port == PORT_NORTH) return PORT_SOUTH; /* North's opposite is south. */
    if (port == PORT_SOUTH) return PORT_NORTH; /* South's opposite is north. */
    if (port == PORT_EAST) return PORT_WEST;   /* East's opposite is west. */
    if (port == PORT_WEST) return PORT_EAST;   /* West's opposite is east. */
    return PORT_LOCAL;                      /* Local has no compass opposite. */
}

int route_neighbor_id(const Router *router, Port port, const GlobalConfig *cfg) /* Convert an output port into a neighbour router ID. */
{
    int x = router->x;                       /* Start from the current router column. */
    int y = router->y;                       /* Start from the current router row. */
    if (port == PORT_NORTH) y--;             /* North decreases the row coordinate. */
    else if (port == PORT_SOUTH) y++;        /* South increases the row coordinate. */
    else if (port == PORT_EAST) x++;         /* East increases the column coordinate. */
    else if (port == PORT_WEST) x--;         /* West decreases the column coordinate. */
    else return INVALID_ROUTER;              /* LOCAL is not a neighbouring router. */
    if (x < 0 || x >= cfg->mesh_w || y < 0 || y >= cfg->mesh_h) return INVALID_ROUTER; /* Reject a mesh boundary. */
    return y * cfg->mesh_w + x;              /* Convert neighbour coordinates to its row-major ID. */
}

static Port deterministic_minimal_port(const Router *router, int dest, const GlobalConfig *cfg) /* Choose X-first minimal fallback after hop limit. */
{
    int dx = dest % cfg->mesh_w;              /* Decode destination column. */
    int dy = dest / cfg->mesh_w;              /* Decode destination row. */
    if (router->x < dx) return PORT_EAST;     /* Move east if destination is to the right. */
    if (router->x > dx) return PORT_WEST;    /* Move west if destination is to the left. */
    if (router->y < dy) return PORT_SOUTH;   /* Move south if destination is below. */
    if (router->y > dy) return PORT_NORTH;   /* Move north if destination is above. */
    return PORT_LOCAL;                       /* Destination is this router. */
}

static int build_allowed_ports(const Router *router, int dest, const GlobalConfig *cfg, Port ports[DIRECTION_COUNT]) /* Apply minimal west-first routing. */
{
    int dx = dest % cfg->mesh_w;              /* Destination x coordinate. */
    int dy = dest / cfg->mesh_w;              /* Destination y coordinate. */
    int count = 0;                            /* Number of allowed output ports. */
    if (router->x > dx) {                     /* If westward movement is required, west-first forces it first. */
        ports[count++] = PORT_WEST;            /* West is the only allowed direction until x is corrected. */
        return count;                         /* Return this single legal candidate. */
    }
    if (router->x < dx) ports[count++] = PORT_EAST; /* East is a minimal move toward the destination. */
    if (router->y > dy) ports[count++] = PORT_NORTH; /* North is a minimal move toward a smaller y. */
    if (router->y < dy) ports[count++] = PORT_SOUTH; /* South is a minimal move toward a larger y. */
    return count;                             /* Return all minimal candidates allowed by west-first. */
}

bool route_select_choose(Router *router, QueueItem *item, const GlobalConfig *cfg, uint64_t now, uint32_t *rng_state) /* Choose the event's next output. */
{
    Event *event = &item->event;              /* Get the immutable message carried by this queue item. */
    Port allowed[DIRECTION_COUNT];            /* Store deadlock-safe candidate directions. */
    double tau[DIRECTION_COUNT];              /* Store refreshed pheromone for each allowed direction. */
    bool eligible[DIRECTION_COUNT] = {false, false, false, false}; /* Mark ports that pass the beta filter. */
    double best_tau = 0.0;                    /* Track the strongest allowed pheromone. */
    double theta;                             /* Relative eligibility threshold beta times best tau. */
    double total_weight = 0.0;                /* Sum of tau^alpha over eligible ports. */
    double draw;                              /* Random value used for weighted sampling. */
    double cumulative = 0.0;                  /* Cumulative probability weight. */
    int count;                                /* Number of allowed output ports. */
    int i;                                    /* Loop over candidate ports. */
    int chosen = -1;                          /* Index of the selected candidate. */

    if (event->type == EVENT_DEPOSIT) {       /* A deposit must retrace the recorded spike path. */
        int pos = event->deposit_pos;         /* Read the next backward path position. */
        if (event->path_len > MAX_HOPS) return false; /* Reject a path length larger than the fixed Event.path array. */
        if (pos < 0 || pos >= (int)event->path_len) return false; /* Reject a completed or malformed deposit. */
        item->route_target = event->path[pos].router_id; /* The deposit's next router is the recorded previous hop. */
        item->route_port = port_opposite(event->path[pos].out_port); /* Travel opposite to the original spike direction. */
        item->route_valid = true;             /* Cache this deterministic reverse-path decision. */
        return true;                          /* Deposit routing does not use ACO sampling. */
    }

    if (event->dest == router->id) {           /* The event has reached its destination. */
        item->route_port = PORT_LOCAL;        /* Select local egress/delivery. */
        item->route_target = router->id;      /* The destination is the current router. */
        item->route_valid = true;             /* Cache the local delivery decision. */
        return true;                          /* No compass route is required. */
    }

    if (event->hops >= cfg->hop_limit) {       /* Apply the document's deterministic fallback at the hop limit. */
        item->route_port = deterministic_minimal_port(router, event->dest, cfg); /* Select a minimal X-first direction. */
        item->route_target = route_neighbor_id(router, item->route_port, cfg); /* Find the corresponding next router. */
        item->route_valid = item->route_target != INVALID_ROUTER; /* Cache only a valid mesh direction. */
        return item->route_valid;              /* Report whether the fallback route exists. */
    }

    count = build_allowed_ports(router, event->dest, cfg, allowed); /* Build minimal west-first candidates. */
    if (count == 0) return false;              /* No legal direction means this route cannot proceed. */
    for (i = 0; i < count; i++) {              /* Read the current pheromone for each allowed direction. */
        tau[i] = tau_table_refresh(&router->tau_table, event->dest, allowed[i], now, cfg); /* Lazy-refresh this destination/port entry. */
        if (tau[i] > best_tau) best_tau = tau[i]; /* Find the strongest allowed route. */
    }
    theta = cfg->beta * best_tau;              /* Calculate the relative pheromone eligibility threshold. */
    for (i = 0; i < count; i++) {              /* Filter directions using beta. */
        if (tau[i] + 1e-12 >= theta) {          /* A port qualifies if its pheromone reaches theta. */
            eligible[i] = true;                /* Keep this direction in the candidate set. */
            total_weight += pow(tau[i], cfg->alpha); /* Add tau raised to the alpha exponent. */
        }
    }
    if (total_weight <= 0.0) {                 /* Protect against an empty or numerically zero set. */
        for (i = 0; i < count; i++) {           /* Find the highest-pheromone candidate. */
            if (tau[i] == best_tau) {            /* Retain the strongest candidate as a safe fallback. */
                eligible[i] = true;             /* Ensure at least one candidate remains eligible. */
                total_weight += pow(tau[i], cfg->alpha); /* Restore its probability weight. */
            }
        }
    }
    draw = rng_unit(rng_state) * total_weight;  /* Draw a reproducible number in the total weight range. */
    for (i = 0; i < count; i++) {              /* Walk eligible ports in N/S/E/W candidate order. */
        if (!eligible[i]) continue;             /* Skip ports rejected by the beta filter. */
        cumulative += pow(tau[i], cfg->alpha);  /* Add this port's probability weight. */
        if (draw <= cumulative) {               /* Select the interval containing the random draw. */
            chosen = i;                         /* Save the selected candidate index. */
            break;                              /* No more candidates need to be checked. */
        }
    }
    if (chosen < 0) {                           /* Handle a rounding edge case at the end of the sum. */
        for (i = count - 1; i >= 0; i--) if (eligible[i]) { chosen = i; break; } /* Select the last eligible candidate. */
    }
    if (chosen < 0) return false;               /* Report failure only if no candidate exists. */
    item->route_port = allowed[chosen];          /* Store the selected compass direction. */
    item->route_target = route_neighbor_id(router, item->route_port, cfg); /* Convert direction into neighbour ID. */
    item->route_valid = item->route_target != INVALID_ROUTER; /* Cache a valid output decision. */
    return item->route_valid;                   /* Return success when a neighbour exists. */
}
