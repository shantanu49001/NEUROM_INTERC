#include <math.h>                            /* fabs checks floating-point results. */
#include <stdio.h>                           /* printf prints test progress. */
#include <string.h>                          /* memset clears test events. */
#include "global_config.h"                   /* Load baseline simulation values. */
#include "input_vcs.h"                      /* Test virtual-channel storage. */
#include "arbiter.h"                        /* Test priority-plus-aging arbitration. */
#include "tau_table.h"                      /* Test lazy pheromone evaporation. */
#include "route_select.h"                   /* Test legal route and beta filtering. */
#include "deposit_handler.h"                /* Test reverse-path reinforcement. */
#include "mesh_top.h"
#include "router.h"                       /* Test the complete mesh. */
#include "neuron_model.h"                   /* Test the separate neuron threshold model. */

static int failures = 0;                     /* Count failed test checks. */
static int tests = 0;                        /* Count all executed test groups. */

static void check(bool condition, const char *message) /* Print one PASS/FAIL result. */
{
    tests++;                                 /* Count this check. */
    if (condition) printf("  PASS: %s\n", message); /* Report a successful check. */
    else { printf("  FAIL: %s\n", message); failures++; } /* Report and count a failed check. */
}

static bool near(double a, double b, double eps) /* Compare floating-point values within tolerance. */
{
    return fabs(a - b) <= eps;               /* Return true when the difference is small enough. */
}

static void test_config_defaults(void) /* Test the separate global-configuration file. */
{
    GlobalConfig cfg;                        /* Create a local configuration for this test. */
    char message[128];                       /* Hold validation text. */
    config_reset_defaults(&cfg);             /* Load all default global constants. */
    check(cfg.mesh_w == 3 && cfg.mesh_h == 3, "default mesh is 3x3"); /* Check mesh default. */
    check(cfg.vc_depth == 4, "default input VC depth is four slots"); /* Check virtual-channel depth. */
    check(cfg.base_priority[EVENT_DEPOSIT] == 4 && cfg.base_priority[EVENT_SPIKE_URGENT] == 3 && cfg.base_priority[EVENT_SPIKE] == 2 && cfg.base_priority[EVENT_BULK] == 1, "event priorities match the research document"); /* Check event priority table. */
    check(cfg.alpha == 1.0 && cfg.beta == 0.5, "alpha exponent and beta selectivity defaults are separate"); /* Check alpha/beta meaning. */
    check(config_validate(&cfg, message, sizeof(message)), "default configuration passes validation"); /* Check configuration ranges. */
    cfg.beta = 2.0;                          /* Set beta outside the document's selectivity range. */
    check(!config_validate(&cfg, message, sizeof(message)), "beta greater than one is rejected"); /* Confirm beta is validated as a fraction. */
    config_reset_defaults(&cfg);              /* Restore defaults before the runtime-edit test. */
    check(config_set_value(&cfg, "alpha", 2.0) && near(cfg.alpha, 2.0, 1e-9), "runtime config API changes alpha safely"); /* Verify an allowed run-time update. */
    check(!config_set_value(&cfg, "beta", 2.0) && near(cfg.beta, 0.5, 1e-9), "invalid runtime beta update is rejected without changing the live value"); /* Verify transactional validation. */
    check(config_set_value(&cfg, "urgent_fraction", 0.20) && near(cfg.urgent_fraction, 0.20, 1e-9), "runtime config API changes the urgent-event traffic fraction"); /* Verify traffic-mix editing. */
    check(config_set_value(&cfg, "burst_on_rate", 0.40) && near(cfg.burst_on_rate, 0.40, 1e-9), "runtime config API changes the active burst rate"); /* Verify burst-rate editing. */
    check(!config_set_value(&cfg, "bulk_fraction", 0.90) && near(cfg.bulk_fraction, 0.02, 1e-9), "invalid event-class fractions are rejected without changing the live value"); /* Urgent plus bulk fractions cannot exceed one. */
}

