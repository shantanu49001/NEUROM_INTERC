#include "scenarios.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The maximum-sized model is several MiB; keep it in static storage rather than the Windows stack. */
static Simulation s;

static size_t occupancy(const Simulation *s)
{
    return mesh_total_occupancy(&s->mesh);
}

static int conservation_ok(const Simulation *s)
{
    return s->metrics.generated == s->metrics.delivered + s->metrics.dropped + occupancy(s) &&
           s->metrics.injected == s->metrics.delivered + occupancy(s);
}

static int file_contains(const char *path, const char *needle)
{
    FILE *f = fopen(path, "rb");
    char *buffer;
    long size;
    int found = 0;
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    size = ftell(f);
    if (size < 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 0; }
    buffer = (char *)malloc((size_t)size + 1U);
    if (!buffer) { fclose(f); return 0; }
    if (fread(buffer, 1, (size_t)size, f) == (size_t)size) {
        buffer[size] = '\0';
        found = strstr(buffer, needle) != NULL;
    }
    free(buffer);
    fclose(f);
    return found;
}

static int vcd_signal_has_value(const char *path, const char *signal_name, uint64_t expected)
{
    FILE *f = fopen(path, "r");
    char line[2048], wanted_id[32] = "";
    unsigned width = 0;
    int found = 0, in_values = 0;
    if (!f) return 0;
    while (fgets(line, sizeof(line), f)) {
        if (!in_values && strstr(line, "$var wire ") != NULL) {
            char id[32], name[128];
            unsigned w;
            if (sscanf(line, "$var wire %u %31s %127s", &w, id, name) == 3 &&
                strcmp(name, signal_name) == 0) {
                (void)snprintf(wanted_id, sizeof(wanted_id), "%s", id);
                width = w;
            }
        }
        if (strstr(line, "$enddefinitions $end") != NULL) in_values = 1;
        if (in_values && wanted_id[0] != '\0' && line[0] == 'b') {
            char bits[256], id[32];
            uint64_t value = 0;
            size_t i;
            if (sscanf(line, "b%255s %31s", bits, id) != 2 || strcmp(id, wanted_id) != 0) continue;
            for (i = 0; bits[i] != '\0'; ++i) {
                if (bits[i] != '0' && bits[i] != '1') { value = UINT64_MAX; break; }
                value = (value << 1) | (uint64_t)(bits[i] == '1');
            }
            if (value == expected && width <= 64U) found = 1;
        }
    }
    fclose(f);
    return found;
}

