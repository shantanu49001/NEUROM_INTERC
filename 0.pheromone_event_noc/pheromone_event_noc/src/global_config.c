/* Own the global parameters used by every simulation run.
 * main.c loads defaults, applies command-line changes, and resets sweep cases.
 * all router/mesh modules read this configuration during a run.
 * RUNTIME EDITS: config_set_value() safely changes supported parameters for later cycles.
 */


#include <math.h>                      
#include <stdio.h>                      
#include <string.h>                     /* strcmp is used to parse traffic names. */
#include "global_config.h"              /* Declare GlobalConfig and its public functions. */

GlobalConfig g_cfg;                     /* One shared configuration object used by the program. */

/* Restore the documented baseline before every run. */ //=> ALL DEFUALT SETINGS USE!!!:)
void config_reset_defaults(GlobalConfig *cfg) 
{
    if (cfg == NULL) return;             /* Do nothing if the caller gave no configuration object. */
    memset(cfg, 0, sizeof(*cfg));         /* Clear old values so no previous sweep value leaks forward. */

    cfg->mesh_w = 3;                      /* Use a 3-router-wide mesh by default. */
    cfg->mesh_h = 3;                      /* Use a 3-router-high mesh by default. */
    cfg->cycles = 10000;                  /* Run 10,000 cycles [unless overridden]. */
    cfg->seed = 1;                        /* Use a fixed seed so runs can be reproduced. */
    cfg->traffic = TRAFFIC_UNIFORM;       /* Use uniform traffic by default. */

    cfg->vc_depth = 4;                    /* Use four storage slots per non-local VC. */
    cfg->injection_depth = 8;             /* Use eight local injection slots as a starting point. */
    cfg->hop_limit = 64;                  /* Use a high hop guard; normal minimal paths are much shorter. */

    cfg->rho = 0.05;                      /* Lose five percent of pheromone per elapsed cycle. */
    cfg->tau_min = 0.10;                  /* Do not allow a pheromone entry to fall below 0.10. */
    cfg->tau_max = 5.00;                  /* Do not allow a pheromone entry to exceed 5.00. */
    cfg->tau_initial = 1.00;              /* Start every destination/port entry at 1.00. */
    cfg->alpha = 1.00;                    /* Use pheromone itself as the route-selection weight. */
    cfg->beta = 0.50;                     /* Allow ports at least half as strong as the best port. */
    cfg->reward_q = 10.00;                /* Use Q = 10 in the deposit reward Q / latency. */
    cfg->age_step = 0.50;                 /* Add 0.5 to an event's score for each waiting cycle. */
    cfg->max_event_age = 1000.0;          /* Saturate waiting age after 1,000 cycles. */

    cfg->urgent_reward_scale = 1.50;      /* Optional extension: urgent spikes get 1.5 times the normal reward. */
    cfg->normal_reward_scale = 1.00;      /* Normal spikes use the unscaled Q / latency reward. */

    cfg->base_priority[EVENT_DEPOSIT] = 4;      /* Deposits have the highest base priority. */
    cfg->base_priority[EVENT_SPIKE_URGENT] = 3; /* Urgent spikes have the next priority. */
    cfg->base_priority[EVENT_SPIKE] = 2;        /* Normal spikes have priority two. */
    cfg->base_priority[EVENT_BULK] = 1;         /* Bulk events have the lowest base priority. */

    //EVENT PERCENTAGES 
    cfg->injection_rate = 0.10;            /* Each source attempts 0.10 events per cycle on average. */
    cfg->urgent_fraction = 0.10;           /* Ten percent of spike events are urgent. */
    cfg->bulk_fraction = 0.02;             /* Two percent of generated events are BULK. */
    cfg->burst_period = 100;                /* A burst pattern repeats every 100 cycles. */
    cfg->burst_on_cycles = 25;              /* The first 25 cycles of each period are active. */
    cfg->burst_on_rate = 0.30;              /* Active burst injection probability per source/cycle. */
    cfg->burst_off_rate = 0.01;             /* Quiet-period injection probability per source/cycle. */
    cfg->hotspot_interval = 100;             /* A moving hotspot changes position every 100 cycles. */

    cfg->neuron_vth_base = 1.00;            /* Set each optional neuron's base threshold to 1.00. */
    cfg->neuron_vth_min = 0.10;             /* Prevent an adaptive neuron threshold from becoming too small. */
    cfg->neuron_vth_max = 5.00;             /* Prevent an adaptive neuron threshold from growing without bound. */
    cfg->theta_plus = 0.05;                 /* Raise a neuron's threshold by 0.05 after it fires. */
    cfg->rho_th = 0.01;                    /* Decay the threshold excess by one percent per cycle. */
}