static void test_input_vcs(void) /* Test the priority virtual-channel queues. */
{
    GlobalConfig cfg;                        /* Store queue-depth settings. */
    InputVCs vcs;                            /* Create a router's virtual-channel set. */
    Event event;                             /* Create a simple event packet. */
    QueueItem *head;                         /* Read the head item after insertion. */
    int i;                                   /* Loop over the queue's storage capacity. */
    config_reset_defaults(&cfg);             /* Start from documented settings. */
    input_vcs_init(&vcs, &cfg);              /* Initialize all event-class/input-port VCs. */
    memset(&event, 0, sizeof(event));        /* Clear the event packet. */
    event.type = EVENT_SPIKE;                /* Select the normal spike VC. */
    for (i = 0; i < 4; i++) { event.id = (uint32_t)(i + 1); check(input_vcs_enqueue(&vcs, EVENT_SPIKE, PORT_WEST, &event), "normal spike inserted into WEST VC"); } /* Fill four slots. */
    check(!input_vcs_has_space(&vcs, EVENT_SPIKE, PORT_WEST), "full VC reports no remaining credit"); /* Check full queue. */
    check(input_vcs_has_space(&vcs, EVENT_SPIKE_URGENT, PORT_WEST), "urgent events use a separate VC from normal spikes"); /* Verify class isolation. */
    head = input_vcs_peek(&vcs, EVENT_SPIKE, PORT_WEST); /* Inspect the oldest normal spike. */
    check(head != NULL && head->event.id == 1, "VC returns the oldest queued event first"); /* Verify FIFO ordering within one VC. */
    input_vcs_age_all(&vcs, &cfg);           /* Advance waiting age for every stored event. */
    head = input_vcs_peek(&vcs, EVENT_SPIKE, PORT_WEST); /* Read the head again after aging. */
    check(head != NULL && head->wait_age == 1, "waiting age increments once per router cycle"); /* Verify age counter. */
    input_vcs_pop(&vcs, EVENT_SPIKE, PORT_WEST); /* Remove the oldest event. */
    check(input_vcs_has_space(&vcs, EVENT_SPIKE, PORT_WEST), "removing an event returns one VC credit"); /* Verify that storage space is reused. */
    check(input_vcs_occupancy(&vcs) == 3, "router occupancy counts events across VCs"); /* Verify occupancy count. */
}

static void test_arbiter_aging(void) /* Test priority score and starvation-prevention aging. */
{
    GlobalConfig cfg;                        /* Store the priority settings. */
    Router router;                           /* Create one test router. */
    Event urgent;                            /* Create urgent event. */
    Event bulk;                              /* Create bulk event. */
    ArbiterWinner winners[OUTPUT_PORT_COUNT]; /* Hold arbitration results. */
    QueueItem *item;                         /* Access each VC head to set an illustrative age. */
    config_reset_defaults(&cfg);             /* Load base priorities and age step. */
    router_init(&router, 0, &cfg);           /* Initialize router zero. */
    memset(&urgent, 0, sizeof(urgent));      /* Clear urgent event fields. */
    urgent.id = 10; urgent.type = EVENT_SPIKE_URGENT; /* Set urgent class and ID. */
    memset(&bulk, 0, sizeof(bulk));          /* Clear bulk event fields. */
    bulk.id = 20; bulk.type = EVENT_BULK;    /* Set bulk class and ID. */
    check(input_vcs_enqueue(&router.input_vcs, EVENT_SPIKE_URGENT, PORT_LOCAL, &urgent), "urgent event enters its local VC"); /* Insert urgent event. */
    check(input_vcs_enqueue(&router.input_vcs, EVENT_BULK, PORT_LOCAL, &bulk), "bulk event enters its separate local VC"); /* Insert bulk event. */
    item = input_vcs_peek(&router.input_vcs, EVENT_SPIKE_URGENT, PORT_LOCAL); /* Access urgent head. */
    item->route_valid = true; item->route_port = PORT_EAST; item->route_target = 1; item->wait_age = 1; /* Give urgent event score 3.5. */
    item = input_vcs_peek(&router.input_vcs, EVENT_BULK, PORT_LOCAL); /* Access bulk head. */
    item->route_valid = true; item->route_port = PORT_EAST; item->route_target = 1; item->wait_age = 8; /* Give bulk event score 5.0. */
    arbiter_prepare_scores(&router, &cfg); arbiter_select_outputs(&router, winners); /* Arbitrate the two requests for EAST. */
    check(winners[PORT_EAST].valid, "arbiter produces an EAST output winner"); /* Confirm a winner exists. */
    check(winners[PORT_EAST].event_type == EVENT_BULK, "aging lets an old BULK event beat a fresh urgent event"); /* Verify starvation-prevention example. */
}

