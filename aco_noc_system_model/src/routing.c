#include "routing.h"
#include <string.h>

RouteDecision routing_choose(const Spike *spike, int x, int y,
                              const double tau[4],
                              const size_t free_space[4],
                              const int connected[4],
                              double alpha, double beta,
                              size_t fifo_depth)
{
    RouteDecision d;
    int dx, dy, p;
    double best = -1.0e300;
    memset(&d, 0, sizeof(d));
    d.selected_port = PORT_NONE;
    d.selected_score = -1.0e300;
    if (!spike) return d;
    if (x == (int)spike->dst_x && y == (int)spike->dst_y) {
        d.valid = 1;
        d.at_destination = 1;
        d.selected_port = PORT_LOCAL;
        d.selected_score = 0.0;
        return d;
    }

    dx = (int)spike->dst_x - x;
    dy = (int)spike->dst_y - y;
    for (p = PORT_NORTH; p <= PORT_WEST; ++p) {
        int progresses = 0;
        double tau_norm, free_norm, score;
        switch ((Port)p) {
            case PORT_NORTH: progresses = dy > 0; break;
            case PORT_SOUTH: progresses = dy < 0; break;
            case PORT_EAST:  progresses = dx > 0; break;
            case PORT_WEST:  progresses = dx < 0; break;
            default: break;
        }
        if (!progresses || !connected[p]) continue;
        d.candidate_mask |= (uint8_t)(1U << p);
        tau_norm = tau ? tau[p] : 0.0;
        if (tau_norm < 0.0) tau_norm = 0.0;
        if (tau_norm > 1.0) tau_norm = 1.0;
        free_norm = (fifo_depth > 0) ? (double)free_space[p] / (double)fifo_depth : 0.0;
        if (free_norm < 0.0) free_norm = 0.0;
        if (free_norm > 1.0) free_norm = 1.0;
        score = alpha * tau_norm + beta * free_norm;
        d.score[p] = score;
        if (score > best) {
            best = score;
            d.selected_port = (Port)p;
            d.selected_score = score;
            d.selected_tau = tau ? tau[p] : 0.0;
            d.selected_free_space = free_space[p];
        }
    }
    d.valid = (d.selected_port != PORT_NONE);
    return d;
}
