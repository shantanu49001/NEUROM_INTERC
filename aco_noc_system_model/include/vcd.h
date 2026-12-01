#ifndef ACO_NOC_VCD_H
#define ACO_NOC_VCD_H

#include "mesh.h"
#include <stdio.h>
#include <stdint.h>

#define VCD_MAX_SIGNALS 6000
#define VCD_NAME_LEN 96
#define VCD_ID_LEN 8

typedef struct {
    char name[VCD_NAME_LEN];
    char id[VCD_ID_LEN];
    unsigned width;
} VcdSignal;

typedef struct {
    FILE *fp;
    VcdSignal signal[VCD_MAX_SIGNALS];
    int signal_count;
    int clk, reset, cycle, pattern, alpha_scaled, beta_scaled, vth;
    int injection_rate, hotspot_x, hotspot_y, generated, injected, delivered;
    int waiting, dropped, transfers, link_utilization_x1000, blocked, full_blocked, collision_events;
    int collision_requests, collision_cycles, queue_occ_max, queue_occ_avg_x1000;
    int latency_avg_x1000, latency_max, queue_wait_avg_x1000, queue_wait_max;
    int pheromone_min_x10000, pheromone_max_x10000, pheromone_updates;
    int trace_hit, trace_fire, trace_inject_valid, trace_inject_ready;
    int trace_inject_accepted, trace_selected_port, trace_req_valid;
    int trace_transfer, trace_blocked, trace_collision, trace_spike_id;
    int trace_src_x, trace_src_y, trace_current_x, trace_current_y;
    int trace_hop_count, trace_generation_cycle;
    int trace_inject_spike_id, trace_inject_src_x, trace_inject_src_y;
    int trace_inject_dst_x, trace_inject_dst_y;
    int trace_dst_x, trace_dst_y, trace_local_occupancy, trace_tau_x10000;
    int trace_free_space, trace_route_score_x1000;
    int queue_occ[MAX_MESH_DIM][MAX_MESH_DIM][INPUT_COUNT];
    int router_fire[MAX_MESH_DIM][MAX_MESH_DIM];
    int router_hit[MAX_MESH_DIM][MAX_MESH_DIM];
    int router_selected_port[MAX_MESH_DIM][MAX_MESH_DIM];
    int router_transfer[MAX_MESH_DIM][MAX_MESH_DIM];
    int router_blocked[MAX_MESH_DIM][MAX_MESH_DIM];
} VcdWriter;

int vcd_open(VcdWriter *v, const char *path, const Mesh *mesh,
             int trace_x, int trace_y);
void vcd_dump_cycle(VcdWriter *v, uint32_t cycle, const Mesh *mesh,
                    const MeshPlan *plan, TrafficPattern pattern,
                    double alpha, double beta, uint32_t vth,
                    uint32_t injection_rate, int hotspot_x, int hotspot_y,
                    uint64_t generated, uint64_t injected, uint64_t delivered,
                    uint64_t dropped, uint64_t waiting, uint64_t transfers, double link_utilization,
                    uint64_t blocked, uint64_t full_blocked,
                    uint64_t collision_events, uint64_t collision_requests,
                    uint64_t collision_cycles, size_t queue_occ_max,
                    double queue_occ_avg, double latency_avg,
                    uint32_t latency_max, double queue_wait_avg,
                    uint32_t queue_wait_max, double pheromone_min,
                    double pheromone_max, uint64_t pheromone_updates,
                    int trace_x, int trace_y);
void vcd_close(VcdWriter *v);

#endif