static int event_csv_matches_metrics(const char *prefix, uint32_t cycles)
{
    char metrics_path[256], events_path[256], line[2048];
    uint32_t *link = NULL, *delivered = NULL, *injected = NULL, *dropped = NULL;
    FILE *events = NULL, *metrics = NULL;
    uint64_t cum_link = 0, cum_delivered = 0, cum_injected = 0, cum_dropped = 0;
    uint32_t c;
    int ok = 1;
    (void)snprintf(metrics_path, sizeof(metrics_path), "%s_metrics.csv", prefix);
    (void)snprintf(events_path, sizeof(events_path), "%s_events.csv", prefix);
    link = (uint32_t *)calloc(cycles, sizeof(uint32_t));
    delivered = (uint32_t *)calloc(cycles, sizeof(uint32_t));
    injected = (uint32_t *)calloc(cycles, sizeof(uint32_t));
    dropped = (uint32_t *)calloc(cycles, sizeof(uint32_t));
    if (!link || !delivered || !injected || !dropped) { ok = 0; goto cleanup; }
    events = fopen(events_path, "r");
    if (!events) { ok = 0; goto cleanup; }
    (void)fgets(line, sizeof(line), events); /* header */
    while (fgets(line, sizeof(line), events)) {
        char copy[2048], *fields[24], *tok;
        size_t n = 0;
        uint32_t cycle;
        (void)snprintf(copy, sizeof(copy), "%s", line);
        tok = strtok(copy, ",");
        while (tok && n < sizeof(fields) / sizeof(fields[0])) {
            fields[n++] = tok;
            tok = strtok(NULL, ",");
        }
        if (n < 12) continue;
        cycle = (uint32_t)strtoul(fields[0], NULL, 10);
        if (cycle >= cycles) continue;
        if (strcmp(fields[1], "REQUEST") == 0 && strcmp(fields[11], "TRANSFERRED") == 0) link[cycle]++;
        else if (strcmp(fields[1], "REQUEST") == 0 && strcmp(fields[11], "DELIVERED") == 0) delivered[cycle]++;
        else if (strcmp(fields[1], "INJECT") == 0 && strcmp(fields[11], "ACCEPTED") == 0) injected[cycle]++;
        else if (strcmp(fields[1], "DROP_AT_SOURCE") == 0) dropped[cycle]++;
    }
    fclose(events); events = NULL;

    metrics = fopen(metrics_path, "r");
    if (!metrics) { ok = 0; goto cleanup; }
    (void)fgets(line, sizeof(line), metrics); /* header */
    for (c = 0; c < cycles; ++c) {
        char copy[2048], *fields[48], *tok;
        size_t n = 0;
        uint32_t cycle;
        uint64_t generated_total, injected_total, delivered_total, dropped_total, links_total;
        uint32_t links_this_cycle;
        if (!fgets(line, sizeof(line), metrics)) { ok = 0; break; }
        (void)snprintf(copy, sizeof(copy), "%s", line);
        tok = strtok(copy, ",");
        while (tok && n < sizeof(fields) / sizeof(fields[0])) {
            fields[n++] = tok;
            tok = strtok(NULL, ",");
        }
        if (n < 35) { ok = 0; break; }
        cycle = (uint32_t)strtoul(fields[0], NULL, 10);
        generated_total = strtoull(fields[10], NULL, 10);
        injected_total = strtoull(fields[11], NULL, 10);
        delivered_total = strtoull(fields[12], NULL, 10);
        dropped_total = strtoull(fields[14], NULL, 10);
        links_this_cycle = (uint32_t)strtoul(fields[15], NULL, 10);
        links_total = strtoull(fields[16], NULL, 10);
        cum_link += link[c]; cum_delivered += delivered[c];
        cum_injected += injected[c]; cum_dropped += dropped[c];
        if (cycle != c || links_this_cycle != link[c] || links_total != cum_link ||
            delivered_total != cum_delivered || injected_total != cum_injected ||
            dropped_total != cum_dropped || generated_total != cum_injected + cum_dropped) {
            ok = 0; break;
        }
    }
cleanup:
    if (events) fclose(events);
    if (metrics) fclose(metrics);
    free(link); free(delivered); free(injected); free(dropped);
    return ok;
}

static int events_show_moving_destinations_and_routes(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[2048];
    unsigned char destinations[MAX_MESH_DIM][MAX_MESH_DIM] = {{0}};
    unsigned char output_ports[4] = {0, 0, 0, 0};
    int destination_count = 0, route_count = 0;
    if (!f) return 0;
    (void)fgets(line, sizeof(line), f);
    while (fgets(line, sizeof(line), f)) {
        char copy[2048], *fields[24], *tok;
        size_t n = 0;
        (void)snprintf(copy, sizeof(copy), "%s", line);
        tok = strtok(copy, ",");
        while (tok && n < sizeof(fields) / sizeof(fields[0])) { fields[n++] = tok; tok = strtok(NULL, ","); }
        if (n < 12) continue;
        if (strcmp(fields[1], "INJECT") == 0) {
            int dx = atoi(fields[8]), dy = atoi(fields[9]);
            if (dx >= 0 && dx < MAX_MESH_DIM && dy >= 0 && dy < MAX_MESH_DIM && !destinations[dy][dx]) {
                destinations[dy][dx] = 1; destination_count++;
            }
        }
        if (strcmp(fields[1], "REQUEST") == 0 && strcmp(fields[11], "TRANSFERRED") == 0) {
            const char *p = fields[10];
            int index = -1;
            if (strcmp(p, "N") == 0) index = PORT_NORTH;
            else if (strcmp(p, "S") == 0) index = PORT_SOUTH;
            else if (strcmp(p, "E") == 0) index = PORT_EAST;
            else if (strcmp(p, "W") == 0) index = PORT_WEST;
            if (index >= 0 && !output_ports[index]) { output_ports[index] = 1; route_count++; }
        }
    }
    fclose(f);
    return destination_count > 1 && route_count > 1;
}

static uint64_t csv_data_rows(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[2048];
    uint64_t rows = 0;
    if (!f) return 0;
    (void)fgets(line, sizeof(line), f); /* header */
    while (fgets(line, sizeof(line), f)) if (line[0] != '\0' && line[0] != '\n') rows++;
    fclose(f);
    return rows;
}

