
/*
 * Verify that the neuron's adaptive threshold (VTH)
 * remains within the configured minimum and maximum limits.
 *
 *
 * functions tested:
 *   1. neuron_init()
 *   2. neuron_on_spike()
 *
 */

// Includes neuron-state structures and production function declarations.
#include "neuron_model.h"

// Declares a function that generates arbitrary floating-point values for ESBMC, Declares the ESBMC assumption function to restrict symbolic inputs,Declares the ESBMC assertion function to verify properties.
extern double nondet_double(void);
extern void __ESBMC_assume(_Bool);
extern void __ESBMC_assert(_Bool, const char *);


int main(void)
{
    // Creates and zero-initializes the neuron's internal state.
    NeuronState neuron = {0};
    GlobalConfig cfg = {0};

    // Generates a symbolic threshold increment for ESBMC to explore.
    double increment = nondet_double();

    // Sets the neuron's base firing threshold to 1.0.
    cfg.neuron_vth_base = 1.0;
    cfg.neuron_vth_min = 0.1;
    cfg.neuron_vth_max = 5.0;
    cfg.theta_plus = increment;
    cfg.rho_th = 0.01;

    __ESBMC_assume(increment >= 0.0);
    __ESBMC_assume(increment <= 10.0);

    // Calls the actual production function to initialize the neuron=>run the c model simulation.
    neuron_init(&neuron, &cfg);
    neuron_on_spike(&neuron, 0, &cfg);

    // Verifies that the updated threshold is not below the minimum.
    __ESBMC_assert(
        neuron.vth >= cfg.neuron_vth_min,
        "NR-C-01: neuron threshold remains above minimum");
    __ESBMC_assert(
        neuron.vth <= cfg.neuron_vth_max,
        "NR-C-01: neuron threshold remains below maximum");
    __ESBMC_assert(
        neuron.last_cycle == 0,
        "NR-C-01: spike update records the supplied cycle");

    // Ends the verification harness.
    return 0;
}
