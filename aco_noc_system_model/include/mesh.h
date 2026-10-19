#ifndef ACO_NOC_MESH_H
#define ACO_NOC_MESH_H

#include "common.h"
#include "router.h"
#include "routing.h"
#include <stdint.h>

/* One generated neuron output before it is accepted into the source FIFO. */
typedef struct {
    uint8_t valid;
    uint8_t accepted;
    uint8_t ready;
    Spike spike;
} InjectionEvent;

typedef struct {
    uint8_t valid;
    uint8_t accepted;
    uint8_t collision;
    uint8_t blocked_full;
    uint8_t delivered;
    uint8_t input_port;
    uint8_t output_port;
    uint32_t spike_id;
    uint8_t dst_x, dst_y;
    uint32_t enqueue_cycle;
    Spike spike_snapshot;
    RouteDecision route;
} TransferRequest;

typedef struct {
    TransferRequest request[MAX_MESH_DIM][MAX_MESH_DIM][INPUT_COUNT];
    InjectionEvent injection[MAX_MESH_DIM][MAX_MESH_DIM];
    uint8_t traffic_hit[MAX_MESH_DIM][MAX_MESH_DIM];
    uint8_t neuron_fire[MAX_MESH_DIM][MAX_MESH_DIM];
    uint32_t transfers_this_cycle;
    uint32_t delivered_this_cycle;
    uint32_t blocked_this_cycle;
    uint32_t full_blocked_this_cycle;
    uint32_t collision_events_this_cycle;
    uint32_t collision_requests_this_cycle;
    uint8_t any_collision_this_cycle;
} MeshPlan;

typedef struct {
    int width;
    int height;
    size_t fifo_depth;
    Router router[MAX_MESH_DIM][MAX_MESH_DIM];
    Pheromone pheromone;
} Mesh;

int mesh_init(Mesh *m, int width, int height, size_t fifo_depth,
              double initial_pheromone);
int mesh_connected(const Mesh *m, int x, int y, Port p);
Router *mesh_neighbor(Mesh *m, int x, int y, Port p);
const Router *mesh_neighbor_const(const Mesh *m, int x, int y, Port p);
size_t mesh_output_free_space(const Mesh *m, int x, int y, Port p);
void mesh_evaluate(Mesh *m, MeshPlan *plan, double alpha, double beta);
void mesh_commit(Mesh *m, MeshPlan *plan, uint32_t cycle,
                 uint32_t evaporation_period, double decay_fraction,
                 double pheromone_deposit, double pheromone_max,
                 uint64_t *delivered_total, uint64_t *latency_sum,
                 uint32_t *latency_max, uint64_t *queue_wait_sum,
                 uint32_t *queue_wait_max, uint64_t *queue_wait_samples,
                 uint64_t *hop_histogram, uint64_t *pheromone_updates,
                 uint32_t *max_hops);
size_t mesh_total_occupancy(const Mesh *m);
void mesh_occupancy_stats(const Mesh *m, uint64_t *sum, size_t *max_value,
                          size_t *congested_queues, size_t *queue_count);

#endif
