
/*
 * Verify that the pheromone deposit implementation:
 * 1. Keeps pheromone within configured limits.
 * 2. Increments the update counter exactly once.
 *
 * Production function tested:
 *   tau_table_deposit()
 */


// Include C MoDels fuctins and clsses.
#include "tau_table.h"

// Declares a function that generates arbitrary floating-point values for ESBMC=>not alterning actual data holders
extern double nondet_double(void);
extern void __ESBMC_assume(_Bool);
extern void __ESBMC_assert(_Bool, const char *);

int main(void)
{
    // Creates and zero-initializes the pheromone table.
    TauTable table = {0};
    GlobalConfig cfg = {0}; //set to defaukt configs

    // Generates a symbolic initial pheromone value.
    double initial_tau = nondet_double();
    double reward = nondet_double();

    // Sets the minimum permitted pheromone value.
    cfg.tau_min = 0.10;
    cfg.tau_max = 5.00;
    cfg.rho = 0.05;

    // Restricts the initial pheromone value to be at least tau_min.
    __ESBMC_assume(initial_tau >= cfg.tau_min);
    // Restricts the initial pheromone value to be at most tau_max.
    __ESBMC_assume(initial_tau <= cfg.tau_max);
    // Ensures that the deposit reward is non-negative.
    __ESBMC_assume(reward >= 0.0);
    // Restricts the deposit reward to a maximum of 10.
    __ESBMC_assume(reward <= 10.0);

    // Sets the initial pheromone value for destination 3 and EAST direction.
    table.entry[3][PORT_EAST].tau = initial_tau;
    // Records cycle zero as the entry's last-update cycle.
    table.entry[3][PORT_EAST].last_cycle = 0;


    //C Model envoked.
    // Calls the actual production function to deposit pheromone.
    tau_table_deposit( &table,3, PORT_EAST,0,reward,&cfg);

    // Verifies that the updated pheromone is not below tau_min.
    __ESBMC_assert(
        table.entry[3][PORT_EAST].tau >= cfg.tau_min,
        "PH-C-01: tau must remain above tau_min");
    // Verifies that the updated pheromone does not exceed tau_max.
    __ESBMC_assert(
        table.entry[3][PORT_EAST].tau <= cfg.tau_max,
        "PH-C-01: tau must remain below tau_max");
    // Verifies that one deposit increments the update counter exactly once.
    __ESBMC_assert(
        table.update_count == 1,
        "PH-C-01: one valid deposit increments update_count once");

    // Ends the verification harness.
    return 0;
}
