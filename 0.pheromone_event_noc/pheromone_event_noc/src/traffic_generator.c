/* Generate single, uniform, hotspot, bursty and moving-hotspot events.
 * mesh_top.c once at the start of every simulation cycle.
 Try to insert each generated event into the source router local VC.
 * BACKPRESSURE: If that VC is full, count the blocked source attempt; do not create hidden unbounded storage.
 */
#include <string.h>                         /* memset clears each newly generated event packet. */
#include "traffic_generator.h"               /* Declare the traffic-generation operation. */
#include "mesh_top.h"
#include "input_vcs.h"                       /* Schedule generated events into the local input VC. */

static uint32_t traffic_random(Mesh *mesh)    /* Generate one deterministic random number for traffic choices. */
{
    uint32_t x = mesh->rng_state;             /* Read the current random state. */
    if (x == 0) x = 0x9E3779B9u;             /* Replace an accidental zero state. */
    x ^= x << 13;                             /* Apply xorshift operation one. */
    x ^= x >> 17;                             /* Apply xorshift operation two. */
    x ^= x << 5;                              /* Apply xorshift operation three. */
    mesh->rng_state = x;                      /* Save the updated state for the next call. */
    return x;                                 /* Return the generated number. */
}

static double traffic_random_unit(Mesh *mesh) /* Return a repeatable random value in [0,1). */
{
    return (double)traffic_random(mesh) / 4294967296.0; /* Convert 32-bit random data to a probability. */
}

static int random_router(Mesh *mesh)           /* Select a router uniformly from the mesh. */
{
    return (int)(traffic_random(mesh) % mesh->router_count); /* Use modulo to choose a valid router ID. */
}

static int hotspot_router(const GlobalConfig *cfg, uint64_t cycle) /* Calculate the fixed or moving hotspot router. */
{
    int x = cfg->mesh_w / 2;                    /* Start a fixed hotspot near the mesh centre. */
    int y = cfg->mesh_h / 2;                    /* Start a fixed hotspot near the mesh centre. */
    if (cfg->traffic == TRAFFIC_MOVING_HOTSPOT) { /* Move the hotspot when that traffic pattern is active. */
        uint64_t step = cfg->hotspot_interval == 0 ? 0 : cycle / cfg->hotspot_interval; /* Count completed movement intervals. */
        x = (int)(step % (uint64_t)cfg->mesh_w); /* Move horizontally across the mesh. */
        y = (int)((step / (uint64_t)cfg->mesh_w) % (uint64_t)cfg->mesh_h); /* Move to the next row after a horizontal sweep. */
    }
    return y * cfg->mesh_w + x;               /* Convert hotspot coordinates to a router ID. */
}

static int choose_destination(Mesh *mesh, const GlobalConfig *cfg, int source, uint64_t cycle) /* Select an event destination. */
{
    int dest;                                  /* Store the selected destination router. */
    if (cfg->traffic == TRAFFIC_HOTSPOT || cfg->traffic == TRAFFIC_MOVING_HOTSPOT) { /* Use hotspot-biased destinations. */
        if (traffic_random_unit(mesh) < 0.80) dest = hotspot_router(cfg, cycle); /* Eighty percent of events target the hotspot. */
        else dest = random_router(mesh);       /* The remaining events target a random router. */
    } else {                                   /* Single and uniform traffic use a direct destination choice. */
        dest = random_router(mesh);            /* Select a random destination. */
    }
    if (dest == source) dest = (source + 1) % (cfg->mesh_w * cfg->mesh_h); /* Avoid a zero-hop generated test event. */
    return dest;                               /* Return the chosen destination. */
}

static void generate_one(Mesh *mesh, const GlobalConfig *cfg, int source, int destination) /* Build and inject one typed event. */
{
    Event event;                               /* Temporary event packet being created. */
    double class_draw;                         /* Random value used to choose the event class. */
    memset(&event, 0, sizeof(event));           /* Clear packet fields and path history. */
    event.id = mesh->next_event_id++;          /* Assign a unique event number. */
    event.src = source;                        /* Store the source router. */
    event.dest = destination;                  /* Store the destination router. */
    event.learn_dest = destination;            /* The original destination is the pheromone table index. */
    event.created_cycle = mesh->cycle;         /* Store the generation cycle for latency measurement. */
    event.send_cycle = mesh->cycle;            /* Store the current cycle as the send time. */
    event.deposit_pos = -1;                    /* A forward spike is not a backward deposit. */
    class_draw = traffic_random_unit(mesh);    /* Draw a value to choose BULK, urgent or normal traffic. */
    if (cfg->traffic == TRAFFIC_SINGLE) {       /* The single-spike demonstration must always create a spike. */
        event.type = EVENT_SPIKE;              /* Force a normal spike instead of a random event class. */
    } else if (class_draw < cfg->bulk_fraction) { /* Check whether this event is background traffic. */
        event.type = EVENT_BULK;               /* Mark the event as BULK. */
    } else if (class_draw < cfg->bulk_fraction + cfg->urgent_fraction) { /* Otherwise check urgent-spike fraction. */
        event.type = EVENT_SPIKE_URGENT;       /* Mark the event as urgent. */
    } else {                                   /* Remaining events are normal spikes. */
        event.type = EVENT_SPIKE;              /* Mark the event as a normal spike. */
    }
    event.payload = event.id;                 /* Use the event ID as a simple reproducible payload. */
    if (input_vcs_enqueue(&mesh->routers[source].input_vcs, event.type, PORT_LOCAL, &event)) { /* Inject immediately before this cycle's router processing. */
        mesh->metrics.injected_events++;      /* Count an event accepted directly into its source local VC. */
        if (event.type == EVENT_BULK) mesh->metrics.generated_bulk++; /* Count an accepted background event. */
        else mesh->metrics.generated_spikes++; /* Count an accepted normal or urgent spike. */
    } else {                                   /* A full local injection VC applies backpressure to the source. */
        mesh->metrics.source_backpressure++;   /* Count the blocked source attempt without creating an unbounded hidden queue. */
    }
}

void traffic_generator_tick(Mesh *mesh, const GlobalConfig *cfg) /* Generate traffic sources for the current simulation cycle. */
{
    uint32_t source;                           /* Loop over possible source routers. */
    double rate = cfg->injection_rate;          /* Start with the default event-injection probability. */
    if (cfg->traffic == TRAFFIC_SINGLE) {       /* Single mode creates only one known test event. */
        if (mesh->cycle == 0) generate_one(mesh, cfg, 0, (cfg->mesh_h - 1) * cfg->mesh_w + (cfg->mesh_w - 1)); /* Send top-left to bottom-right once. */
        return;                                /* Do not generate any more events in single mode. */
    }
    if (cfg->traffic == TRAFFIC_BURSTY) {       /* Bursty mode changes rate between active and quiet intervals. */
        uint32_t position = cfg->burst_period == 0 ? 0 : (uint32_t)(mesh->cycle % cfg->burst_period); /* Position inside the burst period. */
        rate = position < cfg->burst_on_cycles ? cfg->burst_on_rate : cfg->burst_off_rate; /* Select active or quiet injection rate. */
    }
    for (source = 0; source < mesh->router_count; source++) { /* Give every router a chance to inject an event. */
        if (traffic_random_unit(mesh) < rate) { /* Generate an event when this source wins its probability trial. */
            int destination = choose_destination(mesh, cfg, (int)source, mesh->cycle); /* Choose its target router. */
            generate_one(mesh, cfg, (int)source, destination); /* Build and schedule this event. */
        }
    }
}
