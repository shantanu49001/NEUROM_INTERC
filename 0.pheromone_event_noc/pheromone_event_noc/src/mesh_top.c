/* Create the mesh, connect router ports, deliver arrivals and advance simulation cycles.
 * main.c to initialize, run and report a network simulation.
 * deliver pending events -> traffic_generator -> router processing -> occupancy/age updates.
 */
#include <stdio.h>                          /* printf prints the final performance summary. */
#include <stdlib.h>                         /* calloc and realloc manage dynamic memory. */
#include <string.h>                         /* strcmp parses parameter names; memset clears structures. */
#include "mesh_top.h"                      /* Declare the complete-mesh operations. */
#include "router.h"                        /* Initialize and run individual routers. */
#include "traffic_generator.h"             /* Generate the current cycle's traffic. */
#include "input_vcs.h"                     /* Check and count router input queues. */
#include "tau_table.h"                     /* Refresh tau entries before live rho/bound changes. */

/* Append one future router arrival. */
static bool pending_list_add(PendingList *list, const PendingTransfer *transfer) 
{
    if (list->count == list->capacity) {      /* Grow storage when the array is full. */
        size_t new_capacity = list->capacity == 0 ? 64 : list->capacity * 2; /* Double capacity, starting at 64 items. */
        PendingTransfer *new_items = (PendingTransfer *)realloc(list->items, new_capacity * sizeof(PendingTransfer)); /* Allocate the larger array. */
        if (new_items == NULL) return false;  /* Report allocation failure without losing the current list. */
        list->items = new_items;              /* Store the new array pointer. */
        list->capacity = new_capacity;        /* Remember the new allocated capacity. */
    }
    list->items[list->count++] = *transfer;  /* Copy the transfer at the end of the list. */
    return true;                             /* Report successful scheduling. */
}

bool mesh_init(Mesh *mesh, const GlobalConfig *cfg) /* Allocate the mesh and initialize every router. */
{
    uint32_t id;                             /* Loop over all router IDs. */
    memset(mesh, 0, sizeof(*mesh));           /* Clear counters, pending lists and pointers. */
    mesh->cfg = (struct GlobalConfig *)cfg;   /* Keep a reference to the active configuration for output-port helpers. */
    mesh->router_count = (uint32_t)(cfg->mesh_w * cfg->mesh_h); /* Calculate the total router count. */
    mesh->routers = (Router *)calloc(mesh->router_count, sizeof(Router)); /* Allocate the router array. */
    if (mesh->routers == NULL) return false;  /* Stop if memory allocation failed. */
    mesh->cycle = 0;                          /* Start simulation at cycle zero. */
    mesh->rng_state = cfg->seed == 0 ? 1 : cfg->seed; /* Initialize deterministic random state. */
    mesh->next_event_id = 1;                  /* Reserve event ID zero as unused. */
    for (id = 0; id < mesh->router_count; id++) router_init(&mesh->routers[id], (int)id, cfg); /* Initialize each router independently. */
    return true;                              /* Report successful mesh initialization. */
}

void mesh_destroy(Mesh *mesh) /* Release all memory allocated by mesh_init and event scheduling. */
{
    free(mesh->routers);                      /* Release the router array. */
    free(mesh->pending_transfers.items);      /* Release future link/local arrivals. */
    free(mesh->pending_injections.items);     /* Release backpressured source events. */
    memset(mesh, 0, sizeof(*mesh));            /* Clear pointers so accidental reuse is visible. */
}

bool mesh_schedule_transfer(Mesh *mesh, int target_router, Port input_port, const Event *event) /* Schedule a link event to arrive next cycle. */
{
    PendingTransfer transfer;                 /* Create one pending-arrival record. */
    if (target_router < 0 || target_router >= (int)mesh->router_count || event == NULL) return false; /* Validate the target and event. */
    transfer.target_router = target_router;   /* Record the receiving router. */
    transfer.input_port = input_port;          /* Record which neighbour input receives the event. */
    transfer.event = *event;                  /* Copy the event packet into the pending transfer. */
    return pending_list_add(&mesh->pending_transfers, &transfer); /* Append it for delivery on the next cycle. */
}

