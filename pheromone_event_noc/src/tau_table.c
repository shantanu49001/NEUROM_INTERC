/* FILE PURPOSE: Store and update the pheromone table owned by one router.
 * CALLED BY: route_select.c refreshes values before choosing a route; deposit_handler.c reinforces a path.
 * RULE: lazy evaporation is applied first, then a deposit is added and tau is clamped.
 */
#include <math.h>                          /* pow applies the lazy evaporation formula. */
#include "tau_table.h"                    /* Declare the pheromone-table functions. */

static double clamp_tau(double value, const GlobalConfig *cfg) /* Keep pheromone inside configured bounds. */
{
    if (value < cfg->tau_min) return cfg->tau_min; /* Enforce the minimum pheromone. */
    if (value > cfg->tau_max) return cfg->tau_max; /* Enforce the maximum pheromone. */
    return value;                           /* Return a value already inside the limits. */
}

void tau_table_init(TauTable *table, const GlobalConfig *cfg) /* Initialize this router's private tau table. */
{
    int dest;                              /* Loop over possible destination routers. */
    int port;                              /* Loop over the four compass output ports. */
    for (dest = 0; dest < MAX_DESTS; dest++) { /* Initialize every destination row. */
        for (port = 0; port < DIRECTION_COUNT; port++) { /* Initialize N, S, E and W entries. */
            table->entry[dest][port].tau = cfg->tau_initial; /* Give every path equal initial pheromone. */
            table->entry[dest][port].last_cycle = 0; /* No evaporation has been applied yet. */
        }
    }
    table->update_count = 0;                /* Start with no deposit updates. */
}

double tau_table_refresh(TauTable *table, int dest, Port port, uint64_t now, const GlobalConfig *cfg) /* Apply all evaporation owed since last access. */
{
    TauEntry *entry;                       /* Point to the selected destination/port record. */
    uint64_t elapsed;                      /* Number of cycles since the previous refresh. */
    if (dest < 0 || dest >= MAX_DESTS || port < PORT_NORTH || port > PORT_WEST) return cfg->tau_min; /* Reject invalid table indexes. */
    entry = &table->entry[dest][port];      /* Select the local pheromone entry. */
    if (now > entry->last_cycle) {           /* Only decay when simulation time has advanced. */
        elapsed = now - entry->last_cycle;   /* Calculate how many cycles of decay are owed. */
        entry->tau *= pow(1.0 - cfg->rho, (double)elapsed); /* Apply multiplicative lazy evaporation. */
        entry->tau = clamp_tau(entry->tau, cfg); /* Enforce pheromone bounds after decay. */
        entry->last_cycle = now;             /* Remember that decay has been applied up to this cycle. */
    }
    return entry->tau;                      /* Return the current pheromone value. */
}

void tau_table_deposit(TauTable *table, int dest, Port port, uint64_t now, double reward, const GlobalConfig *cfg) /* Evaporate first and then add a reward. */
{
    TauEntry *entry;                       /* Point to the pheromone entry being reinforced. */
    if (dest < 0 || dest >= MAX_DESTS || port < PORT_NORTH || port > PORT_WEST) return; /* Ignore invalid destination/port pairs. */
    tau_table_refresh(table, dest, port, now, cfg); /* Apply all old evaporation before the new reward. */
    entry = &table->entry[dest][port];      /* Select the refreshed entry again. */
    entry->tau = clamp_tau(entry->tau + reward, cfg); /* Add the deposit and clamp to tau_max. */
    entry->last_cycle = now;               /* Mark this cycle as the latest update time. */
    table->update_count++;                 /* Count one local pheromone reinforcement. */
}
