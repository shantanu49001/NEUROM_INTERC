/* Program entry point, command-line configuration and experiment sweeps.
 * global_config.c for defaults/validation, mesh_top.c for each run, and CSV writers for results.
 * each case starts from the same baseline configuration and a freshly initialized mesh.
 */
#include <stdio.h>                         /* Print messages and write CSV result files. */
#include <stdlib.h>                        /* Parse numeric command-line values. */
#include <string.h>                        /* Compare command-line option names. */
#include "global_config.h"                 /* Load and validate the editable global settings. */
#include "mesh_top.h"                      /* Initialize and run the complete network. */

/* Explain all available command-line options. */
static void print_help(const char *program) 
{
    printf("Usage: %s [options]\n", program); /* Print the executable name and command syntax. */
    printf("  --traffic NAME          single|uniform|hotspot|bursty|moving_hotspot\n"); /* Select traffic pattern. */
    printf("  --mesh WxH              Mesh dimensions, for example 3x3\n"); /* Set network dimensions. */
    printf("  --cycles N              Number of simulation cycles\n"); /* Set run length. */
    printf("  --seed N                Random seed\n"); /* Set reproducible randomness. */
    printf("  --vc-depth N            Depth of each neighbour virtual channel\n"); /* Set input VC size. */
    printf("  --injection-depth N     Depth of each local injection VC\n"); /* Set local input size. */
    printf("  --alpha X               Pheromone exponent (alpha >= 0)\n"); /* Set pheromone exponent. */
    printf("  --beta X                Relative pheromone threshold (0 < beta <= 1)\n"); /* Set eligibility threshold. */
    printf("  --rho X                 Lazy evaporation fraction per cycle (0 < rho < 1)\n"); /* Set decay rate. */
    printf("  --q X                   Deposit reward numerator in Q / latency\n"); /* Set destination reward. */
    printf("  --tau-min X             Minimum pheromone value\n"); /* Set lower pheromone bound. */
    printf("  --tau-max X             Maximum pheromone value\n"); /* Set upper pheromone bound. */
    printf("  --tau-initial X         Initial pheromone value\n"); /* Set initial pheromone. */
    printf("  --age-step X            Priority boost per waiting cycle\n"); /* Set fairness aging. */
    printf("  --hop-limit N           Hop limit before minimal deterministic routing\n"); /* Set livelock guard. */
    printf("  --injection-rate X      Uniform/hotspot per-source injection probability\n"); /* Set traffic rate. */
    printf("  --urgent-fraction X     Fraction of generated traffic marked urgent\n"); /* Set urgent event fraction. */
    printf("  --bulk-fraction X       Fraction of generated traffic marked bulk\n"); /* Set bulk event fraction. */
    printf("  --vth-base X            Base neuron threshold (not router queue depth)\n"); /* Set neuron threshold. */
    printf("  --theta-plus X          Neuron threshold increase after firing\n"); /* Set neuron adaptation step. */
    printf("  --rho-th X              Neuron threshold lazy-decay rate\n"); /* Set neuron decay. */
    printf("  --csv FILE              CSV output path for one run\n"); /* Choose output file. */
    printf("  --traffic-sweep         Run all five traffic patterns\n"); /* Start traffic experiments. */
    printf("  --buffer-sweep          Compare VC depths 2, 4, 8 and 16\n"); /* Start buffer experiments. */
    printf("  --network-sweep         Compare 2x2, 3x3, 4x4 and 5x5 meshes\n"); /* Start mesh experiments. */
    printf("  --config-sweep          Sweep alpha, beta, rho and Q one at a time\n"); /* Start parameter experiments. */
    printf("  --all-sweeps            Run all four experiment groups\n"); /* Start complete experiment batch. */
    printf("  --help                  Show this help text\n"); /* Show help and exit. */
}