static int run_scenario(const char *name, SimConfig *cfg, int verbose,
                        Simulation *out_sim, char *prefix, size_t prefix_size)
{
    int ok;
    (void)snprintf(prefix, prefix_size, "results/%s", name);
    cfg->quiet = verbose ? 0 : 1;
    if (!sim_init(out_sim, cfg, prefix)) {
        fprintf(stderr, "[FAIL] %s: simulator initialization failed\n", name);
        return 0;
    }
    ok = sim_run(out_sim);
    if (!ok) fprintf(stderr, "[FAIL] %s: cycle-driven simulation or an invariant failed\n", name);
    sim_close(out_sim);
    return ok;
}

static int test_t1(int verbose)
{
    SimConfig c; char prefix[128];
    sim_default_config(&c);
    c.width = 4; c.height = 4; c.fifo_depth = 4; c.cycles = 30;
    c.pattern = TRAFFIC_SINGLE; c.vth = 1; c.injection_per_mille = 1000;
    c.single_dst_x = 2; c.single_dst_y = 1; c.seed = 11;
    if (!run_scenario("T1_single_spike_delivery", &c, verbose, &s, prefix, sizeof(prefix))) return 0;
    {
        int ok = s.metrics.generated == 1 && s.metrics.injected == 1 &&
                 s.metrics.delivered == 1 && s.metrics.dropped == 0 && occupancy(&s) == 0 &&
                 s.metrics.hop_histogram[3] == 1 && s.metrics.duplicate_deliveries == 0 &&
                 s.metrics.illegal_route_decisions == 0 && conservation_ok(&s);
        if (ok) printf("[PASS] T1_single_spike_delivery: ID delivered once, 3 legal hops, accounting conserved\n");
        else printf("[FAIL] T1_single_spike_delivery: generated=%llu delivered=%llu waiting=%zu drops=%llu hop3=%llu\n",
                    (unsigned long long)s.metrics.generated, (unsigned long long)s.metrics.delivered,
                    occupancy(&s), (unsigned long long)s.metrics.dropped,
                    (unsigned long long)s.metrics.hop_histogram[3]);
        return ok;
    }
}

static int test_t2(int verbose)
{
    SimConfig c; char prefix[128];
    sim_default_config(&c);
    c.width = 4; c.height = 4; c.fifo_depth = 8; c.cycles = 400;
    c.pattern = TRAFFIC_UNIFORM; c.vth = 1; c.injection_per_mille = 90; c.seed = 22;
    if (!run_scenario("T2_uniform_traffic", &c, verbose, &s, prefix, sizeof(prefix))) return 0;
    {
        int ok = s.metrics.generated > 0 && s.metrics.delivered > 0 && s.metrics.transfers > 0 &&
                 s.metrics.latency_samples == s.metrics.delivered && conservation_ok(&s);
        printf("[%s] T2_uniform_traffic: generated=%llu delivered=%llu throughput=%.4f spike/cycle avg_latency=%.3f\n",
               ok ? "PASS" : "FAIL", (unsigned long long)s.metrics.generated,
               (unsigned long long)s.metrics.delivered,
               (double)s.metrics.delivered / (double)c.cycles,
               s.metrics.latency_samples ? (double)s.metrics.latency_sum / (double)s.metrics.latency_samples : 0.0);
        return ok;
    }
}

static int test_t3(int verbose)
{
    SimConfig c; char prefix[128];
    sim_default_config(&c);
    c.width = 4; c.height = 4; c.fifo_depth = 3; c.cycles = 350;
    c.pattern = TRAFFIC_BURSTY; c.vth = 1; c.injection_per_mille = 450;
    c.hotspot_x = 2; c.hotspot_y = 2; c.burst_period = 20; c.burst_on_cycles = 10; c.seed = 33;
    if (!run_scenario("T3_hotspot_burst_congestion", &c, verbose, &s, prefix, sizeof(prefix))) return 0;
    {
        int ok = s.metrics.generated > 0 &&
                 (s.metrics.blocked_transfers > 0 || s.metrics.dropped > 0 || s.metrics.congestion_episodes > 0) &&
                 conservation_ok(&s);
        printf("[%s] T3_hotspot_burst_congestion: blocked=%llu full=%llu drops=%llu congestion_episodes=%llu\n",
               ok ? "PASS" : "FAIL", (unsigned long long)s.metrics.blocked_transfers,
               (unsigned long long)s.metrics.full_blocked_transfers,
               (unsigned long long)s.metrics.dropped,
               (unsigned long long)s.metrics.congestion_episodes);
        return ok;
    }
}

