#ifndef ACO_NOC_ROUTER_H
#define ACO_NOC_ROUTER_H

#include "common.h"
#include "fifo.h"
#include "pheromone.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int x;
    int y;
    Fifo input[INPUT_COUNT]; /* N, S, E, W, LOCAL input queues */
    uint8_t last_selected_port;
    uint8_t last_request_valid;
    uint8_t last_transfer;
    uint8_t last_blocked;
    uint8_t last_neuron_fire;
    uint8_t last_traffic_hit;
    uint8_t last_inject_valid;
    uint8_t last_inject_ready;
    uint8_t last_inject_accepted;
    uint32_t last_spike_id;
    uint8_t last_dst_x;
    uint8_t last_dst_y;
} Router;

int router_init(Router *r, int x, int y, size_t fifo_depth);
size_t router_total_occupancy(const Router *r);

#endif