//precheck on the configration 
bool config_validate(const GlobalConfig *cfg, char *message, size_t message_size) /* Check every configurable range. */
{
    if (cfg == NULL) {                      /* A missing configuration cannot be used. */
        snprintf(message, message_size, "configuration pointer is NULL"); /* Explain the failure. */
        return false;                       /* Reject the configuration. */
    }
    /* Check mesh bounds. */
    if (cfg->mesh_w < 2 || cfg->mesh_w > MAX_MESH_W || cfg->mesh_h < 2 || cfg->mesh_h > MAX_MESH_H) { 
        snprintf(message, message_size, "mesh dimensions must be between 2 and %d", MAX_MESH_W); /* Explain the allowed size. */
        return false;                       /* Reject invalid dimensions. */
    }
    /* At least one cycle is required. */
    if (cfg->cycles == 0) {                 
        snprintf(message, message_size, "cycles must be greater than zero"); /* Explain the failure. */
        return false;                       /* Reject zero-cycle runs. */
    }
    /* Check ordinary VC depth. */
    if (cfg->vc_depth == 0 || cfg->vc_depth > MAX_VC_DEPTH) { 
        snprintf(message, message_size, "VC depth must be between 1 and %d", MAX_VC_DEPTH); /* Explain the limit. */
        return false;                       /* Reject invalid VC depth. */
    }
    /* Check local injection depth. */
    if (cfg->injection_depth == 0 || cfg->injection_depth > MAX_INJ_DEPTH) { 
        snprintf(message, message_size, "injection depth must be between 1 and %d", MAX_INJ_DEPTH); /* Explain the limit. */
        return false;                       /* Reject invalid injection depth. */
    }
    /* Reject NaN and infinite routing values. */
    if (!isfinite(cfg->alpha) || !isfinite(cfg->beta) || !isfinite(cfg->rho) || !isfinite(cfg->reward_q)) { 
        snprintf(message, message_size, "routing parameters must be finite numbers"); /* Explain the invalid input. */
        return false;                       /* Reject non-finite values. */
    }

    if (cfg->alpha < 0.0) {                 /* Alpha is an exponent and cannot be negative in this model. */
        snprintf(message, message_size, "alpha must be greater than or equal to zero"); /* Explain the rule. */
        return false;                       /* Reject negative alpha. */
    }
    if (cfg->beta <= 0.0 || cfg->beta > 1.0) { /* Beta is the relative pheromone eligibility factor. */
        snprintf(message, message_size, "beta must be greater than zero and at most one"); /* Explain the rule. */
        return false;                       /* Reject beta outside the PDF range. */
    }
    if (cfg->rho <= 0.0 || cfg->rho >= 1.0) { /* Lazy evaporation requires a fractional decay rate. */
        snprintf(message, message_size, "rho must be between zero and one, exclusive"); /* Explain the rule. */
        return false;                       /* Reject invalid evaporation. */
    }
    if (cfg->tau_min <= 0.0 || cfg->tau_max <= cfg->tau_min || cfg->tau_initial < cfg->tau_min || cfg->tau_initial > cfg->tau_max) { /* Check pheromone bounds. */
        snprintf(message, message_size, "require 0 < tau_min <= tau_initial <= tau_max"); /* Explain the rule. */
        return false;                       /* Reject inconsistent pheromone bounds. */
    }
    if (cfg->reward_q < 0.0 || cfg->age_step < 0.0 || cfg->hop_limit == 0) { /* Check reward and safety values. */
        snprintf(message, message_size, "Q and AGE_STEP must be non-negative, and hop_limit must be positive"); /* Explain the rule. */
        return false;                       /* Reject invalid values. */
    }
    if (cfg->injection_rate < 0.0 || cfg->injection_rate > 1.0 || cfg->urgent_fraction < 0.0 || cfg->urgent_fraction > 1.0 || cfg->bulk_fraction < 0.0 || cfg->bulk_fraction > 1.0 || cfg->urgent_fraction + cfg->bulk_fraction > 1.0 || cfg->burst_on_rate < 0.0 || cfg->burst_on_rate > 1.0 || cfg->burst_off_rate < 0.0 || cfg->burst_off_rate > 1.0) { /* Check all traffic probabilities and class fractions. */
        snprintf(message, message_size, "traffic rates must be 0..1 and urgent + bulk fractions must not exceed one"); /* Explain the rule. */
        return false;                       /* Reject invalid traffic probabilities. */
    }
    if (cfg->max_event_age < 1.0 || cfg->urgent_reward_scale < 0.0 || cfg->normal_reward_scale < 0.0) { /* Check age and reward scaling values. */
        snprintf(message, message_size, "maximum age must be positive and reward scales non-negative"); /* Explain the rule. */
        return false;                       /* Reject invalid values. */
    }
    if (cfg->rho_th <= 0.0 || cfg->rho_th >= 1.0 || cfg->neuron_vth_min <= 0.0 || cfg->neuron_vth_max < cfg->neuron_vth_min || cfg->neuron_vth_base < cfg->neuron_vth_min || cfg->neuron_vth_base > cfg->neuron_vth_max || cfg->theta_plus < 0.0) { /* Check optional neuron settings. */
        snprintf(message, message_size, "invalid neuron threshold adaptation settings"); /* Explain the rule. */
        return false;                       /* Reject inconsistent neuron settings. */
    }
    snprintf(message, message_size, "configuration is valid"); /* Return a success message. */
    return true;                            /* Accept the configuration. */
}

