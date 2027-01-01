/* 

[DONE]

GLOBAL CONFIGURATION INTERFACE: all [run-time-editable experiment parameters] are declared here.
 * global_config.c provides defaults, validation, printing and safe run-time updates.
 */
#ifndef GLOBAL_CONFIG_H             /* Prevent repeated inclusion. */
#define GLOBAL_CONFIG_H             /* Mark this header as included. */

#include "noc_types.h"              /* Use the shared traffic-pattern and event definitions. */

/* All  [simulation-wide settings live here]  , not inside individual router objects. */
typedef struct GlobalConfig {
    //design global params
    int mesh_w;                      /* Number of routers in each mesh row. */
    int mesh_h;                      /* Number of routers in each mesh column. */
    uint64_t cycles;                 /* Number of clock cycles in one simulation run. */
    uint32_t seed;                   /* Random seed for repeatable route and traffic choices. */
    TrafficPattern traffic;          /* Traffic pattern selected for the current run. */

    uint32_t vc_depth;               /* Physical depth of each non-local virtual channel. */
    uint32_t injection_depth;        /* Depth of each local-core injection virtual channel. */
    uint32_t hop_limit;              /* Maximum hops before deterministic minimal fallback. */

    double rho;                      /* Fraction of pheromone lost per cycle during lazy evaporation. */
    double tau_min;                  /* Minimum allowed pheromone value. */
    double tau_max;                  /* Maximum allowed pheromone value. */
    double tau_initial;              /* Initial pheromone value for every destination/port entry. */
    double alpha;                    /* Pheromone exponent in the probability formula. */
    double beta;                     /* Relative pheromone eligibility threshold, between 0 and 1. */
    double reward_q;                 /* Destination reward numerator: deposit = Q / latency. */
    double age_step;                 /* Priority-score increase for each local waiting cycle. */
    double max_event_age;            /* Maximum waiting age used by the arbiter. */

    //not tequired. 
    double urgent_reward_scale;      /* Optional research extension: multiplier for urgent-spike reward. */
    double normal_reward_scale;      /* Reward multiplier for normal spikes; default is 1.0. */


    //spike event classes
    int base_priority[EVENT_TYPE_COUNT]; /* Base priority lookup for the four event classes. */

    //for performance counters.
    double injection_rate;           /* Probability of generating an event at one source per cycle. */
    double urgent_fraction;          /* Fraction of generated spike events marked urgent. */
    double bulk_fraction;            /* Fraction of generated events marked as BULK. */
    uint32_t burst_period;           /* Number of cycles in one burst/quiet period. */
    uint32_t burst_on_cycles;        /* Number of active cycles in each burst period. */
    double burst_on_rate;            /* Injection probability during the active burst. */
    double burst_off_rate;           /* Injection probability during the quiet period. */
    uint32_t hotspot_interval;       /* Cycles between moving-hotspot position changes. */
    
    //neuron perf params 
    double neuron_vth_base;          /* Default base firing threshold for optional neuron modelling. */
    double neuron_vth_min;           /* Minimum allowed per-neuron threshold. */
    double neuron_vth_max;           /* Maximum allowed per-neuron threshold. */
    double theta_plus;               /* Threshold increase after a neuron fires. */
    double rho_th;                   /* Lazy decay rate of the per-neuron threshold. */
} GlobalConfig;


//instance created for global config editable params during runtime.
extern GlobalConfig g_cfg;           /* Shared editable configuration used by main and experiments. */



void config_reset_defaults(GlobalConfig *cfg); /* Restore every setting to its documented default. */

bool config_validate(const GlobalConfig *cfg, char *message, size_t message_size); /* Check ranges. */

const char *traffic_name(TrafficPattern traffic); /* Convert a traffic enum to readable text. */

//tests command break and interpret.
bool traffic_parse(const char *text, TrafficPattern *traffic); /* Convert command-line text to enum. */

void config_print(const GlobalConfig *cfg); /* Print the configuration used by one run. */

bool config_set_value(GlobalConfig *cfg, const char *name, double value); /* Apply one run-time parameter update safely. */

#endif                              /* End of include guard. */
