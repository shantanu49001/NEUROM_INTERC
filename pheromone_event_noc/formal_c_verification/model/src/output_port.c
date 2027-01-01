/* Transfer one selected event or deliver it at the local destination.
 * router.c after per-output arbitration.
 * mesh_top.c to schedule a next-cycle arrival; deposit_handler.c to create a reward event on delivery.
 * BACKPRESSURE: a full downstream VC makes this function return false, so the [source event remains queued].
 */
#include "output_port.h"                    /* Declare the forwarding operation. */
#include "mesh_top.h"                      /* Schedule successful link transfers. */
#include "deposit_handler.h"               /* Generate a reward when a spike is delivered. */
#include "input_vcs.h"                     /* Check downstream input-VC credits. */
#include "route_select.h"                  /* Provide the opposite-port lookup. */

bool output_port_send(Mesh *mesh, Router *router, Event *event, Port out_port, int target_router) /* Send one event or deliver it locally. */
{
    if (out_port == PORT_LOCAL) {            /* Local output means the event reached its destination. */
        if (event->type == EVENT_SPIKE || event->type == EVENT_SPIKE_URGENT) { /* Count normal and urgent spike delivery only after deposit staging succeeds. */
            uint64_t latency = mesh->cycle - event->created_cycle; /* Calculate time from creation to delivery. */
            if (!deposit_handler_create(mesh, router, event, mesh->cycle)) return false; /* Keep the spike at egress until its backward deposit can be staged. */
            mesh->metrics.delivered_spikes++; /* Count this delivered spike once. */
            mesh->metrics.total_spike_latency += latency; /* Add latency to the network total. */
            mesh->metrics.total_spike_hops += event->hops; /* Add forward hop count to the network total. */
        } else if (event->type == EVENT_BULK) { /* Bulk traffic is delivered but does not reinforce spike routes. */
            mesh->metrics.delivered_bulk++;   /* Count the delivered bulk event. */
        }
        return true;                          /* Local delivery succeeds immediately. */
    }

    if (target_router < 0 || target_router >= (int)mesh->router_count) return false; /* Reject a missing neighbour. */
    if (!input_vcs_has_space(&mesh->routers[target_router].input_vcs, event->type, port_opposite(out_port))) { /* Check the downstream VC before removing the current event. */
        mesh->metrics.blocked_transfers++;    /* Count one blocked forwarding attempt. */
        return false;                         /* Keep the event in its current input VC. */
    }

    if (event->type == EVENT_SPIKE || event->type == EVENT_SPIKE_URGENT) { /* Record path history for reward-bearing spikes. */
        if (event->path_len >= MAX_HOPS) {     /* Stop path storage from exceeding its fixed size. */
            mesh->metrics.dropped_events++;   /* Count an event rejected by the path safety limit. */
            return false;                    /* Do not forward an event whose path cannot be recorded. */
        }
        event->path[event->path_len].router_id = router->id; /* Record the router that is forwarding this spike. */
        event->path[event->path_len].out_port = out_port; /* Record the exact output port used by the spike. */
        event->path_len++;                    /* Extend the recorded route by one hop. */
    }
    event->hops++;                            /* Count this successful forward hop. */
    if (!mesh_schedule_transfer(mesh, target_router, port_opposite(out_port), event)) return false; /* Schedule arrival at the neighbour next cycle. */
    mesh->metrics.forwarded_events++;         /* Count the successfully scheduled transfer. */
    return true;                              /* The sender may now remove its local queue entry. */
}
