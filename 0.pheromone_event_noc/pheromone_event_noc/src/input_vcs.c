/* Implement one [input virtual channel] for [each event type] and [input port].
 * router.c [inserts, peeks, ages and removes events]; mesh_top.c checks downstream credits.
 * each [VC is a bounded circular queue]; event age is local to the current router.
 */

#include <string.h>                      /* memset clears each queue entry. */
#include "input_vcs.h"                  /* Declare the input-VC functions. */

/* Initialize all event-class/input-port queues. */
void input_vcs_init(InputVCs *vcs, const GlobalConfig *cfg) 
{
    int type;                              /* Loop over the four event classes. */
    int port;                              /* Loop over the five input ports. */
    memset(vcs, 0, sizeof(*vcs));           /* Start with empty queues and sequence number zero. */
   
   //all ports all events
    for (type = 0; type < EVENT_TYPE_COUNT; type++) { /* Visit DEPOSIT, URGENT, SPIKE and BULK. */
        for (port = 0; port < INPUT_PORT_COUNT; port++) { /* Visit N, S, E, W and LOCAL. */
            if (port == PORT_LOCAL) vcs->vc[type][port].depth = cfg->injection_depth; /* Give local injection its configured depth. */
            else vcs->vc[type][port].depth = cfg->vc_depth; /* Give neighbour VCs their configured depth. */
        }
    }
}

/* Check whether one VC can accept an event. */
bool input_vcs_has_space(const InputVCs *vcs, EventType type, Port input_port) 
{
    const VirtualChannel *vc;              /* Point to the requested virtual channel. */
    if (type < 0 || type >= EVENT_TYPE_COUNT || input_port < 0 || input_port >= INPUT_PORT_COUNT) return false; /* Reject invalid indexes. */
    vc = &vcs->vc[type][input_port];         /* Select the queue for this event class and input port. */
    return vc->count < vc->depth;            /* A free slot exists when count is below depth. */
}

/* Insert an event into the tail of its VC. */
bool input_vcs_enqueue(InputVCs *vcs, EventType type, Port input_port, const Event *event) 
{
    VirtualChannel *vc;                    /* Point to the queue that will receive the event. */
    uint32_t tail;                         /* Index at which the new event will be written. */
    QueueItem *item;                       /* Point to the queue slot being filled. */
   
     //insertion check
    if (event == NULL) return false;        /* Reject a missing event pointer. */
    if (!input_vcs_has_space(vcs, type, input_port)) return false; /* Do not overwrite a full VC. */
    //insert
    vc = &vcs->vc[type][input_port];         /* Select the matching event-class/input-port queue. */
    tail = (vc->head + vc->count) % vc->depth; /* Calculate the next free ring-buffer slot. */
    item = &vc->item[tail];                 /* Select that free slot. */
    memset(item, 0, sizeof(*item));          /* Clear old metadata from a previously used slot. */
   
    //save init props
    item->event = *event;                   /* Copy the complete event packet into the VC. */
    item->wait_age = 0;                     /* Waiting age starts at zero on router arrival. */
    item->sequence = vcs->next_sequence++;  /* Record arrival order for fair tie-breaking. */
    item->route_valid = false;              /* A new router must make its own route decision. */
    item->route_port = INVALID_PORT;        /* No output port has been selected yet. */
    item->route_target = INVALID_ROUTER;    /* No next router has been selected yet. */
    vc->count++;                            /* Increase the number of stored events by one. */
    return true;                            /* Report successful insertion. */
}

/* Return the oldest event without removing it. */
QueueItem *input_vcs_peek(InputVCs *vcs, EventType type, Port input_port) 
{
    VirtualChannel *vc;                    /* Point to the requested queue. */
    if (type < 0 || type >= EVENT_TYPE_COUNT || input_port < 0 || input_port >= INPUT_PORT_COUNT) return NULL; /* Check indexes. */
    vc = &vcs->vc[type][input_port];         /* Select the queue. */
    if (vc->count == 0) return NULL;         /* An empty queue has no head event. */
    return &vc->item[vc->head];              /* Return the oldest event in the circular queue. */
}