static void test_tau_lazy_decay(void) /* Test the per-entry lazy evaporation calculation. */
{
    GlobalConfig cfg;                        /* Store evaporation settings. */
    TauTable table;                           /* Create a local router pheromone table. */
    double value;                             /* Hold the refreshed pheromone. */
    config_reset_defaults(&cfg);              /* rho is 0.05 and initial tau is 1.0. */
    tau_table_init(&table, &cfg);              /* Initialize all destination/port entries. */
    value = tau_table_refresh(&table, 7, PORT_EAST, 2, &cfg); /* Refresh after two cycles. */
    check(near(value, 0.9025, 1e-6), "lazy decay applies 1.0 * 0.95^2 = 0.9025"); /* Verify multiplicative decay. */
    tau_table_deposit(&table, 7, PORT_EAST, 2, 0.5, &cfg); /* Deposit after refreshing at the same cycle. */
    check(near(table.entry[7][PORT_EAST].tau, 1.4025, 1e-6), "deposit is added after evaporation"); /* Verify evaporate-then-deposit ordering. */
    check(table.entry[7][PORT_EAST].last_cycle == 2, "last-refresh timestamp updates after deposit"); /* Verify timestamp. */
}

static void test_route_selection(void) /* Test west-first candidates, beta filtering and alpha probability weights. */
{
    GlobalConfig cfg;                        /* Store routing settings. */
    Router router;                           /* Create one router with a local tau table. */
    QueueItem item;                           /* Create a route-selection request. */
    uint32_t rng = 12345;                     /* Use a fixed seed for repeatability. */
    int count_east = 0;                       /* Count East selections. */
    int count_south = 0;                      /* Count South selections. */
    int i;                                     /* Loop for the probability demonstration. */
    config_reset_defaults(&cfg);              /* Start with alpha=1 and beta=0.5. */
    cfg.mesh_w = 2; cfg.mesh_h = 2;           /* Use the 2x2 worked-example topology. */
    router_init(&router, 0, &cfg);             /* Router zero is A at coordinate (0,0). */
    router.tau_table.entry[3][PORT_EAST].tau = 3.0; /* Give the East path a stronger pheromone. */
    router.tau_table.entry[3][PORT_SOUTH].tau = 1.0; /* Give the South path weaker pheromone. */
    memset(&item, 0, sizeof(item));            /* Clear route request metadata. */
    item.event.type = EVENT_SPIKE;             /* Select a forward spike. */
    item.event.dest = 3;                       /* Destination is D at coordinate (1,1). */
    cfg.beta = 1.0;                            /* Keep only ports equal to the strongest pheromone. */
    check(route_select_choose(&router, &item, &cfg, 0, &rng), "route selector finds a legal minimal port"); /* Run route selector. */
    check(item.route_port == PORT_EAST, "beta=1 selects only the strongest pheromone direction"); /* Verify threshold filtering. */
    cfg.beta = 0.30;                           /* Lower beta so both paths are eligible. */
    cfg.alpha = 0.0;                           /* Alpha zero gives equal weight to eligible ports. */
    for (i = 0; i < 4000; i++) {               /* Repeat probabilistic selection many times. */
        item.route_valid = false;               /* Require a fresh sample each time. */
        route_select_choose(&router, &item, &cfg, 0, &rng); /* Sample a port. */
        if (item.route_port == PORT_EAST) count_east++; /* Count East selections. */
        if (item.route_port == PORT_SOUTH) count_south++; /* Count South selections. */
    }
    check(count_east > 1700 && count_east < 2300 && count_south > 1700 && count_south < 2300, "alpha=0 samples eligible ports approximately uniformly"); /* Check uniform random selection. */
    cfg.alpha = 2.0;                           /* Make the pheromone exponent favour the stronger path. */
    count_east = 0; count_south = 0;            /* Clear counts for the second probability experiment. */
    for (i = 0; i < 4000; i++) {               /* Repeat route sampling with alpha equal to two. */
        item.route_valid = false;               /* Request a fresh route choice. */
        route_select_choose(&router, &item, &cfg, 0, &rng); /* Sample using tau raised to alpha. */
        if (item.route_port == PORT_EAST) count_east++; /* Count the strong East path. */
        if (item.route_port == PORT_SOUTH) count_south++; /* Count the weaker South path. */
    }
    check(count_east > 3300 && count_south < 700, "alpha=2 strongly favours the higher-pheromone path"); /* Verify alpha changes the probability distribution. */
    cfg.mesh_w = 3; cfg.mesh_h = 3;            /* Use a 3x3 mesh for the west-first check. */
    router_init(&router, 2, &cfg);             /* Router two is at coordinate (2,0). */
    memset(&item, 0, sizeof(item));            /* Clear the next route request. */
    item.event.type = EVENT_SPIKE;             /* Select a spike event. */
    item.event.dest = 6;                       /* Destination six is at coordinate (0,2). */
    item.event.hops = 0;                       /* No hops have been taken yet. */
    check(route_select_choose(&router, &item, &cfg, 0, &rng) && item.route_port == PORT_WEST, "west-first routing allows WEST before vertical movement"); /* Verify deadlock-safe minimal candidate rule. */
}

