/* COMMON DATA DEFINITIONS: enums and structures shared by all C modules.
 * Included by module headers so the same event, router and mesh layout is used everywhere.
 */

//DONE: OVERALL SIMULATION ENUMS CLASSES AND NAMES 

#ifndef NOC_TYPES_H                 /* Prevent this header from being included twice. */
#define NOC_TYPES_H                 /* Mark this header as already included. */

#include <stdbool.h>                /* Provide the bool, true and false types. */
#include <stdint.h>                 /* Provide fixed-width integer types. */
#include <stddef.h>                 /* Provide size_t. */

#define MAX_MESH_W 16               /* Maximum number of routers in one mesh row. */
#define MAX_MESH_H 16               /* Maximum number of routers in one mesh column. */
#define MAX_ROUTERS (MAX_MESH_W * MAX_MESH_H) /* Maximum number of routers in the mesh. */
#define MAX_DESTS MAX_ROUTERS       /* One pheromone destination index per router. */

//AFTER THIS IT WILL BE TREATED AS A DEADLOCK LOOP.
#define MAX_HOPS 64                 /* Maximum path length carried by one event. */

#define MAX_VC_DEPTH 16             /* Maximum configured depth of a normal input VC. */
#define MAX_INJ_DEPTH 32            /* Maximum configured depth of the local injection VC. */

#define EVENT_TYPE_COUNT 4          /* Four event classes are defined by the research document. */
#define INPUT_PORT_COUNT 5          /* Four neighbour inputs plus one local input. */
#define OUTPUT_PORT_COUNT 5         /* Four neighbour outputs plus one local egress. */
#define DIRECTION_COUNT 4           /* Pheromone is stored only for N, S, E and W. */
#define INVALID_ROUTER (-1)         /* Value used when a port has no neighbouring router. */
#define INVALID_PORT (-1)           /* Value used when an event has no selected output. */


/* The four compass directions and the local injection/ejection connection. */
typedef enum {
    PORT_NORTH = 0,                 /* Router directly above the current router. */
    PORT_SOUTH = 1,                 /* Router directly below the current router. */
    PORT_EAST  = 2,                 /* Router directly to the right. */
    PORT_WEST  = 3,                 /* Router directly to the left. */
    PORT_LOCAL = 4                  /* Local neuron/core connection. */
} Port;



/* Event classes and their order in each router's virtual-channel array. */
typedef enum {
    EVENT_DEPOSIT      = 0,         /* Backward event that reinforces a route. */
    EVENT_SPIKE_URGENT = 1,         /* Time-sensitive spike event. */
    EVENT_SPIKE        = 2,         /* Normal spike event. */
    EVENT_BULK         = 3          /* Background or configuration event. */
} EventType;



/* Traffic patterns supported by the traffic generator. */
typedef enum {
    TRAFFIC_SINGLE = 0,             /* One source-to-destination spike. */
    TRAFFIC_UNIFORM,                /* Sources and destinations are distributed. */
    TRAFFIC_HOTSPOT,                /* Many events target one fixed hotspot. */
    TRAFFIC_BURSTY,                 /* Injection rate changes between burst and quiet periods. */
    TRAFFIC_MOVING_HOTSPOT          /* The hotspot moves across the mesh over time. */
} TrafficPattern;


/* One hop recorded by a forward spike so a deposit can return along the same path. */
typedef struct {
    int router_id;                  /* Router that forwarded the original spike. */
    Port out_port;                  /* Output port used by that spike at this router. */

} PathStep;



//MAIN SPIKE STRURCRE 
/* The event packet; its routing history is carried so a deposit can retrace it. */
typedef struct {
    uint32_t id;                    /* Unique event identifier used for debugging and metrics. */
    EventType type;   
                  /* DEPOSIT, SPIKE_URGENT, SPIKE or BULK. */
    int src;                        /* Original source router. */
    int dest;                       /* Forward destination, or source for a backward deposit. */
    
    int learn_dest;                 /* Original spike destination whose pheromone is updated. */
    uint32_t payload;               /* Optional application payload. */
    uint64_t created_cycle;         /* Cycle at which the original spike was generated. */
    uint64_t send_cycle;            /* Cycle at which this event instance was created. */
    uint32_t hops;                  /* Number of successful forward spike hops. */
    PathStep path[MAX_HOPS];        /* Forward path records: router and output port. */
    uint32_t path_len;              /* Number of valid path records. */
    int deposit_pos;                /* Next path entry that a backward deposit must visit. */
    double reward;                  /* Deposit reward carried by a DEPOSIT event. */
    bool deflected;                 /* True if a future deflection variant changes its path. */
} Event;



/* Router-local metadata stored beside an [event] while it [waits in a virtual channel.] */
typedef struct {
    Event event;                    /* The complete spike, deposit or bulk event. */
    uint32_t wait_age;              /* Number of cycles this event waited at this router. */
    double priority_score;           /* Base priority plus AGE_STEP times waiting age. */
    uint64_t sequence;              /* Arrival order used to break equal arbitration scores. */
    bool route_valid;               /* True after this event has a selected output port. */
    Port route_port;                /* Output port selected for this event. */
    int route_target;               /* Neighbour router selected for this event. */
} QueueItem;



/* One bounded circular queue used for one event class and one input port. */
typedef struct {
    QueueItem item[MAX_INJ_DEPTH];  /* Storage slots; only the first depth slots are used. */
    uint32_t head;                  /* Index of the oldest stored event. */
    uint32_t count;                 /* Number of valid events currently stored. */
    uint32_t depth;                 /* Active queue depth selected by configuration. */
} VirtualChannel;

