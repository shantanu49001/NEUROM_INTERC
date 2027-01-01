/* NEURON THRESHOLD INTERFACE: independent helper for the paper's per-neuron Vth rule. */

//DONE; JUST DECLARE PARSM AND FUCNTIONS 

#ifndef NEURON_MODEL_H              /* Prevent repeated inclusion. */
#define NEURON_MODEL_H              /* Mark this header as included. */

#include "global_config.h"          /* Use neuron threshold learning settings. */

//NEURON / NODE STRUCURE 
typedef struct {
    double vth;                      /* Current adaptive threshold of this neuron. */
    double vth_base;                 /* Resting/base threshold of this neuron. */
    uint64_t last_cycle;             /* Last cycle at which threshold decay was applied. */
} NeuronState;


void neuron_init(NeuronState *neuron, const GlobalConfig *cfg); /* Set one neuron's initial threshold. */

//LOCAL DECY AT NODE LEVEL
double neuron_refresh_vth(NeuronState *neuron, uint64_t now, const GlobalConfig *cfg); /* Apply lazy threshold decay. */

void neuron_on_spike(NeuronState *neuron, uint64_t now, const GlobalConfig *cfg); /* Raise threshold after firing. */

#endif                              /* End of include guard. */
