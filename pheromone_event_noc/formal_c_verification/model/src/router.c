/*  Coordinate the blocks inside one router from the page-5 architecture.
 *mesh_top.c once per router per simulation cycle.
 * CALLS: input_vcs, arbiter, route_select, output_port, deposit_handler and the local tau table.
 */
#include "router.h"                         /* Declare the router operations. */
#include "input_vcs.h"                     /* Store, inspect, age and remove input events. */
#include "route_select.h"                  /* Select one preferred output for each VC head. */
#include "arbiter.h"                       /* Resolve requests independently for each output. */
#include "output_port.h"
#include "deposit_handler.h"                   /* Transfer a selected event or deliver it locally. */
#include "tau_table.h"                     /* Initialize this router's local pheromone state. */

void router_init(Router *router, int id, const GlobalConfig *cfg) /* Initialize one router's local state. */
{
    router->id = id;                         /* Store the row-major router ID. */
    router->x = id % cfg->mesh_w;             /* Convert the router ID into a column coordinate. */
    router->y = id / cfg->mesh_w;             /* Convert the router ID into a row coordinate. */
    input_vcs_init(&router->input_vcs, cfg);  /* Create the four event classes across five input ports. */
    tau_table_init(&router->tau_table, cfg); /* Initialize this router's private destination/port pheromone table. */
}

void router_receive(Router *router, Port in_port, Event *event, uint64_t now, const GlobalConfig *cfg, MeshMetrics *metrics) /* Accept an event from a link or local source. */
{
    if (event->type == EVENT_DEPOSIT && in_port != PORT_LOCAL) { /* A returning deposit updates a path router, not its destination of creation. */
        if (!deposit_handler_on_receive(router, event, now, cfg, metrics)) { /* A completed deposit is consumed; a malformed one is rejected. */
            if (event->deposit_pos >= 0) metrics->dropped_events++; /* Count a bad path that did not reach its expected router. */
            return; /* Do not place a completed or invalid deposit into a VC. */
        }
    }
    if (!input_vcs_enqueue(&router->input_vcs, event->type, in_port, event)) metrics->dropped_events++; /* Enqueue if space exists; count an unexpected overflow. */
}

void router_age_queues(Router *router, const GlobalConfig *cfg) /* Increase age for every event still waiting in this router. */
{
    input_vcs_age_all(&router->input_vcs, cfg); /* Aging is local to this router and resets on the next router arrival. */
}

void router_process(Router *router, Mesh *mesh, const GlobalConfig *cfg) /* Run route selection, arbitration and output for one router. */
{
    ArbiterWinner winners[OUTPUT_PORT_COUNT]; /* Hold at most one winning event for each output port. */
    int type;                                /* Loop over event classes. */
    int in;                                  /* Loop over the five input ports. */
    int out;                                 /* Loop over the five output ports. */

    arbiter_prepare_scores(router, cfg);     /* First compute priority-plus-aging scores, matching the router hierarchy. */

    for (type = 0; type < EVENT_TYPE_COUNT; type++) { /* Examine the head event of each event-class VC. */
        for (in = 0; in < INPUT_PORT_COUNT; in++) { /* Examine every input port's VC for this class. */
            QueueItem *item = input_vcs_peek(&router->input_vcs, (EventType)type, (Port)in); /* Read this VC's head without removing it. */
            if (item == NULL) continue;        /* Skip an empty virtual channel. */
            if (!item->route_valid) {          /* Route each queued head once and keep its choice while blocked. */
                if (!route_select_choose(router, item, cfg, mesh->cycle, &mesh->rng_state)) { /* Ask route selection for a legal output. */
                    mesh->metrics.dropped_events++; /* Count an invalid/unroutable event. */
                    input_vcs_pop(&router->input_vcs, (EventType)type, (Port)in); /* Remove the invalid queue head to avoid permanent blockage. */
                }
            }
        }
    }

    arbiter_select_outputs(router, winners); /* Pick the highest priority-plus-age request for each output. */

    for (out = 0; out < OUTPUT_PORT_COUNT; out++) { /* Process N, S, E, W and LOCAL outputs independently. */
        ArbiterWinner *winner = &winners[out]; /* Select this output's arbitration result. */
        QueueItem *item;                       /* Point to the winning event in its input VC. */
        Event event_copy;                      /* Copy the packet so path updates occur only on a successful send. */
        if (!winner->valid) continue;           /* No event requested this output in the current cycle. */
        item = input_vcs_peek(&router->input_vcs, winner->event_type, winner->input_port); /* Re-read the winning VC head. */
        if (item == NULL) continue;             /* Protect against a queue that became empty. */
        event_copy = item->event;               /* Make a temporary copy for forwarding. */
        if (output_port_send(mesh, router, &event_copy, (Port)out, item->route_target)) { /* Try transfer or local delivery. */
            input_vcs_pop(&router->input_vcs, winner->event_type, winner->input_port); /* Remove the event only after success. */
        }
    }
}
