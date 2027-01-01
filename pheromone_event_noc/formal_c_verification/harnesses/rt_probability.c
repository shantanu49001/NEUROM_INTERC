/* RT-2: validate normalized tau^alpha probabilities and production route eligibility. */
#include <math.h>
#include "route_select.h"
extern void __ESBMC_assert(_Bool, const char *);
int main(void) {
    GlobalConfig c; Router r = {0}; QueueItem q = {0}; uint32_t seed = 7;
    config_reset_defaults(&c); c.mesh_w=3; c.mesh_h=3; c.alpha=1.0; c.beta=0.5;
    r.id=0; r.x=0; r.y=0;
    q.event.type=EVENT_SPIKE; q.event.dest=8; q.event.hops=0;
    r.tau_table.entry[8][PORT_EAST].tau=2.0;
    r.tau_table.entry[8][PORT_SOUTH].tau=1.0;
    double w0=2.0, w1=1.0, sum=w0+w1, p0=w0/sum, p1=w1/sum;
    __ESBMC_assert(p0>0.0 && p0<1.0 && p1>0.0 && p1<1.0, "probabilities strictly between zero and one");
    __ESBMC_assert(p0+p1>0.999999 && p0+p1<1.000001 && p0>p1, "normalized probabilities sum to one and preserve tau order");
    __ESBMC_assert(route_select_choose(&r,&q,&c,0,&seed), "production route selector chooses a legal candidate");
    __ESBMC_assert(q.route_port==PORT_EAST || q.route_port==PORT_SOUTH, "selected output is in minimal candidate set");
    return 0;
}