/* Convert text into a floating-point value safely.==>parse commands from command line */
static bool parse_double(const char *text, double *value) 
{
    char *end = NULL;                         /* Store the first character not parsed. */
    double parsed = strtod(text, &end);       /* Convert the input text to a double. */
    if (end == text || *end != '\0') return false; /* Reject empty or partly numeric text. */
    *value = parsed;                          /* Return the parsed number. */
    return true;                              /* Report successful conversion. */
}

/* Convert text into an unsigned integer. */
static bool parse_u64(const char *text, uint64_t *value) 
{
    char *end = NULL;                         /* Store the first character not parsed. */
    unsigned long long parsed = strtoull(text, &end, 10); /* Parse base-10 integer text. */
    if (end == text || *end != '\0') return false; /* Reject invalid integer text. */
    *value = (uint64_t)parsed;                /* Store the parsed value. */
    return true;                              /* Report successful conversion. */
}

static bool parse_mesh(const char *text, int *width, int *height) /* Parse dimensions such as 3x3. */
{
    char extra;                               /* Detect unexpected trailing characters. */
    return sscanf(text, "%dx%d%c", width, height, &extra) == 2; /* Accept exactly two integer dimensions. */
}

static bool parse_arguments(int argc, char **argv, GlobalConfig *cfg, const char **csv_path, bool *traffic_sweep, bool *buffer_sweep, bool *network_sweep, bool *config_sweep) /* Apply command-line overrides. */
{
    int i;                                   /* Loop over command-line arguments. */
    *csv_path = "results/single_run.csv";    /* Use this CSV path unless the user selects another. */
    *traffic_sweep = false;                  /* Do not run traffic sweeps unless requested. */
    *buffer_sweep = false;                   /* Do not run buffer sweeps unless requested. */
    *network_sweep = false;                  /* Do not run network sweeps unless requested. */
    *config_sweep = false;                   /* Do not run parameter sweeps unless requested. */
    for (i = 1; i < argc; i++) {              /* Read one option at a time. */
        const char *option = argv[i];         /* Save this option name. */
        const char *value = NULL;             /* Save its following value when one is required. */
        double d;                             /* Temporary parsed floating-point value. */
        uint64_t u;                           /* Temporary parsed integer value. */
        if (strcmp(option, "--help") == 0) { print_help(argv[0]); return false; } /* Print help and stop argument processing. */
        if (strcmp(option, "--traffic-sweep") == 0) { *traffic_sweep = true; continue; } /* Enable traffic sweep. */
        if (strcmp(option, "--buffer-sweep") == 0) { *buffer_sweep = true; continue; } /* Enable buffer sweep. */
        if (strcmp(option, "--network-sweep") == 0) { *network_sweep = true; continue; } /* Enable network sweep. */
        if (strcmp(option, "--config-sweep") == 0) { *config_sweep = true; continue; } /* Enable parameter sweep. */
        if (strcmp(option, "--all-sweeps") == 0) { *traffic_sweep = true; *buffer_sweep = true; *network_sweep = true; *config_sweep = true; continue; } /* Enable all sweep groups. */
        if (i + 1 >= argc) { printf("Missing value after %s\n", option); return false; } /* Ensure this option has a value. */
        value = argv[++i];                    /* Consume the value that follows the option. */
        if (strcmp(option, "--traffic") == 0) { if (!traffic_parse(value, &cfg->traffic)) return false; } /* Parse traffic pattern. */
        else if (strcmp(option, "--mesh") == 0) { if (!parse_mesh(value, &cfg->mesh_w, &cfg->mesh_h)) return false; } /* Parse mesh dimensions. */
        else if (strcmp(option, "--cycles") == 0) { if (!parse_u64(value, &cfg->cycles)) return false; } /* Parse cycle count. */
        else if (strcmp(option, "--seed") == 0) { if (!parse_u64(value, &u)) return false; cfg->seed = (uint32_t)u; } /* Parse random seed. */
        else if (strcmp(option, "--vc-depth") == 0) { if (!parse_u64(value, &u)) return false; cfg->vc_depth = (uint32_t)u; } /* Parse VC depth. */
        else if (strcmp(option, "--injection-depth") == 0) { if (!parse_u64(value, &u)) return false; cfg->injection_depth = (uint32_t)u; } /* Parse local injection depth. */
        else if (strcmp(option, "--hop-limit") == 0) { if (!parse_u64(value, &u)) return false; cfg->hop_limit = (uint32_t)u; } /* Parse hop limit. */
        else if (strcmp(option, "--alpha") == 0) { if (!parse_double(value, &cfg->alpha)) return false; } /* Parse pheromone exponent. */
        else if (strcmp(option, "--beta") == 0) { if (!parse_double(value, &cfg->beta)) return false; } /* Parse selectivity factor. */
        else if (strcmp(option, "--rho") == 0) { if (!parse_double(value, &cfg->rho)) return false; } /* Parse lazy evaporation fraction. */
        else if (strcmp(option, "--q") == 0) { if (!parse_double(value, &cfg->reward_q)) return false; } /* Parse reward numerator Q. */
        else if (strcmp(option, "--tau-min") == 0) { if (!parse_double(value, &cfg->tau_min)) return false; } /* Parse minimum pheromone. */
        else if (strcmp(option, "--tau-max") == 0) { if (!parse_double(value, &cfg->tau_max)) return false; } /* Parse maximum pheromone. */
        else if (strcmp(option, "--tau-initial") == 0) { if (!parse_double(value, &cfg->tau_initial)) return false; } /* Parse initial pheromone. */
        else if (strcmp(option, "--age-step") == 0) { if (!parse_double(value, &cfg->age_step)) return false; } /* Parse aging score step. */
        else if (strcmp(option, "--injection-rate") == 0) { if (!parse_double(value, &cfg->injection_rate)) return false; } /* Parse traffic injection rate. */
        else if (strcmp(option, "--urgent-fraction") == 0) { if (!parse_double(value, &cfg->urgent_fraction)) return false; } /* Parse urgent fraction. */
        else if (strcmp(option, "--bulk-fraction") == 0) { if (!parse_double(value, &cfg->bulk_fraction)) return false; } /* Parse bulk fraction. */
        else if (strcmp(option, "--vth-base") == 0) { if (!parse_double(value, &cfg->neuron_vth_base)) return false; } /* Parse neuron base threshold. */
        else if (strcmp(option, "--theta-plus") == 0) { if (!parse_double(value, &cfg->theta_plus)) return false; } /* Parse neuron spike increment. */
        else if (strcmp(option, "--rho-th") == 0) { if (!parse_double(value, &cfg->rho_th)) return false; } /* Parse neuron threshold decay. */
        else if (strcmp(option, "--csv") == 0) { *csv_path = value; } /* Select output CSV. */
        else { printf("Unknown option: %s\n", option); return false; } /* Reject unknown options. */
        (void)d;                               /* Keep the temporary declaration harmless when not used. */
    }
    return true;                              /* All options were parsed successfully. */
}

