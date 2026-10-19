#include "pheromone.h"
#include <float.h>
#include <string.h>

void pheromone_init(Pheromone *p, int width, int height, double initial_tau)
{
    int x, y, port;
    if (!p) return;
    memset(p, 0, sizeof(*p));
    if (initial_tau < 0.0) initial_tau = 0.0;
    for (y = 0; y < height; ++y) {
        for (x = 0; x < width; ++x) {
            for (port = 0; port < 4; ++port) p->tau[y][x][port] = initial_tau;
        }
    }
}

double pheromone_get(const Pheromone *p, int dst_x, int dst_y, Port port)
{
    if (!p || dst_x < 0 || dst_x >= MAX_MESH_DIM ||
        dst_y < 0 || dst_y >= MAX_MESH_DIM || !port_is_directional(port)) return 0.0;
    return p->tau[dst_y][dst_x][(int)port];
}

void pheromone_deposit(Pheromone *p, int dst_x, int dst_y, Port port,
                       double amount, double maximum)
{
    double *tau;
    if (!p || dst_x < 0 || dst_x >= MAX_MESH_DIM ||
        dst_y < 0 || dst_y >= MAX_MESH_DIM || !port_is_directional(port)) return;
    if (amount < 0.0) amount = 0.0;
    if (maximum < 0.0) maximum = 0.0;
    tau = &p->tau[dst_y][dst_x][(int)port];
    *tau += amount;
    if (*tau > maximum) *tau = maximum;
    p->idle_age[dst_y][dst_x][(int)port] = 0;
    p->update_count++;
}

void pheromone_tick(Pheromone *p, int width, int height,
                    uint32_t evaporation_period, double decay_fraction)
{
    int x, y, port;
    if (!p) return;
    if (evaporation_period == 0) evaporation_period = 1;
    if (decay_fraction < 0.0) decay_fraction = 0.0;
    if (decay_fraction > 1.0) decay_fraction = 1.0;
    for (y = 0; y < height; ++y) {
        for (x = 0; x < width; ++x) {
            for (port = 0; port < 4; ++port) {
                uint32_t *age = &p->idle_age[y][x][port];
                if (*age < UINT32_MAX) (*age)++;
                if (*age >= evaporation_period) {
                    p->tau[y][x][port] *= (1.0 - decay_fraction);
                    *age = 0;
                }
            }
        }
    }
}

void pheromone_min_max(const Pheromone *p, int width, int height,
                       double *min_out, double *max_out)
{
    int x, y, port;
    double minimum = DBL_MAX, maximum = 0.0;
    if (!p) { if (min_out) *min_out = 0.0; if (max_out) *max_out = 0.0; return; }
    for (y = 0; y < height; ++y) {
        for (x = 0; x < width; ++x) {
            for (port = 0; port < 4; ++port) {
                double value = p->tau[y][x][port];
                if (value < minimum) minimum = value;
                if (value > maximum) maximum = value;
            }
        }
    }
    if (minimum == DBL_MAX) minimum = 0.0;
    if (min_out) *min_out = minimum;
    if (max_out) *max_out = maximum;
}