static int test_t4(int verbose)
{
    SimConfig c; char prefix[128];
    sim_default_config(&c);
    c.width = 5; c.height = 4; c.fifo_depth = 6; c.cycles = 300;
    c.pattern = TRAFFIC_MOVING_HOTSPOT; c.vth = 2; c.injection_per_mille = 40;
    c.hotspot_x = 1; c.hotspot_y = 1; c.moving_period = 15; c.seed = 44;
    if (!run_scenario("T4_moving_hotspot_adaptation", &c, verbose, &s, prefix, sizeof(prefix))) return 0;
    {
        int ok = s.metrics.generated > 0 && s.metrics.pheromone_updates > 0 &&
                 s.metrics.illegal_route_decisions == 0 && conservation_ok(&s) &&
                 events_show_moving_destinations_and_routes("results/T4_moving_hotspot_adaptation_events.csv");
        printf("[%s] T4_moving_hotspot_adaptation: generated=%llu deposits=%llu delivered=%llu; multiple destinations/routes=%s\n",
               ok ? "PASS" : "FAIL", (unsigned long long)s.metrics.generated,
               (unsigned long long)s.metrics.pheromone_updates,
               (unsigned long long)s.metrics.delivered,
               events_show_moving_destinations_and_routes("results/T4_moving_hotspot_adaptation_events.csv") ? "yes" : "no");
        return ok;
    }
}

static int test_t5(int verbose)
{
    SimConfig c; char prefix[128];
    sim_default_config(&c);
    c.width = 3; c.height = 3; c.fifo_depth = 1; c.cycles = 220;
    c.pattern = TRAFFIC_HOTSPOT; c.vth = 1; c.injection_per_mille = 900;
    c.hotspot_x = 2; c.hotspot_y = 2; c.seed = 55;
    if (!run_scenario("T5_fifo_full_backpressure", &c, verbose, &s, prefix, sizeof(prefix))) return 0;
    {
        int ok = (s.metrics.full_blocked_transfers > 0 || s.metrics.dropped > 0 ||
                  s.metrics.collision_blocked_requests > 0) && conservation_ok(&s);
        printf("[%s] T5_fifo_full_backpressure: full_blocks=%llu source_drops=%llu collision_holds=%llu\n",
               ok ? "PASS" : "FAIL", (unsigned long long)s.metrics.full_blocked_transfers,
               (unsigned long long)s.metrics.dropped,
               (unsigned long long)s.metrics.collision_blocked_requests);
        return ok;
    }
}

static int test_t6(int verbose)
{
    SimConfig c; char prefix[128];
    sim_default_config(&c);
    c.width = 3; c.height = 3; c.fifo_depth = 1; c.cycles = 180;
    c.pattern = TRAFFIC_BURSTY; c.vth = 1; c.injection_per_mille = 950;
    c.hotspot_x = 2; c.hotspot_y = 2; c.burst_period = 10; c.burst_on_cycles = 8; c.seed = 66;
    if (!run_scenario("T6_blocked_transfer_no_deposit", &c, verbose, &s, prefix, sizeof(prefix))) return 0;
    {
        int blocked = s.metrics.full_blocked_transfers > 0 || s.metrics.collision_blocked_requests > 0;
        int ok = blocked && s.metrics.pheromone_updates == s.metrics.transfers && conservation_ok(&s);
        printf("[%s] T6_blocked_transfer_no_deposit: blocked=%llu deposits=%llu successful link transfers=%llu\n",
               ok ? "PASS" : "FAIL",
               (unsigned long long)(s.metrics.full_blocked_transfers + s.metrics.collision_blocked_requests),
               (unsigned long long)s.metrics.pheromone_updates,
               (unsigned long long)s.metrics.transfers);
        return ok;
    }
}