//QUUE ITEM [EVENT]=> VIRTUAL CHANNEL => INput virtul channel

/* The complete set of input virtual channels inside one router. */
typedef struct {
    VirtualChannel vc[EVENT_TYPE_COUNT][INPUT_PORT_COUNT]; /* One VC per type and input port. */
    uint64_t next_sequence;         /* Monotonic number assigned to each arriving event. */
} InputVCs;




/* One pheromone value and its last-refresh timestamp for a destination/port pair. */
typedef struct {
    double tau;                     /* Current pheromone value. */
    uint64_t last_cycle;            /* Last cycle at which lazy evaporation was applied. */
} TauEntry;




/* A router's local pheromone table: destination by compass output port. */
typedef struct {
    TauEntry entry[MAX_DESTS][DIRECTION_COUNT]; /* Long-lived routing knowledge of this router. */
    uint64_t update_count;          /* Number of deposit updates applied at this router. */
} TauTable;



/* The state of one router in the mesh. */
typedef struct {
    int id;                         /* Unique router number: y * mesh_width + x. */
    int x;                          /* Router column. */
    int y;                          /* Router row. */
  
    //storage in the router element  
    InputVCs input_vcs;             /* Priority-class input queues. */
    TauTable tau_table;             /* This router's private pheromone table. */


} Router;




/* A transfer scheduled to arrive at a router at the beginning of the next cycle=>chnages at clock edge  */
typedef struct {
    int target_router;              /* Router that will receive the event. */
    Port input_port;                /* Input port through which the event arrives. */
    Event event;                    /* Event packet being transferred. */
} PendingTransfer;




/* A growable list of events waiting to be delivered into the mesh. */
typedef struct {
    PendingTransfer *items;         /* Dynamically allocated pending-transfer array. */
    size_t count;                   /* Number of transfers currently in the list. */
    size_t capacity;                /* Number of allocated list elements. */
} PendingList;



/* A generated source event waiting for space in its source router's local VC. */
typedef struct {
    int source_router;              /* Router at which the event should be injected. */
    Event event;                    /* Event waiting for local injection. */
} PendingInjection;



/* A growable list of source injections that are backpressured by a full local VC. */
typedef struct {
    PendingInjection *items;        /* Dynamically allocated pending-injection array. */
    size_t count;                   /* Number of injections waiting for source space. */
    size_t capacity;                /* Number of allocated list elements. */
} InjectionList;



/* Counters collected by the complete mesh simulation. */
typedef struct {
    uint64_t generated_spikes;      /* Normal and urgent spikes created by traffic sources. */
    uint64_t generated_bulk;        /* Background events created by traffic sources. */
    uint64_t injected_events;       /* Events accepted into a source router's local VC. */
    uint64_t delivered_spikes;      /* Normal and urgent spikes delivered to destinations. */
    uint64_t delivered_bulk;        /* Bulk events delivered to their destinations. */
    uint64_t deposits_generated;    /* Backward deposit events created at destinations. */
    uint64_t deposits_completed;    /* Deposits that returned to the original source router. */
    uint64_t forwarded_events;      /* Successful router-to-router transfers. */
    uint64_t blocked_transfers;     /* Attempts blocked by a full downstream input VC. */
    uint64_t source_backpressure;   /* Cycles in which a source event waited for local VC space. */
    uint64_t dropped_events;        /* Invalid events explicitly rejected by safety checks. */
    uint64_t tau_updates;           /* Total router-local pheromone reinforcement operations. */
    uint64_t total_spike_latency;   /* Sum of delivered spike latencies in cycles. */
    uint64_t total_spike_hops;      /* Sum of delivered spike forward-hop counts. */
    uint64_t occupancy_samples;     /* Number of per-router/per-cycle occupancy samples. */
    uint64_t occupancy_sum;         /* Sum of all VC occupancies over those samples. */
    uint32_t max_vc_occupancy;      /* Maximum occupancy of any neighbour-input VC. */
    uint32_t max_injection_occupancy; /* Maximum occupancy of any local injection VC. */
    uint32_t max_router_events;     /* Maximum total number of queued events in one router. */
} MeshMetrics;



/* The complete mesh simulation state. */
typedef struct Mesh {
    struct GlobalConfig *cfg;         /* Pointer to the global configuration used by this run. */
    Router *routers;                /* Dynamically allocated router array. */
    uint32_t router_count;          /* Number of routers: mesh_width * mesh_height. */
    uint64_t cycle;                 /* Current simulation cycle. */
    uint32_t rng_state;             /* Deterministic pseudo-random generator state. */
    uint32_t next_event_id;         /* Next unique event identifier. */
    PendingList pending_transfers;  /* Events that will arrive at routers next cycle. */
    InjectionList pending_injections; /* Generated source events waiting for VC space. */
    MeshMetrics metrics;            /* Global network performance counters. */
} Mesh;



/* A request selected from one input VC for one output port. */
typedef struct {
    bool valid;                     /* True when this output has a winning request. */
    EventType event_type;           /* Event class of the winning request. */
    Port input_port;                /* Input VC containing the winning event. */
    Port output_port;               /* Output port requested by the event. */
    double score;                   /* Base priority plus age boost. */
    uint32_t age;                   /* Waiting age used for tie-breaking. */
    uint64_t sequence;              /* Arrival sequence used for final tie-breaking. */
} ArbiterWinner;

#endif                              /* End of include guard. */