static void csv_header(FILE *file) /* Write one consistent header for every experiment result. */
{
    fprintf(file, "label,traffic,mesh_w,mesh_h,cycles,vc_depth,injection_depth,alpha,beta,rho,q,generated_spikes,generated_bulk,injected_events,delivered_spikes,delivery_ratio,deposits_generated,deposits_completed,forwarded_events,blocked_transfers,source_backpressure,dropped_events,tau_updates,avg_latency,avg_hops,throughput,avg_vc_occupancy,max_vc_occupancy,max_injection_occupancy,max_router_events\n"); /* Name every result column. */
}

static void csv_row(FILE *file, const char *label, const GlobalConfig *cfg, const Mesh *mesh) /* Write one experiment's metrics. */
{
    double delivery = mesh->metrics.generated_spikes == 0 ? 0.0 : (double)mesh->metrics.delivered_spikes / (double)mesh->metrics.generated_spikes; /* Calculate spike delivery ratio. */
    double latency = mesh->metrics.delivered_spikes == 0 ? 0.0 : (double)mesh->metrics.total_spike_latency / (double)mesh->metrics.delivered_spikes; /* Calculate average latency. */
    double hops = mesh->metrics.delivered_spikes == 0 ? 0.0 : (double)mesh->metrics.total_spike_hops / (double)mesh->metrics.delivered_spikes; /* Calculate average hops. */
    double throughput = cfg->cycles == 0 ? 0.0 : (double)mesh->metrics.delivered_spikes / (double)cfg->cycles; /* Calculate delivered spikes per cycle. */
    double occupancy = mesh->metrics.occupancy_samples == 0 ? 0.0 : (double)mesh->metrics.occupancy_sum / (double)mesh->metrics.occupancy_samples; /* Calculate mean event occupancy. */
    fprintf(file, "%s,%s,%d,%d,%llu,%u,%u,%.4f,%.4f,%.4f,%.4f,%llu,%llu,%llu,%llu,%.6f,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%.6f,%.6f,%.6f,%.6f,%u,%u,%u\n", label, traffic_name(cfg->traffic), cfg->mesh_w, cfg->mesh_h, (unsigned long long)cfg->cycles, cfg->vc_depth, cfg->injection_depth, cfg->alpha, cfg->beta, cfg->rho, cfg->reward_q, (unsigned long long)mesh->metrics.generated_spikes, (unsigned long long)mesh->metrics.generated_bulk, (unsigned long long)mesh->metrics.injected_events, (unsigned long long)mesh->metrics.delivered_spikes, delivery, (unsigned long long)mesh->metrics.deposits_generated, (unsigned long long)mesh->metrics.deposits_completed, (unsigned long long)mesh->metrics.forwarded_events, (unsigned long long)mesh->metrics.blocked_transfers, (unsigned long long)mesh->metrics.source_backpressure, (unsigned long long)mesh->metrics.dropped_events, (unsigned long long)mesh->metrics.tau_updates, latency, hops, throughput, occupancy, mesh->metrics.max_vc_occupancy, mesh->metrics.max_injection_occupancy, mesh->metrics.max_router_events); /* Save configuration and performance in one row. */
}