static void test_deposit_reverse_path(void) /* Test that a backward deposit reinforces every router on the recorded path. */
{
    GlobalConfig cfg;                         /* Store pheromone parameters. */
    Router a;                                 /* Source router A. */
    Router b;                                 /* Intermediate router B. */
    Event deposit;                            /* Backward deposit message. */
    MeshMetrics metrics;                      /* Collect update and completion counts. */
    bool keep;                                /* Store whether the deposit must continue. */
    config_reset_defaults(&cfg);               /* Load initial tau and decay values. */
    cfg.mesh_w = 2; cfg.mesh_h = 2;            /* Use the PDF's 2x2 example. */
    router_init(&a, 0, &cfg);                  /* Initialize source router A. */
    router_init(&b, 1, &cfg);                  /* Initialize intermediate router B. */
    memset(&deposit, 0, sizeof(deposit));      /* Clear the deposit packet. */
    memset(&metrics, 0, sizeof(metrics));      /* Clear test counters. */
    deposit.type = EVENT_DEPOSIT;              /* Mark this event as a deposit. */
    deposit.learn_dest = 3;                    /* The original spike destination is router D. */
    deposit.path_len = 2;                      /* The spike used two forward hops. */
    deposit.path[0].router_id = 0; deposit.path[0].out_port = PORT_EAST; /* A forwarded East. */
    deposit.path[1].router_id = 1; deposit.path[1].out_port = PORT_SOUTH; /* B forwarded South. */
    deposit.deposit_pos = 1;                   /* The deposit first reaches B. */
    deposit.reward = 2.5;                      /* Use the worked-example reward. */
    keep = deposit_handler_on_receive(&b, &deposit, 9, &cfg, &metrics); /* Apply B's recorded-port reinforcement. */
    check(keep && deposit.deposit_pos == 0, "deposit updates intermediate router B and continues backward"); /* Verify first reverse hop. */
    check(near(b.tau_table.entry[3][PORT_SOUTH].tau, 3.130249, 1e-5), "B reinforces destination 3 via SOUTH"); /* Verify selective destination/port update. */
    keep = deposit_handler_on_receive(&a, &deposit, 10, &cfg, &metrics); /* Apply A's recorded-port reinforcement. */
    check(!keep && deposit.deposit_pos == -1, "deposit completes after updating source router A"); /* Verify final reverse hop. */
    check(near(a.tau_table.entry[3][PORT_EAST].tau, 3.098737, 1e-5), "A reinforces destination 3 via EAST"); /* Verify A's selective update. */
    check(metrics.tau_updates == 2 && metrics.deposits_completed == 1, "both routers update and the deposit is completed once"); /* Verify learning counters. */
}

