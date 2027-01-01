/* Model the document's separate per-neuron homeostatic Vth update.
 * neuron-level tests or a future neuron/event-source model; it is not router congestion logic.
 * RULE: refresh threshold lazily toward Vth_base, then add theta_plus after a neuron fires.
 */
#include <math.h>                           /* pow applies lazy homeostatic threshold decay. */
#include "neuron_model.h"                 /* Declare the optional neuron-threshold model. */


//initialise each neuron
void neuron_init(NeuronState *neuron, const GlobalConfig *cfg) /* Initialize one neuron's threshold state. */
{
    neuron->vth_base = cfg->neuron_vth_base; /* Store the neuron's resting threshold. */
    neuron->vth = cfg->neuron_vth_base;      /* Start the current threshold at its base value. */
    neuron->last_cycle = 0;                  /* No lazy threshold decay has been applied yet. */
}

//vth referesh logic.
double neuron_refresh_vth(NeuronState *neuron, uint64_t now, const GlobalConfig *cfg) /* Apply lazy decay toward the neuron's base threshold. */
{
    if (now > neuron->last_cycle) {           /* Decay only when simulation time has advanced. */
        uint64_t elapsed = now - neuron->last_cycle; /* Find the number of cycles since last refresh. */
        double excess = neuron->vth - neuron->vth_base; /* Measure threshold above its resting value. */
        excess *= pow(1.0 - cfg->rho_th, (double)elapsed); /* Reduce excess by the lazy homeostatic decay factor. */
        neuron->vth = neuron->vth_base + excess; /* Move the threshold back toward its base value. */
        if (neuron->vth < cfg->neuron_vth_min) neuron->vth = cfg->neuron_vth_min; /* Apply minimum threshold clamp. */
        if (neuron->vth > cfg->neuron_vth_max) neuron->vth = cfg->neuron_vth_max; /* Apply maximum threshold clamp. */
        neuron->last_cycle = now;             /* Remember the latest refresh cycle. */
    }
    return neuron->vth;                      /* Return the current learned threshold. */
}
/* Raise a neuron's threshold after it fires. */
void neuron_on_spike(NeuronState *neuron, uint64_t now, const GlobalConfig *cfg) 
{
    neuron_refresh_vth(neuron, now, cfg);     /* Apply all decay owed before adding a new threshold increment. */
    neuron->vth += cfg->theta_plus;           /* Increase threshold by theta_plus after a firing event. */
    if (neuron->vth > cfg->neuron_vth_max) neuron->vth = cfg->neuron_vth_max; /* Keep threshold below its maximum. */
    neuron->last_cycle = now;                /* Record the cycle of the threshold increase. */
}