static bool run_one(const char *label, const GlobalConfig *cfg, FILE *csv, bool verbose) /* Reset the mesh, simulate one case and optionally save it. */
{
    Mesh mesh;                               /* Create a fresh mesh for this independent experiment. */
    char message[160];                       /* Hold configuration-validation messages. */
    if (!config_validate(cfg, message, sizeof(message))) { printf("Invalid configuration: %s\n", message); return false; } /* Refuse invalid settings. */
    if (!mesh_init(&mesh, cfg)) { printf("Could not allocate mesh memory.\n"); return false; } /* Start with empty queues and fresh pheromone values. */
    mesh_run(&mesh, cfg);                    /* Execute the requested number of clock cycles. */
    if (verbose) mesh_print_summary(&mesh, cfg); /* Print detailed results for a normal single run. */
    if (csv != NULL) csv_row(csv, label, cfg, &mesh); /* Append this case to the CSV file. */
    mesh_destroy(&mesh);                     /* Free the mesh before the next experiment. */
    return true;                             /* Report successful completion. */
}


//write data (output) to csv file.
static FILE *open_csv(const char *path) /* Create a new CSV file and write its header. */
{
    FILE *file = fopen(path, "w");           /* Start a fresh result file for this experiment group. */
    if (file == NULL) { printf("Could not open CSV file: %s\n", path); return NULL; } /* Explain a file-open failure. */
    csv_header(file);                         /* Write the common result columns. */
    return file;                              /* Return the opened file. */
}