const char *traffic_name(TrafficPattern traffic) /* Return a readable traffic name. */
{
    switch (traffic) {                      /* Select the matching pattern name. */
        case TRAFFIC_SINGLE: return "single"; /* One spike experiment. */
        case TRAFFIC_UNIFORM: return "uniform"; /* Uniform source/destination traffic. */
        case TRAFFIC_HOTSPOT: return "hotspot"; /* Fixed hotspot traffic. */
        case TRAFFIC_BURSTY: return "bursty"; /* Periodic burst traffic. */
        case TRAFFIC_MOVING_HOTSPOT: return "moving_hotspot"; /* Moving hotspot traffic. */
        default: return "unknown";          /* Handle an invalid enum safely. */
    }
}


//parese the command line
bool traffic_parse(const char *text, TrafficPattern *traffic) /* Convert a traffic name from the command line. */
{
    if (text == NULL || traffic == NULL) return false; /* Reject missing arguments. */
    if (strcmp(text, "single") == 0) *traffic = TRAFFIC_SINGLE; /* Select single-spike traffic. */
    else if (strcmp(text, "uniform") == 0) *traffic = TRAFFIC_UNIFORM; /* Select uniform traffic. */
    else if (strcmp(text, "hotspot") == 0) *traffic = TRAFFIC_HOTSPOT; /* Select fixed hotspot traffic. */
    else if (strcmp(text, "bursty") == 0) *traffic = TRAFFIC_BURSTY; /* Select burst traffic. */
    else if (strcmp(text, "moving_hotspot") == 0) *traffic = TRAFFIC_MOVING_HOTSPOT; /* Select moving hotspot traffic. */
    else return false;                       /* Reject an unknown pattern. */
    return true;                            /* Confirm that parsing succeeded. */
}


