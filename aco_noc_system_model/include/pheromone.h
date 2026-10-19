#ifndef ACO_NOC_PHEROMONE_H
#define ACO_NOC_PHEROMONE_H

#include "common.h"
#include <stdint.h>

typedef struct {
    double tau[MAX_MESH_DIM][MAX_MESH_DIM][4];
    uint32_t idle_age[MAX_MESH_DIM][MAX_MESH_DIM][4];
    uint64_t update_count;
} Pheromone;

void pheromone_init(Pheromone *p, int width, int height, double initial_tau);
double pheromone_get(const Pheromone *p, int dst_x, int dst_y, Port port);
void pheromone_deposit(Pheromone *p, int dst_x, int dst_y, Port port,
                       double amount, double maximum);
void pheromone_tick(Pheromone *p, int width, int height,
                    uint32_t evaporation_period, double decay_fraction);
void pheromone_min_max(const Pheromone *p, int width, int height,
                       double *min_out, double *max_out);

#endif