//test confirg 
static bool run_traffic_sweep(const GlobalConfig *base) /* Compare all traffic patterns from the same starting configuration. */
{
    const TrafficPattern patterns[] = {TRAFFIC_SINGLE, TRAFFIC_UNIFORM, TRAFFIC_HOTSPOT, TRAFFIC_BURSTY, TRAFFIC_MOVING_HOTSPOT}; /* List the five traffic patterns. */
    const char *labels[] = {"single", "uniform", "hotspot", "bursty", "moving_hotspot"}; /* Give each result a readable label. */
    size_t i;                                 /* Loop over traffic patterns. */
    FILE *file = open_csv("results/traffic_sweep.csv"); /* Create the traffic-sweep result file. */
    if (file == NULL) return false;           /* Stop if the CSV cannot be created. */
    for (i = 0; i < sizeof(patterns) / sizeof(patterns[0]); i++) { /* Run one clean experiment per pattern. */
        GlobalConfig cfg = *base;             /* Restore the same baseline settings before this case. */
        cfg.traffic = patterns[i];            /* Change only the traffic pattern. */
        if (!run_one(labels[i], &cfg, file, false)) { fclose(file); return false; } /* Run and save this case. */
    }
    fclose(file);                             /* Close the completed results file. */
    return true;                              /* Report that all traffic cases completed. */
}


//test config

static bool run_buffer_sweep(const GlobalConfig *base) /* Compare virtual-channel depths. */
{
    const uint32_t depths[] = {2, 4, 8, 16};  /* Test the buffer depths used in the experiment plan. */
    size_t i;                                 /* Loop over depths. */
    FILE *file = open_csv("results/buffer_sweep.csv"); /* Create the buffer-sweep CSV. */
    if (file == NULL) return false;           /* Stop if file creation failed. */
    for (i = 0; i < sizeof(depths) / sizeof(depths[0]); i++) { /* Run one independent mesh for each depth. */
        GlobalConfig cfg = *base;             /* Restore the same starting configuration. */
        cfg.vc_depth = depths[i];              /* Change only the neighbour VC depth. */
        if (!run_one("buffer_depth", &cfg, file, false)) { fclose(file); return false; } /* Run and record the case. */
    }
    fclose(file);                             /* Close the CSV after all depths. */
    return true;                              /* Report success. */
}


//test config
static bool run_network_sweep(const GlobalConfig *base) /* Compare mesh sizes. */
{
    const int sizes[] = {2, 3, 4, 5};         /* Test 2x2, 3x3, 4x4 and 5x5 networks. */
    size_t i;                                 /* Loop over mesh sizes. */
    FILE *file = open_csv("results/network_sweep.csv"); /* Create the network-sweep CSV. */
    if (file == NULL) return false;           /* Stop if file creation failed. */
    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) { /* Run one independent network size. */
        GlobalConfig cfg = *base;             /* Restore the same starting configuration. */
        cfg.mesh_w = sizes[i];                /* Set mesh width. */
        cfg.mesh_h = sizes[i];                /* Set mesh height. */
        if (!run_one("mesh_size", &cfg, file, false)) { fclose(file); return false; } /* Run and record the case. */
    }
    fclose(file);                             /* Close the network-sweep CSV. */
    return true;                              /* Report success. */
}