static int test_t7(int verbose)
{
    SimConfig c; char prefix[128]; double min_tau, max_tau;
    sim_default_config(&c);
    c.width = 4; c.height = 4; c.fifo_depth = 6; c.cycles = 120;
    c.pattern = TRAFFIC_UNIFORM; c.vth = 1; c.injection_per_mille = 170;
    c.evaporation_period = 2; c.pheromone_decay_fraction = 0.5; c.seed = 77;
    if (!run_scenario("T7_pheromone_learning_and_evaporation", &c, verbose, &s, prefix, sizeof(prefix))) return 0;
    pheromone_min_max(&s.mesh.pheromone, s.mesh.width, s.mesh.height, &min_tau, &max_tau);
    {
        int ok = s.metrics.pheromone_updates > 0 && min_tau < c.initial_pheromone && max_tau <= c.pheromone_max + 1e-9 &&
                 conservation_ok(&s);
        printf("[%s] T7_pheromone_learning_and_evaporation: updates=%llu tau_min=%.4f tau_max=%.4f\n",
               ok ? "PASS" : "FAIL", (unsigned long long)s.metrics.pheromone_updates, min_tau, max_tau);
        return ok;
    }
}

static int test_t8(int verbose)
{
    SimConfig c; char prefix[128];
    sim_default_config(&c);
    c.width = 4; c.height = 4; c.fifo_depth = 5; c.cycles = 180;
    c.pattern = TRAFFIC_UNIFORM; c.vth = 1; c.injection_per_mille = 220; c.seed = 88;
    if (!run_scenario("T8_boundary_and_legal_progress", &c, verbose, &s, prefix, sizeof(prefix))) return 0;
    {
        int ok = s.metrics.generated > 0 && s.metrics.illegal_route_decisions == 0 && conservation_ok(&s);
        printf("[%s] T8_boundary_and_legal_progress: illegal moves=%llu\n",
               ok ? "PASS" : "FAIL", (unsigned long long)s.metrics.illegal_route_decisions);
        return ok;
    }
}

static int test_t9(int verbose)
{
    SimConfig c; char prefix[128];
    sim_default_config(&c);
    c.width = 4; c.height = 4; c.fifo_depth = 4; c.cycles = 240;
    c.pattern = TRAFFIC_BURSTY; c.vth = 1; c.injection_per_mille = 500;
    c.burst_period = 16; c.burst_on_cycles = 8; c.hotspot_x = 3; c.hotspot_y = 3; c.seed = 99;
    if (!run_scenario("T9_conservation_and_no_duplicates", &c, verbose, &s, prefix, sizeof(prefix))) return 0;
    {
        int ok = conservation_ok(&s) && s.metrics.duplicate_deliveries == 0 &&
                 s.metrics.illegal_route_decisions == 0;
        printf("[%s] T9_conservation_and_no_duplicates: generated=%llu delivered=%llu waiting=%zu dropped=%llu duplicate_deliveries=%llu\n",
               ok ? "PASS" : "FAIL", (unsigned long long)s.metrics.generated,
               (unsigned long long)s.metrics.delivered, occupancy(&s),
               (unsigned long long)s.metrics.dropped,
               (unsigned long long)s.metrics.duplicate_deliveries);
        return ok;
    }
}

static int test_t10(int verbose)
{
    SimConfig c; char prefix[128], path[256]; int rows_ok, vcd_ok;
    sim_default_config(&c);
    c.width = 3; c.height = 3; c.fifo_depth = 4; c.cycles = 50;
    c.pattern = TRAFFIC_UNIFORM; c.vth = 1; c.injection_per_mille = 200; c.seed = 101;
    /* Change alpha, beta and VTH during this same run; also switch the traffic pattern at cycle 30. */
    c.schedule_count = 2;
    c.schedule[0].cycle = 10; c.schedule[0].has_alpha = 1; c.schedule[0].has_beta = 1; c.schedule[0].has_vth = 1;
    c.schedule[0].alpha = 0.4; c.schedule[0].beta = 1.6; c.schedule[0].vth = 2;
    c.schedule[1].cycle = 30; c.schedule[1].has_alpha = 1; c.schedule[1].has_beta = 1; c.schedule[1].has_vth = 1;
    c.schedule[1].has_pattern = 1; c.schedule[1].alpha = 1.5; c.schedule[1].beta = 0.5;
    c.schedule[1].vth = 1; c.schedule[1].pattern = TRAFFIC_HOTSPOT;
    if (!run_scenario("T10_metrics_vcd_consistency", &c, verbose, &s, prefix, sizeof(prefix))) return 0;
    (void)snprintf(path, sizeof(path), "%s_metrics.csv", prefix);
    rows_ok = csv_data_rows(path) == c.cycles &&
              file_contains(path, "10,uniform,0.4000,1.6000,2,") &&
              file_contains(path, "30,hotspot,1.5000,0.5000,1,") &&
              event_csv_matches_metrics(prefix, c.cycles);
    (void)snprintf(path, sizeof(path), "%s.vcd", prefix);
    vcd_ok = file_contains(path, " trace_neuron_fire ") &&
             file_contains(path, " trace_transfer_valid ") && file_contains(path, " clk ") &&
             file_contains(path, " alpha_x1000 ") && file_contains(path, " beta_x1000 ") && file_contains(path, " vth ") &&
             vcd_signal_has_value(path, "alpha_x1000", 400) &&
             vcd_signal_has_value(path, "alpha_x1000", 1500) &&
             vcd_signal_has_value(path, "beta_x1000", 1600) &&
             vcd_signal_has_value(path, "beta_x1000", 500) &&
             vcd_signal_has_value(path, "vth", 2);
    {
        int ok = rows_ok && vcd_ok && conservation_ok(&s);
        printf("[%s] T10_metrics_vcd_consistency: CSV rows=%llu expected=%u, event/counter reconciliation=%s, parameter values in VCD=%s\n",
               ok ? "PASS" : "FAIL", (unsigned long long)csv_data_rows("results/T10_metrics_vcd_consistency_metrics.csv"),
               c.cycles, rows_ok ? "PASS" : "FAIL", vcd_ok ? "PASS" : "FAIL");
        return ok;
    }
}

