/* Create [backward DEPOSIT] events and apply them at routers on the [recorded path.]
 * output_port.c creates a [deposit at the spike destination]; router.c handles deposit arrivals.
 * tau_table.c to evaporate and reinforce exactly the destination/output-port entry used by the spike.
 */
#include "deposit_handler.h"               /* Declare deposit creation and receive handling. */
#include "mesh_top.h"                      /* Schedule the backward event into the mesh. */
#include "tau_table.h"                     /* Apply the local pheromone update. */

/* Generate a deposit when a spike reaches its destination. */
bool deposit_handler_create(Mesh *mesh, Router *router, const Event *spike, uint64_t now) 
{
    Event deposit;                          /* Build a new backward deposit event. */
    double latency;                         /* Store end-to-end spike latency. */
    double reward_scale;                    /* Store the optional event-class reward multiplier. */
    uint32_t path_index;                     /* Copy the bounded recorded path without a libc memcpy call. */

    /* Bulk/deposit events do not earn a spike reward. */
    if (spike->type != EVENT_SPIKE && spike->type != EVENT_SPIKE_URGENT) return true; 
    if (spike->path_len == 0) return true;   /* A local source-to-same-router event has no path to reinforce. */
    if (spike->path_len > MAX_HOPS) return false; /* Reject malformed path lengths before reading or copying the fixed array. */
   
    deposit = (Event){0};                   /* Clear all fields before creating the new message. */
    deposit.id = mesh->next_event_id++;     /* Give the backward deposit its own event ID. */
    deposit.type = EVENT_DEPOSIT;           /* Mark the message as a high-priority backward deposit. */
    deposit.src = router->id;               /* The deposit is created at the spike destination. */
    deposit.dest = spike->src;              /* The deposit returns toward the original source router. */
    deposit.learn_dest = spike->dest;        /* Each router updates its table entry for the original spike destination. */
    deposit.created_cycle = spike->created_cycle; /* Preserve original spike time for traceability. */
    deposit.send_cycle = now;               /* Record when the deposit event was created. */
    deposit.path_len = spike->path_len;      /* Copy the path length that the spike travelled. */
    for (path_index = 0; path_index < spike->path_len; ++path_index) deposit.path[path_index] = spike->path[path_index]; /* Copy each bounded router/port record. */
    deposit.deposit_pos = (int)deposit.path_len - 1; /* Start at the last router on the forward path. */
    latency = (double)(now - spike->created_cycle); /* Calculate end-to-end latency in cycles. */
    if (latency < 1.0) latency = 1.0;        /* Avoid division by zero for same-cycle delivery. */
    reward_scale = spike->type == EVENT_SPIKE_URGENT ? mesh->cfg->urgent_reward_scale : mesh->cfg->normal_reward_scale; /* Apply the configured priority reward extension. */
    deposit.reward = (mesh->cfg->reward_q / latency) * reward_scale; /* Use the PDF reward Q/latency with optional urgent scaling. */
    if (!mesh_schedule_local(mesh, router->id, &deposit)) return false; /* Keep the delivered spike queued if the bounded local deposit staging is full. */
    mesh->metrics.deposits_generated++;     /* Count one backward deposit only after it is successfully staged. */
    return true;                             /* The deposit will enter the local DEPOSIT VC next cycle. */
}

bool deposit_handler_on_receive(Router *router, Event *event, uint64_t now, const GlobalConfig *cfg, MeshMetrics *metrics) /* Update tau when a backward deposit reaches a recorded router. */
{
    /* Store the forward-path record being reinforced. */
    PathStep step;                          
    if (event->type != EVENT_DEPOSIT) return true; /* Non-deposit events do not use this handler. */
    if (event->path_len > MAX_HOPS) return false; /* Reject a path length larger than the fixed Event.path array. */
    if (event->deposit_pos < 0) return false; /* A completed deposit must not be queued again. */
    if (event->deposit_pos >= (int)event->path_len) return false; /* Reject a malformed path index. */
    
    step = event->path[event->deposit_pos];  /* Read the router and output port used by the original spike. */
    if (step.router_id != router->id) return false; /* A deposit must arrive at the expected path router. */
   
    tau_table_deposit(&router->tau_table, event->learn_dest, step.out_port, now, event->reward, cfg); /* Evaporate this entry, then add the reward. */
    metrics->tau_updates++;                 /* Count the router-local reinforcement. */
    event->deposit_pos--;                   /* Move the deposit pointer one step toward the source. */
    if (event->deposit_pos < 0) {             /* The source router has applied the final update. */
        metrics->deposits_completed++;      /* Count the completed backward trip. */
        return false;                       /* Consume the event instead of storing it. */
    }
    return true;                            /* Keep the deposit so it can continue backward. */
}