static void test_neuron_threshold(void) /* Test that Vth belongs to neuron state, not router storage. */
{
    GlobalConfig cfg;                         /* Store neuron threshold settings. */
    NeuronState neuron;                        /* Create one neuron's state. */
    double value;                              /* Hold refreshed threshold. */
    config_reset_defaults(&cfg);               /* Load base threshold 1.0, theta_plus 0.05 and rho_th 0.01. */
    neuron_init(&neuron, &cfg);                /* Initialize the per-neuron threshold. */
    neuron_on_spike(&neuron, 0, &cfg);         /* First firing raises threshold. */
    neuron_on_spike(&neuron, 0, &cfg);         /* Second firing raises it again. */
    check(near(neuron.vth, 1.10, 1e-6), "two spikes raise neuron Vth from 1.00 to 1.10"); /* Verify spike increments. */
    value = neuron_refresh_vth(&neuron, 50, &cfg); /* Apply fifty cycles of lazy threshold decay. */
    check(value < 1.10 && value > 1.00, "neuron Vth decays toward its base threshold"); /* Verify homeostatic return. */
}

static void test_credit_backpressure(void) /* Verify a blocked output keeps the source event in its input VC. */
{
    GlobalConfig cfg;                         /* Store mesh and VC settings. */
    Mesh mesh;                                 /* Create a two-router test mesh. */
    Event filler;                              /* Create events to fill the downstream input VC. */
    Event spike;                               /* Create the event that will be blocked. */
    int i;                                     /* Loop to fill the downstream VC. */
    config_reset_defaults(&cfg);               /* Load standard queue settings. */
    cfg.mesh_w = 2; cfg.mesh_h = 2;             /* Use a small 2x2 mesh. */
    check(mesh_init(&mesh, &cfg), "mesh initializes for credit/backpressure test"); /* Create routers and queues. */
    memset(&filler, 0, sizeof(filler));         /* Clear the filler event. */
    filler.type = EVENT_SPIKE;                 /* Fill the normal-spike VC. */
    for (i = 0; i < (int)cfg.vc_depth; i++) { filler.id = (uint32_t)i; check(input_vcs_enqueue(&mesh.routers[1].input_vcs, EVENT_SPIKE, PORT_WEST, &filler), "downstream WEST VC accepts filler event"); } /* Occupy every downstream credit. */
    memset(&spike, 0, sizeof(spike));           /* Clear the event that will attempt forwarding. */
    spike.id = 99; spike.type = EVENT_SPIKE;    /* Give it a recognizable ID and normal priority. */
    spike.src = 0; spike.dest = 1;              /* Router zero sends East to router one. */
    check(input_vcs_enqueue(&mesh.routers[0].input_vcs, EVENT_SPIKE, PORT_LOCAL, &spike), "source router stores the event before forwarding"); /* Insert into the source local VC. */
    router_process(&mesh.routers[0], &mesh, &cfg); /* Ask router zero to select and attempt its output. */
    check(mesh.metrics.blocked_transfers == 1, "full downstream VC creates one blocked transfer attempt"); /* Verify credit-based backpressure. */
    check(input_vcs_occupancy(&mesh.routers[0].input_vcs) == 1, "blocked event remains stored at the source router"); /* Verify no event loss. */
    check(mesh.metrics.forwarded_events == 0 && mesh.metrics.dropped_events == 0, "blocked transfer is neither forwarded nor dropped"); /* Verify safe blocked behaviour. */
    mesh_destroy(&mesh);                        /* Release all allocated mesh memory. */
}