void print_test_list(void)
{
    puts("System-level clock-driven test cases:");
    puts("  T1_single_spike_delivery");
    puts("  T2_uniform_traffic");
    puts("  T3_hotspot_burst_congestion");
    puts("  T4_moving_hotspot_adaptation");
    puts("  T5_fifo_full_backpressure");
    puts("  T6_blocked_transfer_no_deposit");
    puts("  T7_pheromone_learning_and_evaporation");
    puts("  T8_boundary_and_legal_progress");
    puts("  T9_conservation_and_no_duplicates");
    puts("  T10_metrics_vcd_consistency");
}

int run_named_test(const char *test_name, int verbose)
{
    if (!test_name) return 0;
    if (strcmp(test_name, "T1") == 0 || strcmp(test_name, "T1_single_spike_delivery") == 0) return test_t1(verbose);
    if (strcmp(test_name, "T2") == 0 || strcmp(test_name, "T2_uniform_traffic") == 0) return test_t2(verbose);
    if (strcmp(test_name, "T3") == 0 || strcmp(test_name, "T3_hotspot_burst_congestion") == 0) return test_t3(verbose);
    if (strcmp(test_name, "T4") == 0 || strcmp(test_name, "T4_moving_hotspot_adaptation") == 0) return test_t4(verbose);
    if (strcmp(test_name, "T5") == 0 || strcmp(test_name, "T5_fifo_full_backpressure") == 0) return test_t5(verbose);
    if (strcmp(test_name, "T6") == 0 || strcmp(test_name, "T6_blocked_transfer_no_deposit") == 0) return test_t6(verbose);
    if (strcmp(test_name, "T7") == 0 || strcmp(test_name, "T7_pheromone_learning_and_evaporation") == 0) return test_t7(verbose);
    if (strcmp(test_name, "T8") == 0 || strcmp(test_name, "T8_boundary_and_legal_progress") == 0) return test_t8(verbose);
    if (strcmp(test_name, "T9") == 0 || strcmp(test_name, "T9_conservation_and_no_duplicates") == 0) return test_t9(verbose);
    if (strcmp(test_name, "T10") == 0 || strcmp(test_name, "T10_metrics_vcd_consistency") == 0) return test_t10(verbose);
    fprintf(stderr, "Unknown test: %s\n", test_name);
    print_test_list();
    return 0;
}

int run_all_system_tests(void)
{
    const char *tests[] = {"T1", "T2", "T3", "T4", "T5", "T6", "T7", "T8", "T9", "T10"};
    size_t i;
    int pass = 0, fail = 0;
    puts("\n===============================================\n ACO NoC SYSTEM-LEVEL TESTBENCH: T1-T10\n===============================================");
    for (i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        int ok = run_named_test(tests[i], 0);
        if (ok) pass++; else fail++;
    }
    printf("\nSYSTEM TEST SUMMARY: %d passed, %d failed\n", pass, fail);
    return fail == 0;
}
