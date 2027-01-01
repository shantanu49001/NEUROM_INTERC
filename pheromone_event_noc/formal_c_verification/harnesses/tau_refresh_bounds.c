/*
 *HEROMONE LAZY EVAPORATION AND REFRESH
 *
 * Purpose:
 * Verify that the actual pheromone refresh implementation:
 * Keep pheromone above tau_min.
 * Keep pheromone below tau_max.
 * Update last_cycle to the latest refresh cycle.
 */

#include "tau_table.h" // Provides pheromone-table structures and function declarations.

// Generate an arbitrary floating-point value for ESBMC to explore.
extern double nondet_double(void);
extern void __ESBMC_assume(_Bool);
extern void __ESBMC_assert(_Bool, const char *);

int main(void)
{
    // C Model instantiation
    TauTable table = {0};
    GlobalConfig cfg = {0};

    // C model defualts
    double initial_tau = nondet_double();

    // Set the minimum permitted pheromone value.
    cfg.tau_min = 0.10;
    cfg.tau_max = 5.00;
    cfg.rho = 0.05;

    // Assume the initial pheromone is not below the minimum.
    __ESBMC_assume(initial_tau >= cfg.tau_min);
    __ESBMC_assume(initial_tau <= cfg.tau_max);

    // Store the symbolic pheromone value for destination 2 and NORTH direction.
    table.entry[2][PORT_NORTH].tau = initial_tau;
    table.entry[2][PORT_NORTH].last_cycle = 0;

    // Call the actual production refresh function at simulation cycle 3, tests lazy evaporation because the previous update was at cycle 0.
    // The return value is discarded because the resulting table state is checked.
    (void)tau_table_refresh(&table,2,PORT_NORTH,3,&cfg);     

    // PROPERTY 1: Verify that the refreshed pheromone is not below tau_min.
    __ESBMC_assert(
        table.entry[2][PORT_NORTH].tau >= cfg.tau_min,
        "PH-C-02: refreshed tau remains above tau_min");

    // PROPERTY 2: Verify that the refreshed pheromone does not exceed tau_max.
    __ESBMC_assert(
        table.entry[2][PORT_NORTH].tau <= cfg.tau_max,
        "PH-C-02: refreshed tau remains below tau_max");

    // PROPERTY 3: Verify that the refresh records cycle 3 as the latest update.
    __ESBMC_assert(
        table.entry[2][PORT_NORTH].last_cycle == 3,
        "PH-C-02: refresh records the latest cycle");

    // Finish the harness after checking all three properties.
    return 0;
}