static void test_runtime_parameter_update(void) /* Test safe live rho changes while preserving lazy-decay history. */
{
    GlobalConfig cfg;                         /* Store global run-time settings. */
    Mesh mesh;                                 /* Create routers with local pheromone tables. */
    double expected;                           /* Hold the value after old-rho decay. */
    config_reset_defaults(&cfg);               /* Start with rho equal to 0.05. */
    cfg.mesh_w = 2; cfg.mesh_h = 2;             /* Use a small mesh for the update test. */
    check(mesh_init(&mesh, &cfg), "mesh initializes for runtime parameter update"); /* Allocate router tables. */
    mesh.routers[0].tau_table.entry[3][PORT_EAST].tau = 1.0; /* Set one known pheromone value. */
    mesh.routers[0].tau_table.entry[3][PORT_EAST].last_cycle = 0; /* Mark it as last touched at cycle zero. */
    mesh.cycle = 10;                            /* Pretend the live simulation has reached cycle ten. */
    check(mesh_set_parameter(&mesh, &cfg, "rho", 0.10), "runtime rho update is accepted at a cycle boundary"); /* Refresh with old rho, then install new rho. */
    expected = pow(0.95, 10.0);                  /* Calculate ten cycles of old rho=0.05 decay. */
    check(near(mesh.routers[0].tau_table.entry[3][PORT_EAST].tau, expected, 1e-6), "old rho is applied before the new rho takes effect"); /* Check no decay history is lost. */
    check(mesh.routers[0].tau_table.entry[3][PORT_EAST].last_cycle == 10, "tau timestamp is advanced to the parameter-update cycle"); /* Check timestamp. */
    tau_table_refresh(&mesh.routers[0].tau_table, 3, PORT_EAST, 11, &cfg); /* Read the entry one cycle after the change. */
    check(near(mesh.routers[0].tau_table.entry[3][PORT_EAST].tau, expected * 0.90, 1e-6), "new rho is used after the parameter-update cycle"); /* Check new evaporation rate. */
    mesh_destroy(&mesh);                        /* Release allocated mesh memory. */
}

static void test_single_spike_mesh(void) /* Test end-to-end spike delivery and reverse deposit in a 3x3 mesh. */
{
    GlobalConfig cfg;                         /* Store the test configuration. */
    Mesh mesh;                                 /* Create the complete 3x3 mesh. */
    config_reset_defaults(&cfg);               /* Start from the research-document defaults. */
    cfg.mesh_w = 3; cfg.mesh_h = 3;             /* Use the 3x3 test mesh. */
    cfg.cycles = 100;                           /* Give the forward spike and backward deposit enough cycles. */
    cfg.traffic = TRAFFIC_SINGLE;               /* Generate one corner-to-corner spike. */
    check(mesh_init(&mesh, &cfg), "3x3 mesh initializes for the single-spike test"); /* Allocate router state. */
    mesh_run(&mesh, &cfg);                      /* Run forward spike, delivery and reverse deposit. */
    check(mesh.metrics.generated_spikes == 1, "single traffic mode generates exactly one spike"); /* Verify source generation. */
    check(mesh.metrics.delivered_spikes == 1, "single spike reaches destination router"); /* Verify end-to-end delivery. */
    check(mesh.metrics.deposits_generated == 1, "destination creates one backward deposit"); /* Verify reward generation. */
    check(mesh.metrics.deposits_completed == 1, "backward deposit returns through the complete path"); /* Verify reverse learning path. */
    check(mesh.metrics.tau_updates == 4, "each of the four forward-path routers updates its own tau entry"); /* Verify router-local learning. */
    check(mesh.metrics.total_spike_hops == 4, "minimal 3x3 corner-to-corner route uses four forward hops"); /* Verify route length. */
    check(mesh.metrics.forwarded_events == 8, "four forward hops and four backward deposit hops are transferred"); /* Verify both directions of traffic. */
    check(mesh.metrics.dropped_events == 0, "single-spike route has no dropped events"); /* Verify loss-free baseline. */
    mesh_destroy(&mesh);                       /* Release routers and pending event lists. */
}