bool mesh_schedule_local(Mesh *mesh, int target_router, const Event *event) /* Schedule a local event such as a newly generated backward deposit. */
{
    PendingTransfer transfer;                 /* Use the same next-cycle arrival list as neighbour transfers. */
    size_t i;                                 /* Count already pending local deposits for this router. */
    uint32_t pending_deposits = 0;             /* Track bounded local deposit staging. */
    if (target_router < 0 || target_router >= (int)mesh->router_count || event == NULL) return false; /* Validate target and event. */
    if (event->type == EVENT_DEPOSIT) {        /* Do not create an unbounded hidden deposit queue. */
        for (i = 0; i < mesh->pending_transfers.count; i++) { /* Scan events already waiting for local insertion. */
            PendingTransfer *old = &mesh->pending_transfers.items[i]; /* Select one pending arrival. */
            if (old->target_router == target_router && old->input_port == PORT_LOCAL && old->event.type == EVENT_DEPOSIT) pending_deposits++; /* Count this router's staged deposits. */
        }
        if (pending_deposits >= mesh->cfg->injection_depth) return false; /* Apply a finite local staging limit. */
    }
    transfer.target_router = target_router;   /* Record the router that receives this local event. */
    transfer.input_port = PORT_LOCAL;          /* Mark the event as arriving from the local connection. */
    transfer.event = *event;                  /* Copy the event packet. */
    return pending_list_add(&mesh->pending_transfers, &transfer); /* It becomes visible at the next cycle boundary. */
}

static void deliver_pending(Mesh *mesh, const GlobalConfig *cfg) /* Deliver previously scheduled events before routers process this cycle. */
{
    size_t read_index;                         /* Index used to read the old pending list. */
    size_t write_index = 0;                    /* Index used to retain arrivals that cannot yet be accepted. */
    for (read_index = 0; read_index < mesh->pending_transfers.count; read_index++) { /* Visit each scheduled arrival once. */
        PendingTransfer *transfer = &mesh->pending_transfers.items[read_index]; /* Select this arrival. */
        Router *target = &mesh->routers[transfer->target_router]; /* Find the receiving router. */
        Event event = transfer->event;          /* Make a local copy because deposit handling may update its path index. */
        if (!input_vcs_has_space(&target->input_vcs, event.type, transfer->input_port)) { /* Check the receiving virtual channel. */
            if (transfer->input_port != PORT_LOCAL) mesh->metrics.blocked_transfers++; /* Count a link arrival held by backpressure. */
            mesh->pending_transfers.items[write_index++] = *transfer; /* Keep the event pending; do not drop it. */
            continue;                            /* Try this event again next cycle. */
        }
        router_receive(target, transfer->input_port, &event, mesh->cycle, cfg, &mesh->metrics); /* Let the router accept and process the arrival. */
    }
    mesh->pending_transfers.count = write_index; /* Remove delivered arrivals and keep only blocked arrivals. */
}

static void collect_occupancy(Mesh *mesh) /* Sample queue occupancy for buffer metrics. */
{
    uint32_t id;                              /* Loop over routers. */
    for (id = 0; id < mesh->router_count; id++) { /* Visit every router once per cycle. */
        uint32_t total = input_vcs_occupancy(&mesh->routers[id].input_vcs); /* Count all queued events at this router. */
        uint32_t largest = input_vcs_max_one_vc(&mesh->routers[id].input_vcs); /* Find the busiest neighbour-input VC. */
        uint32_t local_largest = input_vcs_max_local(&mesh->routers[id].input_vcs); /* Find the busiest local injection VC. */
        mesh->metrics.occupancy_sum += total; /* Add this router's occupancy to the global sum. */
        mesh->metrics.occupancy_samples++;     /* Record one occupancy sample. */
        if (largest > mesh->metrics.max_vc_occupancy) mesh->metrics.max_vc_occupancy = largest; /* Keep the highest neighbour-input VC occupancy. */
        if (local_largest > mesh->metrics.max_injection_occupancy) mesh->metrics.max_injection_occupancy = local_largest; /* Keep the highest local injection occupancy. */
        if (total > mesh->metrics.max_router_events) mesh->metrics.max_router_events = total; /* Keep the highest total router occupancy. */
    }
}


