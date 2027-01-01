
/*
 * a router does not remove or lose a spike
 * when the downstream router's input Virtual Channel (VC)
 * is full.
 *
 * 
 *   Transfer is identified as blocked.Source VC occupancy remains unchanged. Original spike remains in the source VC.
 */

// C model design functions and strucued included 
#include "router.h"
#include "input_vcs.h"

// Declares the ESBMC assertion function.
extern void __ESBMC_assert(_Bool, const char *);
bool mesh_schedule_transfer(Mesh *mesh, int target_router, Port input_port, const Event *event)
{
    // Suppresses unused-parameter warnings.
    (void)mesh;
    (void)target_router;
    (void)input_port;
    (void)event;

    // Returns success as a placeholder if this external service is called.
    return true;
}

/*
 * Environment stub for creating a pheromone deposit.
 * Deposit creation is not the behaviour being verified here.
 */

 //we dont want to deoposit on atucal table during test simulation=>just duplicate deposition task
bool deposit_handler_create(Mesh *mesh, Router *router, const Event *event, uint64_t now)
{
    // Suppresses unused-parameter warnings.
    (void)mesh;
    (void)router;
    (void)event;
    (void)now;

    // Returns success as a placeholder.
    return true;
}
bool deposit_handler_on_receive(Router *router, Event *event, uint64_t now,
                                const GlobalConfig *cfg, MeshMetrics *metrics)
{
    // Suppresses unused-parameter warnings.
    (void)router;
    (void)event;
    (void)now;
    (void)cfg;
    (void)metrics;

    // Returns success as a placeholder.
    return true;
}

int main(void)
{
    // C model simulation setup.
    Router routers[2] = {{0}};
    Mesh mesh = {0};
    GlobalConfig cfg = {0};
    Event event = {0};
    QueueItem *source_head;

    // Stores the source VC occupancy before router processing.
    unsigned int before_count;

    // Configures the mesh to have two columns.
    cfg.mesh_w = 2;
    cfg.mesh_h = 1;
    cfg.vc_depth = 1;
    cfg.injection_depth = 2;
    cfg.hop_limit = 64;
    cfg.alpha = 1.0;
    cfg.beta = 0.5;
    cfg.rho = 0.05;
    cfg.tau_min = 0.10;
    cfg.tau_max = 5.0;
    cfg.age_step = 0.5;
    cfg.base_priority[EVENT_SPIKE] = 2;

    // Assigns router ID 0 to the source router.
    routers[0].id = 0;
    routers[0].x = 0;
    routers[0].y = 0;
    routers[1].id = 1;
    routers[1].x = 1;
    routers[1].y = 0;

    // Initializes Router 0's input virtual channels using the configuration.
    input_vcs_init(&routers[0].input_vcs, &cfg);
    input_vcs_init(&routers[1].input_vcs, &cfg);

    // Initializes the EAST pheromone value for destination router 1.
    routers[0].tau_table.entry[1][PORT_EAST].tau = 1.0;
    routers[0].tau_table.entry[1][PORT_EAST].last_cycle = 0;

    // Assigns a unique ID to the spike event.
    event.id = 77;
    event.type = EVENT_SPIKE;
    event.src = 0;
    event.dest = 1;
    event.created_cycle = 0;

    // Inserts the spike into Router 0's local-input VC and checks that insertion succeeds.
    __ESBMC_assert(input_vcs_enqueue(&routers[0].input_vcs,
                                     EVENT_SPIKE, PORT_LOCAL, &event),
                   "BP-C-01: source event is initially enqueued");

    // Sets the downstream WEST-input VC capacity to one event.
    routers[1].input_vcs.vc[EVENT_SPIKE][PORT_WEST].depth = 1;
    // Sets downstream VC occupancy to one, deliberately making it full.
    routers[1].input_vcs.vc[EVENT_SPIKE][PORT_WEST].count = 1;

    // Connects the global configuration to the mesh.
    mesh.cfg = &cfg;
    mesh.routers = routers;
    mesh.router_count = 2;
    mesh.cycle = 0;
    mesh.rng_state = 1;

    // Saves the source VC occupancy before router processing.
    before_count = routers[0].input_vcs.vc[EVENT_SPIKE][PORT_LOCAL].count;
    router_process(&routers[0], &mesh, &cfg);
    // Reads the source VC head after processing without removing the event.
    source_head = input_vcs_peek(&routers[0].input_vcs, EVENT_SPIKE, PORT_LOCAL);



    //CHEKING FINAL ASSERTIONS
    // Verifies that exactly one blocked transfer was recorded.
    __ESBMC_assert(mesh.metrics.blocked_transfers == 1,
                   "BP-C-01: full downstream VC is observed as a blocked transfer");

    // Verifies that source VC occupancy has not changed after the blocked transfer.
    __ESBMC_assert(routers[0].input_vcs.vc[EVENT_SPIKE][PORT_LOCAL].count == before_count,
                   "BP-C-01: router does not pop source VC when output is blocked");

    // Verifies that the original event with ID 77 remains in the source VC.
    __ESBMC_assert(source_head != NULL && source_head->event.id == 77,
                   "BP-C-01: original event remains at source after blocked send");

    // Verifies that the blocked event retains its valid EAST route.
    __ESBMC_assert(source_head->route_valid && source_head->route_port == PORT_EAST,
                   "BP-C-01: selected route remains cached while blocked");

    // Ends the verification harness.
    return 0;
}
