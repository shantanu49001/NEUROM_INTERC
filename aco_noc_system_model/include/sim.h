#ifndef ACO_NOC_SIM_H
#define ACO_NOC_SIM_H

#include "mesh.h"
#include "vcd.h"
#include <stdio.h>
#include <stdint.h>

#define MAX_TRAFFIC_SCHEDULE 32

typedef struct {
    uint32_t cycle;
    uint8_t has_alpha, has_beta, has_vth, has_pattern;
    uint8_t has_hotspot_x, has_hotspot_y;
    double alpha, beta;
    uint32_t vth;
    TrafficPattern pattern;
    int hotspot_x, hotspot_y;
} ScheduleEvent;

typedef struct {
    int width, height;
    size_t fifo_depth;
    uint32_t cycles;
    uint32_t vth;
    uint32_t injection_per_mille; /* 0..1000 hit probability per source/cycle */
    uint32_t seed;
    double alpha, beta;
    double initial_pheromone;
    double pheromone_deposit;
    double pheromone_max;
    double pheromone_decay_fraction; /* 0.0..1.0 */
    uint32_t evaporation_period;
    TrafficPattern pattern;
    int hotspot_x, hotspot_y;
    uint32_t moving_period;
    uint32_t burst_period;
    uint32_t burst_on_cycles;
    int single_dst_x, single_dst_y;
    int trace_x, trace_y;
    ScheduleEvent schedule[MAX_TRAFFIC_SCHEDULE];
    size_t schedule_count;
    int quiet;
} SimConfig;

typedef struct {
    uint64_t generated;
    uint64_t injected;
    uint64_t delivered;
    uint64_t dropped;
    uint64_t transfers;
    uint64_t blocked_transfers;
    uint64_t full_blocked_transfers;
    uint64_t collision_events;
    uint64_t collision_blocked_requests;
    uint64_t collision_blocked_cycles;
    uint64_t congestion_episodes;
    uint64_t latency_sum;
    uint32_t latency_max;
    uint64_t latency_samples;
    uint64_t queue_wait_sum;
    uint32_t queue_wait_max;
    uint64_t queue_wait_samples;
    uint64_t queue_occupancy_sum;
    uint64_t queue_occupancy_samples;
    size_t queue_occupancy_max;
    uint64_t hop_histogram[HOP_HIST_BINS];
    uint32_t max_hops;
    uint64_t pheromone_updates;
    uint64_t cycles_with_traffic;
    uint64_t illegal_route_decisions;
    uint64_t duplicate_deliveries;
} SimMetrics;

typedef struct {
    SimConfig cfg;
    Mesh mesh;
    MeshPlan plan;
    SimMetrics metrics;
    uint32_t cycle;
    uint32_t rng_state;
    uint32_t next_spike_id;
    uint16_t hit_accum[MAX_MESH_DIM][MAX_MESH_DIM];
    uint8_t was_congested;
    FILE *metrics_fp;
    FILE *events_fp;
    FILE *summary_fp;
    VcdWriter vcd;
    int outputs_open;
    int invariant_failed;
    uint32_t *delivered_id_table;
    size_t delivered_id_capacity;
    size_t delivered_id_count;
    char output_prefix[MAX_PATH_LEN];
} Simulation;

void sim_default_config(SimConfig *cfg);
int sim_validate_config(const SimConfig *cfg, char *error, size_t error_size);
void sim_print_config(const SimConfig *cfg, const char *label);
int sim_init(Simulation *s, const SimConfig *cfg, const char *output_prefix);
int sim_step(Simulation *s);
int sim_run(Simulation *s);
void sim_close(Simulation *s);
int sim_load_schedule_csv(SimConfig *cfg, const char *path, char *error, size_t error_size);
uint32_t sim_random(Simulation *s);

#endif
