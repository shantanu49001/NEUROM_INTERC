/*


FILE PURPOSE: Implement [priority arbitration] with [waiting-age] support.
CALLED BY: [router.c] calculates event scores(Beta weight , apha exponent ) before route selection and chooses one winner per output.
RULE: score = base_priority[event_type] + AGE_STEP * waiting_age.


*/
#include <string.h>                        /* memset clears winner records. */
#include "arbiter.h"
#include "input_vcs.h"                      /* Declare the arbitration function. */

/* Compare two requests. */       //currnr event                     //prev event 
static bool candidate_is_better(const QueueItem *item, double score, const ArbiterWinner *old)
{
    if (!old->valid) return true;            /* Any real request beats an empty winner slot. */
    if (score > old->score) return true;     /* Higher priority-plus-aging score wins. */
    if (score < old->score) return false;    /* Lower score loses. */
    if (item->wait_age > old->age) return true; /* If scores tie, prefer the event that waited longer. */
    if (item->wait_age < old->age) return false; /* A younger event loses the tie. */
    return item->sequence < old->sequence;   /* Final tie-break: earlier arrival wins. */
}

/* Calculate each waiting event's arbitration score before route selection. */
//of the router's virtual channel queues, scanning through all the events and picking the max wating ages event and cal score
void arbiter_prepare_scores(Router *router, const GlobalConfig *cfg)
{
    int type;                               /* Loop over the four event classes. */
    
    int in;                                 /* Loop over the five input ports. */
    
    for (type = 0; type < EVENT_TYPE_COUNT; type++) { /* Visit each event-class VC. */
    
        for (in = 0; in < INPUT_PORT_COUNT; in++) { /* Visit each input port. */
            
            /* Read this VC's oldest event. */
            QueueItem *item = input_vcs_peek(&router->input_vcs, (EventType)type, (Port)in);
            
            /* Apply base priority plus local waiting age. */
            if (item != NULL) item->priority_score = (double)cfg->base_priority[type] + cfg->age_step * (double)item->wait_age; 
        }
    }
}

/* Pick at most one event for each output. */
void arbiter_select_outputs(Router *router, ArbiterWinner winners[OUTPUT_PORT_COUNT]) 
{
    int out;                               /* Loop over output ports N/S/E/W/L. */
   
    int type;                              /* Loop over event classes. 01,2,3,4 */
   
    int in;                                /* Loop over input ports. */
   
    memset(winners, 0, sizeof(ArbiterWinner) * OUTPUT_PORT_COUNT); /* Start with no output winners. */
    
    for (type = 0; type < EVENT_TYPE_COUNT; type++) { /* Consider each priority class. */
    
        for (in = 0; in < INPUT_PORT_COUNT; in++) { /* Consider the head event of each input VC. */
            
            /* Get this VC's oldest event. */
            QueueItem *item = input_vcs_peek(&router->input_vcs, (EventType)type, (Port)in); 
            
            double score;                   /* Store this event's prepared arbitration score. */
            Port port;                      /* Store the output requested by this event. */
            
            if (item == NULL || !item->route_valid) continue; /* Ignore empty VCs and events without a route. */
            port = item->route_port;         /* Read the output selected by route selection. */
            if (port < 0 || port >= OUTPUT_PORT_COUNT) continue; /* Ignore invalid output requests. */
            score = item->priority_score;    /* Use the score prepared before route selection. */
            
            //COMPARE ALL EVENTS.
            if (candidate_is_better(item, score, &winners[port])) { /* Check whether this event wins this output. */
                winners[port].valid = true; /* Mark this output as having a winner. */
                winners[port].event_type = (EventType)type; /* Remember the event class. */
                winners[port].input_port = (Port)in; /* Remember which input VC owns the event. */
                winners[port].output_port = port; /* Remember the requested output. */
                winners[port].score = score; /* Save the comparison score. */
                winners[port].age = item->wait_age; /* Save waiting age for diagnostics. */
                winners[port].sequence = item->sequence; /* Save arrival order for diagnostics. */
            }
        }
    }

    /* The array now holds one winner per output. */
    for (out = 0; out < OUTPUT_PORT_COUNT; out++) { 
        (void)out;                           /* Keep the loop explicit for beginner readability. */
    }
}