/* Advance the full network by one clock cycle. */
void mesh_step(Mesh *mesh, const GlobalConfig *cfg) 
{
    uint32_t id;                              /* Loop over routers. */
    deliver_pending(mesh, cfg);                /* First accept events scheduled in the previous cycle. */
    traffic_generator_tick(mesh, cfg);          /* Then create new source events for this cycle. */
    for (id = 0; id < mesh->router_count; id++) router_process(&mesh->routers[id], mesh, cfg); /* Process every router's VCs and outputs. */
    collect_occupancy(mesh);                    /* Sample storage use after this cycle's forwarding decisions. */
    for (id = 0; id < mesh->router_count; id++) router_age_queues(&mesh->routers[id], cfg); /* Age events that remain queued after processing. */
    mesh->cycle++;                              /* Advance the global clock by one cycle. */
}

/* Safely update a run-time setting between clock cycles. */
bool mesh_set_parameter(Mesh *mesh, GlobalConfig *cfg, const char *name, double value) 
{
    uint32_t id;                             /* Loop over routers when tau state must be refreshed. */
    int dest;                                /* Loop over destination indexes. */
    int port;                                /* Loop over compass output ports. */
    bool tau_wide_update;                    /* Identify settings that affect existing tau values. */
    if (mesh == NULL || cfg == NULL || name == NULL) return false; /* Reject missing arguments. */
    tau_wide_update = (strcmp(name, "rho") == 0 || strcmp(name, "tau_min") == 0 || strcmp(name, "tau_max") == 0); /* These settings affect every stored table entry. */
    if (tau_wide_update) {                    /* Preserve correct lazy-decay history before changing the formula or bounds. */
       
        for (id = 0; id < mesh->router_count; id++) { /* Visit every router's private table. */
            for (dest = 0; dest < MAX_DESTS; dest++) { /* Visit every possible destination. */
       
                for (port = 0; port < DIRECTION_COUNT; port++) tau_table_refresh(&mesh->routers[id].tau_table, dest, (Port)port, mesh->cycle, cfg); /* Apply old rho up to the current cycle. */
            }
        }
    }
    if (!config_set_value(cfg, name, value)) return false; /* Validate and commit the global parameter update. */
    if (strcmp(name, "tau_min") == 0 || strcmp(name, "tau_max") == 0) { /* New pheromone bounds must apply to every existing entry. */
       
        for (id = 0; id < mesh->router_count; id++) { /* Visit every router. */
            for (dest = 0; dest < MAX_DESTS; dest++) { /* Visit each destination row. */
       
                for (port = 0; port < DIRECTION_COUNT; port++) { /* Visit each compass output. */
                    TauEntry *entry = &mesh->routers[id].tau_table.entry[dest][port]; /* Select one stored value. */
                    if (entry->tau < cfg->tau_min) entry->tau = cfg->tau_min; /* Raise values below the new minimum. */
                    if (entry->tau > cfg->tau_max) entry->tau = cfg->tau_max; /* Lower values above the new maximum. */
                    entry->last_cycle = mesh->cycle; /* Mark the table as refreshed under the old evaporation history. */
                }
            }
        }
    }
    return true;                             /* The update is now safe for subsequent router cycles. */
}


/* Execute the configured number of cycles. */
void mesh_run(Mesh *mesh, const GlobalConfig *cfg) 
{
    uint64_t cycle;                            /* Loop counter for simulation cycles. */
    for (cycle = 0; cycle < cfg->cycles; cycle++) mesh_step(mesh, cfg); /* Run one complete network step per cycle. */
}