static void test_urgent_reward_extension(void) /* Test the optional higher reward for urgent spikes. */
{
    GlobalConfig cfg;                          /* Store Q and reward multipliers. */
    Mesh mesh;                                  /* Use a small mesh only to create deposit events. */
    Router router;                              /* Destination router. */
    Event spike;                                /* Original spike packet. */
    double normal_reward;                       /* Reward generated for a normal spike. */
    double urgent_reward;                       /* Reward generated for an urgent spike. */
    config_reset_defaults(&cfg);                /* Load Q=10 and urgent scale 1.5. */
    cfg.mesh_w = 2; cfg.mesh_h = 2;              /* Set a valid small mesh. */
    check(mesh_init(&mesh, &cfg), "mesh initializes for urgent reward comparison"); /* Allocate pending-event storage. */
    router_init(&router, 3, &cfg);              /* Use destination router three. */
    memset(&spike, 0, sizeof(spike));           /* Clear original spike fields. */
    spike.type = EVENT_SPIKE;                   /* Start with a normal spike. */
    spike.src = 0; spike.dest = 3;              /* Define source and destination. */
    spike.created_cycle = 0;                    /* Set generation time. */
    spike.path_len = 1;                          /* Record one path hop. */
    spike.path[0].router_id = 0; spike.path[0].out_port = PORT_EAST; /* Record the source's forward direction. */
    deposit_handler_create(&mesh, &router, &spike, 10); /* Generate a normal deposit after ten cycles. */
    normal_reward = mesh.pending_transfers.items[0].event.reward; /* Read the generated reward. */
    spike.type = EVENT_SPIKE_URGENT;             /* Change the original event to urgent. */
    deposit_handler_create(&mesh, &router, &spike, 10); /* Generate the urgent deposit with the same latency. */
    urgent_reward = mesh.pending_transfers.items[1].event.reward; /* Read the urgent reward. */
    check(near(normal_reward, 1.0, 1e-6), "normal reward equals Q/latency"); /* Verify the document's base reward. */
    check(near(urgent_reward, 1.5, 1e-6), "urgent reward uses the configured 1.5 extension multiplier"); /* Verify user-requested priority reinforcement extension. */
    mesh_destroy(&mesh);                        /* Free the temporary mesh. */
}

int main(void) /* Run each independent C-model test. */
{
    printf("\n=== PHEROMONE NoC MODEL TESTS ===\n"); /* Print test-suite heading. */
    test_config_defaults();                     /* Test global constants and validation. */
    test_input_vcs();                            /* Test input virtual channels. */
    test_arbiter_aging();                        /* Test priority and aging. */
    test_tau_lazy_decay();                       /* Test lazy evaporation and deposit order. */
    test_route_selection();                      /* Test alpha, beta and deadlock-safe candidates. */
    test_deposit_reverse_path();                 /* Test backward selective reinforcement. */
    test_neuron_threshold();                     /* Test separate neuron threshold adaptation. */
    test_urgent_reward_extension();              /* Test optional urgent-spike reward scaling. */
    test_credit_backpressure();                   /* Test downstream credit handling and retained events. */
    test_runtime_parameter_update();              /* Test safe run-time parameter changes. */
    test_single_spike_mesh();                    /* Test the complete 3x3 mesh. */
    printf("\nChecks: %d, failures: %d\n", tests, failures); /* Print the total check count. */
    if (failures == 0) printf("C_MODEL_TESTS: ALL PASSED\n"); /* Report success. */
    else printf("C_MODEL_TESTS: FAILURES FOUND\n"); /* Report any failed check. */
    return failures == 0 ? 0 : 1;               /* Return shell status. */
}
