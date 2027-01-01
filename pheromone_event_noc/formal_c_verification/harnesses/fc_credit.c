/* FC-1: production credit checks keep every depth-four VC within bounds. */
#include "input_vcs.h"
extern unsigned int nondet_uint(void);
extern void __ESBMC_assume(_Bool);
extern void __ESBMC_assert(_Bool, const char *);
int main(void) {
    GlobalConfig c; InputVCs v={0}; Event e={0}; unsigned int i, op;
    config_reset_defaults(&c); c.vc_depth=4; c.injection_depth=4; input_vcs_init(&v,&c);
    e.type=EVENT_SPIKE; e.id=44;
    for(i=0;i<12;i++) {
        op=nondet_uint(); __ESBMC_assume(op<=1);
        if(op==0) (void)input_vcs_enqueue(&v,EVENT_SPIKE,PORT_EAST,&e);
        else input_vcs_pop(&v,EVENT_SPIKE,PORT_EAST);
        __ESBMC_assert(v.vc[EVENT_SPIKE][PORT_EAST].count<=4, "VC occupancy never exceeds depth four");
        __ESBMC_assert(v.vc[EVENT_SPIKE][PORT_EAST].count<=v.vc[EVENT_SPIKE][PORT_EAST].depth, "credit invariant");
    }
    return 0;
}