/* Remove the oldest event after it is delivered or forwarded. */
void input_vcs_pop(InputVCs *vcs, EventType type, Port input_port) 
{
    VirtualChannel *vc;                    /* Point to the requested queue. */
    if (type < 0 || type >= EVENT_TYPE_COUNT || input_port < 0 || input_port >= INPUT_PORT_COUNT) return; /* Ignore invalid indexes. */
    vc = &vcs->vc[type][input_port];         /* Select the queue. */
    if (vc->count == 0) return;              /* There is nothing to remove. */
    memset(&vc->item[vc->head], 0, sizeof(QueueItem)); /* Clear the old head slot for waveform/debug clarity. */
    vc->head = (vc->head + 1) % vc->depth;   /* Advance the circular queue head. */
    vc->count--;                            /* Decrease occupancy by one. */
}

/* Increase the waiting age of every stored event. */
void input_vcs_age_all(InputVCs *vcs, const GlobalConfig *cfg) 
{
    int type;                              /* Loop over event classes. */
    int port;                              /* Loop over input ports. */
    uint32_t offset;                       /* Select an item relative to the queue head. */
    for (type = 0; type < EVENT_TYPE_COUNT; type++) { /* Age every event class. */
        for (port = 0; port < INPUT_PORT_COUNT; port++) { /* Age every input port. */
            VirtualChannel *vc = &vcs->vc[type][port]; /* Select one queue. */
            for (offset = 0; offset < vc->count; offset++) { /* Visit every stored event in that queue. */
                uint32_t index = (vc->head + offset) % vc->depth; /* Convert queue offset to storage index. */
                if ((double)vc->item[index].wait_age < cfg->max_event_age) vc->item[index].wait_age++; /* Saturate age at the configured maximum. */
            }
        }
    }
}

/* Count all queued events across all VCs in one router. */
uint32_t input_vcs_occupancy(const InputVCs *vcs) 
{
    uint32_t total = 0;                     /* Start with an empty router. */
    int type;                              /* Loop over event classes. */
    int port;                              /* Loop over input ports. */
    //all ports all events
    for (type = 0; type < EVENT_TYPE_COUNT; type++) { /* Visit every event class. */
        for (port = 0; port < INPUT_PORT_COUNT; port++) total += vcs->vc[type][port].count; /* Add this VC's occupancy. */
    }
    return total;                          /* Return the total queued-event count. */
}


/* Find the largest neighbour-input VC occupancy. */
uint32_t input_vcs_max_one_vc(const InputVCs *vcs) 
{
    uint32_t largest = 0;                   /* Track the largest neighbour queue observed so far. */
    int type;                              /* Loop over event classes. */
    int port;                              /* Loop over the four neighbour input ports. */
    for (type = 0; type < EVENT_TYPE_COUNT; type++) { /* Visit every event class. */
        for (port = 0; port < DIRECTION_COUNT; port++) { /* Exclude the local injection port. */
            if (vcs->vc[type][port].count > largest) largest = vcs->vc[type][port].count; /* Keep the largest neighbour-VC count. */
        }
    }
    return largest;                        /* Return the maximum neighbour-input VC occupancy. */
}


/* Find the largest local injection VC occupancy. */
uint32_t input_vcs_max_local(const InputVCs *vcs) 
{
    uint32_t largest = 0;                   /* Track the largest local event-class queue. */
    int type;                              /* Loop over event classes. */
    for (type = 0; type < EVENT_TYPE_COUNT; type++) { /* Visit each local event-class VC. */
        if (vcs->vc[type][PORT_LOCAL].count > largest) largest = vcs->vc[type][PORT_LOCAL].count; /* Keep the largest local count. */
    }
    return largest;                        /* Return the maximum local injection occupancy. */
}