//test config
static bool run_config_sweep(const GlobalConfig *base) /* Change one routing parameter at a time. */
{
    const double alpha_values[] = {0.0, 0.5, 1.0, 2.0, 3.0}; /* Alpha is the pheromone exponent in the PDF. */
    const double beta_values[] = {0.3, 0.5, 0.7, 0.9, 1.0}; /* Beta is a relative eligibility threshold in (0,1]. */
    const double rho_values[] = {0.02, 0.05, 0.10, 0.20, 0.30}; /* Test lazy evaporation rates. */
    const double q_values[] = {2.0, 5.0, 10.0, 15.0, 20.0}; /* Test Q values for delta = Q / latency. */
    size_t i;                                 /* Loop over values in each sweep. */
    FILE *file = open_csv("results/configuration_sweep.csv"); /* Create the configuration-sweep CSV. */
    if (file == NULL) return false;           /* Stop if file creation failed. */
    for (i = 0; i < sizeof(alpha_values) / sizeof(alpha_values[0]); i++) { GlobalConfig cfg = *base; cfg.alpha = alpha_values[i]; if (!run_one("alpha", &cfg, file, false)) { fclose(file); return false; } } /* Sweep alpha only. */
    for (i = 0; i < sizeof(beta_values) / sizeof(beta_values[0]); i++) { GlobalConfig cfg = *base; cfg.beta = beta_values[i]; if (!run_one("beta", &cfg, file, false)) { fclose(file); return false; } } /* Sweep beta only. */
    for (i = 0; i < sizeof(rho_values) / sizeof(rho_values[0]); i++) { GlobalConfig cfg = *base; cfg.rho = rho_values[i]; if (!run_one("rho", &cfg, file, false)) { fclose(file); return false; } } /* Sweep rho only. */
    for (i = 0; i < sizeof(q_values) / sizeof(q_values[0]); i++) { GlobalConfig cfg = *base; cfg.reward_q = q_values[i]; if (!run_one("reward_q", &cfg, file, false)) { fclose(file); return false; } } /* Sweep Q only. */
    fclose(file);                             /* Close the configuration results file. */
    return true;                              /* Report success. */
}

/* Program entry point: load config, then run a test or experiment batch. */
int main(int argc, char **argv) 
{
    GlobalConfig cfg;                         /* Local copy of all run-time-editable global settings. */
    char message[160];                        /* Hold validation messages. */
    const char *csv_path;                     /* Store the selected single-run CSV path. */
    bool traffic_sweep;                       /* Store whether traffic sweep was requested. */
    bool buffer_sweep;                        /* Store whether buffer sweep was requested. */
    bool network_sweep;                       /* Store whether network sweep was requested. */
    bool config_sweep;                        /* Store whether parameter sweep was requested. */
    bool any_sweep;                            /* Identify whether at least one sweep is active. */
    config_reset_defaults(&g_cfg);             /* Initialize the shared global configuration to defaults. */
    cfg = g_cfg;                               /* Copy defaults into this run's editable configuration. */
    if (!parse_arguments(argc, argv, &cfg, &csv_path, &traffic_sweep, &buffer_sweep, &network_sweep, &config_sweep)) return 1; /* Read all run-time overrides. */
    any_sweep = traffic_sweep || buffer_sweep || network_sweep || config_sweep; /* Check whether this is a sweep batch. */
    if (!config_validate(&cfg, message, sizeof(message))) { printf("Configuration error: %s\n", message); return 1; } /* Validate all selected settings. */
    config_print(&cfg);                        /* Print the baseline settings used by this invocation. */
    if (any_sweep) {                           /* Run each requested experiment group independently. */
        bool ok = true;                        /* Track whether every requested sweep completes. */
        if (traffic_sweep) ok = run_traffic_sweep(&cfg) && ok; /* Run traffic patterns. */
        if (buffer_sweep) ok = run_buffer_sweep(&cfg) && ok; /* Run VC-depth cases. */
        if (network_sweep) ok = run_network_sweep(&cfg) && ok; /* Run mesh-size cases. */
        if (config_sweep) ok = run_config_sweep(&cfg) && ok; /* Run alpha/beta/rho/Q cases. */
        if (ok) printf("All requested sweeps completed. See the results/ folder.\n"); /* Confirm successful batch execution. */
        return ok ? 0 : 1;                     /* Return failure if any sweep failed. */
    }
    {
        FILE *csv = open_csv(csv_path);         /* Open a CSV for this single run. */
        bool ok;                                /* Store the simulation result. */
        if (csv == NULL) return 1;              /* Stop if the output path is not writable. */
        ok = run_one("single_run", &cfg, csv, true); /* Run the mesh and print its performance summary. */
        fclose(csv);                            /* Close the result file. */
        return ok ? 0 : 1;                     /* Return the run status to the shell. */
    }
}