//these are the tunable params that we need to tune.
void config_print(const GlobalConfig *cfg) /* Print all important settings before the run. */
{
    printf("\n=== GLOBAL CONFIGURATION ===\n"); /* Print a section heading. */
    printf("Mesh                 : %d x %d\n", cfg->mesh_w, cfg->mesh_h); /* Show mesh dimensions. */
    printf("Cycles               : %llu\n", (unsigned long long)cfg->cycles); /* Show run length. */
    printf("Traffic              : %s\n", traffic_name(cfg->traffic)); /* Show traffic pattern. */
    printf("VC depth             : %u\n", cfg->vc_depth); /* Show each neighbour VC depth. */
    printf("Local injection depth: %u\n", cfg->injection_depth); /* Show local input depth. */
    printf("rho                  : %.4f\n", cfg->rho); /* Show lazy evaporation rate. */
    printf("tau min / initial / max: %.3f / %.3f / %.3f\n", cfg->tau_min, cfg->tau_initial, cfg->tau_max); /* Show pheromone bounds. */
    printf("alpha (exponent)     : %.3f\n", cfg->alpha); /* Show pheromone exponent. */
    printf("beta (selectivity)   : %.3f\n", cfg->beta); /* Show relative eligibility factor. */
    printf("Q reward             : %.3f\n", cfg->reward_q); /* Show destination reward numerator. */
    printf("AGE_STEP             : %.3f\n", cfg->age_step); /* Show aging step. */
    printf("HOP_LIMIT            : %u\n", cfg->hop_limit); /* Show hop guard. */
    printf("============================\n\n"); /* Close the section. */
}


bool config_set_value(GlobalConfig *cfg, const char *name, double value) /* Change one parameter while preserving all other settings. */
{
    GlobalConfig trial;                     /* Work on a temporary copy so invalid changes cannot damage the live config. */
    char message[160];                      /* Hold validation feedback. */
    
    if (cfg == NULL || name == NULL) return false; /* Reject missing arguments. */
    trial = *cfg;                            /* Copy the current runtime configuration. */
    
    if (strcmp(name, "alpha") == 0) trial.alpha = value; /* Update pheromone exponent. */
    else if (strcmp(name, "beta") == 0) trial.beta = value; /* Update relative eligibility threshold. */
    else if (strcmp(name, "rho") == 0) trial.rho = value; /* Update lazy pheromone evaporation rate. */
    else if (strcmp(name, "q") == 0) trial.reward_q = value; /* Update Q in the Q/latency reward. */
    else if (strcmp(name, "tau_min") == 0) trial.tau_min = value; /* Update minimum pheromone. */
    else if (strcmp(name, "tau_max") == 0) trial.tau_max = value; /* Update maximum pheromone. */
    else if (strcmp(name, "tau_initial") == 0) trial.tau_initial = value; /* Update initial pheromone for future mesh resets. */
    else if (strcmp(name, "age_step") == 0) trial.age_step = value; /* Update aging boost. */
    else if (strcmp(name, "max_event_age") == 0) trial.max_event_age = value; /* Update the waiting-age saturation limit. */
    else if (strcmp(name, "urgent_reward_scale") == 0) trial.urgent_reward_scale = value; /* Update urgent reward extension. */
    else if (strcmp(name, "normal_reward_scale") == 0) trial.normal_reward_scale = value; /* Update normal reward scale. */
    else if (strcmp(name, "urgent_fraction") == 0) trial.urgent_fraction = value; /* Change the fraction of generated urgent spikes. */
    else if (strcmp(name, "bulk_fraction") == 0) trial.bulk_fraction = value; /* Change the fraction of generated bulk events. */
    else if (strcmp(name, "burst_on_rate") == 0) trial.burst_on_rate = value; /* Change the active-period burst injection rate. */
    else if (strcmp(name, "burst_off_rate") == 0) trial.burst_off_rate = value; /* Change the quiet-period burst injection rate. */
    else if (strcmp(name, "vth_base") == 0) trial.neuron_vth_base = value; /* Update base neuron threshold for future neuron initialization. */
    else if (strcmp(name, "theta_plus") == 0) trial.theta_plus = value; /* Update neuron threshold increment. */
    else if (strcmp(name, "rho_th") == 0) trial.rho_th = value; /* Update neuron threshold decay rate. */
    else if (strcmp(name, "injection_rate") == 0) trial.injection_rate = value; /* Update source traffic injection rate. */
    
    
    else return false;                      /* Reject a parameter name that is not runtime editable here. */
    if (!config_validate(&trial, message, sizeof(message))) return false; /* Keep the old config if the new value is invalid. */
    *cfg = trial;                            /* Commit the new value after successful validation. */
    return true;                             /* Report that the runtime update was applied. */
}