void mesh_print_summary(const Mesh *mesh, const GlobalConfig *cfg) /* Print the main performance counters after simulation. */
{
    double delivery_ratio = mesh->metrics.generated_spikes == 0 ? 0.0 : (double)mesh->metrics.delivered_spikes / (double)mesh->metrics.generated_spikes; /* Calculate delivered/generated. */
    double average_latency = mesh->metrics.delivered_spikes == 0 ? 0.0 : (double)mesh->metrics.total_spike_latency / (double)mesh->metrics.delivered_spikes; /* Calculate mean spike latency. */
    double average_hops = mesh->metrics.delivered_spikes == 0 ? 0.0 : (double)mesh->metrics.total_spike_hops / (double)mesh->metrics.delivered_spikes; /* Calculate mean forward hops. */
    double average_occupancy = mesh->metrics.occupancy_samples == 0 ? 0.0 : (double)mesh->metrics.occupancy_sum / (double)mesh->metrics.occupancy_samples; /* Calculate average events per router sample. */
    printf("\n========== MESH RESULTS ==========\n"); /* Print a result heading. */
    printf("Mesh                  : %d x %d\n", cfg->mesh_w, cfg->mesh_h); /* Show network dimensions. */
    printf("Traffic               : %s\n", traffic_name(cfg->traffic)); /* Show traffic pattern. */
    printf("Cycles                : %llu\n", (unsigned long long)cfg->cycles); /* Show total simulated cycles. */
    printf("Generated spikes     : %llu\n", (unsigned long long)mesh->metrics.generated_spikes); /* Show generated normal and urgent spikes. */
    printf("Generated bulk       : %llu\n", (unsigned long long)mesh->metrics.generated_bulk); /* Show generated background events. */
    printf("Delivered spikes     : %llu\n", (unsigned long long)mesh->metrics.delivered_spikes); /* Show delivered spikes. */
    printf("Delivery ratio       : %.4f\n", delivery_ratio); /* Show delivery ratio. */
    printf("Deposits generated   : %llu\n", (unsigned long long)mesh->metrics.deposits_generated); /* Show backward deposits created. */
    printf("Deposits completed   : %llu\n", (unsigned long long)mesh->metrics.deposits_completed); /* Show backward deposits that reached the source. */
    printf("Forwarded events     : %llu\n", (unsigned long long)mesh->metrics.forwarded_events); /* Show successful link transfers. */
    printf("Blocked attempts     : %llu\n", (unsigned long long)mesh->metrics.blocked_transfers); /* Show attempts blocked by full VCs. */
    printf("Source backpressure  : %llu\n", (unsigned long long)mesh->metrics.source_backpressure); /* Show local events waiting for space. */
    printf("Dropped events       : %llu\n", (unsigned long long)mesh->metrics.dropped_events); /* Show events rejected by safety checks. */
    printf("Tau updates          : %llu\n", (unsigned long long)mesh->metrics.tau_updates); /* Show router-local learning updates. */
    printf("Average latency      : %.3f cycles\n", average_latency); /* Show mean end-to-end spike latency. */
    printf("Average forward hops : %.3f\n", average_hops); /* Show mean forward path length. */
    printf("Average occupancy    : %.3f events/router sample\n", average_occupancy); /* Show average buffered events. */
    printf("Max neighbour VC     : %u / %u\n", mesh->metrics.max_vc_occupancy, cfg->vc_depth); /* Show peak neighbour VC occupancy. */
    printf("Max local injection  : %u / %u\n", mesh->metrics.max_injection_occupancy, cfg->injection_depth); /* Show peak local injection occupancy. */
    printf("Max router occupancy : %u events\n", mesh->metrics.max_router_events); /* Show largest total router occupancy. */
    printf("==================================\n"); /* Close the result section. */
}
