/* AR-1/AR-2: production age update and arbiter score eventually overcome fresh DEPOSIT. */
#include "arbiter.h"
#include "input_vcs.h"
extern void __ESBMC_assert(_Bool, const char *);
int main(void) {
    GlobalConfig c; Router r = {0}; Event bulk={0}, dep={0}; unsigned int i;
    config_reset_defaults(&c); c.vc_depth=4; c.injection_depth=4; c.age_step=0.5; c.max_event_age=100;
    input_vcs_init(&r.input_vcs,&c);
    bulk.type=EVENT_BULK; bulk.id=1; dep.type=EVENT_DEPOSIT; dep.id=2;
    __ESBMC_assert(input_vcs_enqueue(&r.input_vcs,EVENT_BULK,PORT_LOCAL,&bulk), "bulk enqueue succeeds");
    for(i=0;i<7;i++) input_vcs_age_all(&r.input_vcs,&c);
    __ESBMC_assert(input_vcs_enqueue(&r.input_vcs,EVENT_DEPOSIT,PORT_NORTH,&dep), "fresh deposit enqueue succeeds after bulk has waited");
    arbiter_prepare_scores(&r,&c);
    QueueItem *b=input_vcs_peek(&r.input_vcs,EVENT_BULK,PORT_LOCAL);
    QueueItem *d=input_vcs_peek(&r.input_vcs,EVENT_DEPOSIT,PORT_NORTH);
    __ESBMC_assert(b && d && b->priority_score>d->priority_score, "aged BULK outranks fresh DEPOSIT after seven waits");
    return 0;
}
