#ifndef ACO_NOC_ROUTING_H
#define ACO_NOC_ROUTING_H

#include "common.h"
#include "spike.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int valid;
    int at_destination;
    Port selected_port;
    uint8_t candidate_mask;
    double score[4];
    double selected_score;
    double selected_tau;
    size_t selected_free_space;
} RouteDecision;

/* Only legal Manhattan-progress ports are considered. No crowding factor. */
RouteDecision routing_choose(const Spike *spike, int x, int y,
                              const double tau[4],
                              const size_t free_space[4],
                              const int connected[4],
                              double alpha, double beta,
                              size_t fifo_depth);

#endif
