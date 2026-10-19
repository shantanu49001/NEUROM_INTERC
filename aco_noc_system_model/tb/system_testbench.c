#include "scenarios.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Mesh state can exceed the default Windows stack size; shared storage is safe because runs are sequential. */
static Simulation sim;

static int read_int_prompt(const char *label, int fallback)
{
    char line[128], *end = NULL;
    long v;
    printf("%s [%d]: ", label, fallback);
    if (!fgets(line, sizeof(line), stdin) || line[0] == '\n') return fallback;
    errno = 0; v = strtol(line, &end, 10);
    if (errno || end == line) return fallback;
    return (int)v;
}

static double read_double_prompt(const char *label, double fallback)
{
    char line[128], *end = NULL;
    double v;
    printf("%s [%.3f]: ", label, fallback);
    if (!fgets(line, sizeof(line), stdin) || line[0] == '\n') return fallback;
    errno = 0; v = strtod(line, &end);
    if (errno || end == line) return fallback;
    return v;
}

static TrafficPattern read_pattern_prompt(TrafficPattern fallback)
{
    int choice;
    puts("Traffic patterns: 1=single, 2=uniform, 3=hotspot, 4=bursty, 5=moving_hotspot");
    choice = read_int_prompt("Select traffic pattern", (int)fallback + 1);
    switch (choice) {
        case 1: return TRAFFIC_SINGLE;
        case 2: return TRAFFIC_UNIFORM;
        case 3: return TRAFFIC_HOTSPOT;
        case 4: return TRAFFIC_BURSTY;
        case 5: return TRAFFIC_MOVING_HOTSPOT;
        default: return fallback;
    }
}

static int run_interactive(void)
{
    SimConfig cfg;
    char prefix[128], error[256];
    int demo;
    sim_default_config(&cfg);
    puts("\nACO Neuromorphic Mesh NoC — custom system run");
    cfg.pattern = read_pattern_prompt(cfg.pattern);
    cfg.width = read_int_prompt("Mesh width (1..16)", cfg.width);
    cfg.height = read_int_prompt("Mesh height (1..16)", cfg.height);
    if (cfg.pattern == TRAFFIC_SINGLE) {
        if (cfg.single_dst_x >= cfg.width) cfg.single_dst_x = cfg.width - 1;
        if (cfg.single_dst_y >= cfg.height) cfg.single_dst_y = cfg.height - 1;
        cfg.single_dst_x = read_int_prompt("Single-spike destination X", cfg.single_dst_x);
        cfg.single_dst_y = read_int_prompt("Single-spike destination Y", cfg.single_dst_y);
    }
    cfg.fifo_depth = (size_t)read_int_prompt("FIFO depth (1..64)", (int)cfg.fifo_depth);
    cfg.cycles = (uint32_t)read_int_prompt("Number of simulated cycles", (int)cfg.cycles);
    cfg.alpha = read_double_prompt("ACO alpha", cfg.alpha);
    cfg.beta = read_double_prompt("ACO beta", cfg.beta);
    cfg.vth = (uint32_t)read_int_prompt("Neuron firing threshold VTH", (int)cfg.vth);
    cfg.injection_per_mille = (uint32_t)read_int_prompt("Traffic hit probability (0..1000 per mille)", (int)cfg.injection_per_mille);
    cfg.seed = (uint32_t)read_int_prompt("Random seed", (int)cfg.seed);
    cfg.hotspot_x = read_int_prompt("Hotspot X coordinate", cfg.hotspot_x);
    cfg.hotspot_y = read_int_prompt("Hotspot Y coordinate", cfg.hotspot_y);
    cfg.evaporation_period = (uint32_t)read_int_prompt("Pheromone evaporation period", (int)cfg.evaporation_period);
    cfg.trace_x = read_int_prompt("VCD trace router X", cfg.trace_x);
    cfg.trace_y = read_int_prompt("VCD trace router Y", cfg.trace_y);
    demo = read_int_prompt("Use demo alpha/beta/VTH updates at 1/3 and 2/3 of this run? 1=yes, 0=no", 1);
    if (demo) {
        cfg.schedule_count = 2;
        cfg.schedule[0].cycle = cfg.cycles / 3U;
        cfg.schedule[0].has_alpha = cfg.schedule[0].has_beta = cfg.schedule[0].has_vth = 1;
        cfg.schedule[0].alpha = 0.5; cfg.schedule[0].beta = 1.5; cfg.schedule[0].vth = 2;
        cfg.schedule[1].cycle = (cfg.cycles * 2U) / 3U;
        cfg.schedule[1].has_alpha = cfg.schedule[1].has_beta = cfg.schedule[1].has_vth = 1;
        cfg.schedule[1].alpha = 1.5; cfg.schedule[1].beta = 0.5; cfg.schedule[1].vth = 3;
    }
    if (!sim_validate_config(&cfg, error, sizeof(error))) {
        fprintf(stderr, "Invalid configuration: %s\n", error); return 0;
    }
    (void)snprintf(prefix, sizeof(prefix), "results/interactive_run");
    if (!sim_init(&sim, &cfg, prefix)) return 0;
    if (!sim_run(&sim)) fprintf(stderr, "Simulation stopped due to a system invariant failure.\n");
    sim_close(&sim);
    return !sim.invariant_failed;
}

static void usage(const char *exe)
{
    printf("Usage:\n");
    printf("  %s --test all\n", exe);
    printf("  %s --test T3\n", exe);
    printf("  %s --list-tests\n", exe);
    printf("  %s --interactive\n", exe);
    printf("  %s --run --pattern hotspot --mesh 4 4 --depth 4 --cycles 300 --alpha 1 --beta 1 --vth 2\n", exe);
    puts("Custom-run options:");
    puts("  --pattern single|uniform|hotspot|bursty|moving_hotspot");
    puts("  --mesh WIDTH HEIGHT    --depth N     --cycles N");
    puts("  --alpha X              --beta X      --vth N");
    puts("  --injection 0..1000    --seed N      --hotspot X Y");
    puts("  --destination X Y      single-pattern destination coordinates");
    puts("  --evap-period N        --decay 0..1   --deposit X");
    puts("  --trace X Y            --prefix results/name");
    puts("  --schedule examples/parameter_schedule.csv");
    puts("  --demo-schedule        vary alpha, beta and VTH during this run");
    puts("No arbitration and no crowding term are implemented. Contested outputs hold every requester.");
}

int main(int argc, char **argv)
{
    SimConfig cfg;
    char prefix[128] = "results/custom_run";
    char schedule_path[256] = "";
    char error[256];
    const char *test_name = NULL;
    int run_custom = 0, interactive = 0, demo_schedule = 0, verbose = 1, destination_set = 0;
    int i;
    sim_default_config(&cfg);
    if (argc == 1) return run_interactive() ? 0 : 1;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) { usage(argv[0]); return 0; }
        else if (strcmp(argv[i], "--list-tests") == 0) { print_test_list(); return 0; }
        else if (strcmp(argv[i], "--test") == 0 && i + 1 < argc) test_name = argv[++i];
        else if (strcmp(argv[i], "--interactive") == 0) interactive = 1;
        else if (strcmp(argv[i], "--run") == 0) run_custom = 1;
        else if (strcmp(argv[i], "--quiet") == 0) { cfg.quiet = 1; verbose = 0; }
        else if (strcmp(argv[i], "--demo-schedule") == 0) demo_schedule = 1;
        else if (strcmp(argv[i], "--pattern") == 0 && i + 1 < argc) {
            if (!traffic_from_name(argv[++i], &cfg.pattern)) { fprintf(stderr, "Unknown traffic pattern\n"); return 2; }
        }
        else if (strcmp(argv[i], "--mesh") == 0 && i + 2 < argc) { cfg.width = atoi(argv[++i]); cfg.height = atoi(argv[++i]); }
        else if (strcmp(argv[i], "--depth") == 0 && i + 1 < argc) cfg.fifo_depth = (size_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--cycles") == 0 && i + 1 < argc) cfg.cycles = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "--alpha") == 0 && i + 1 < argc) cfg.alpha = strtod(argv[++i], NULL);
        else if (strcmp(argv[i], "--beta") == 0 && i + 1 < argc) cfg.beta = strtod(argv[++i], NULL);
        else if (strcmp(argv[i], "--vth") == 0 && i + 1 < argc) cfg.vth = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "--injection") == 0 && i + 1 < argc) cfg.injection_per_mille = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) cfg.seed = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "--hotspot") == 0 && i + 2 < argc) { cfg.hotspot_x = atoi(argv[++i]); cfg.hotspot_y = atoi(argv[++i]); }
        else if (strcmp(argv[i], "--destination") == 0 && i + 2 < argc) { cfg.single_dst_x = atoi(argv[++i]); cfg.single_dst_y = atoi(argv[++i]); destination_set = 1; }
        else if (strcmp(argv[i], "--evap-period") == 0 && i + 1 < argc) cfg.evaporation_period = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "--decay") == 0 && i + 1 < argc) cfg.pheromone_decay_fraction = strtod(argv[++i], NULL);
        else if (strcmp(argv[i], "--deposit") == 0 && i + 1 < argc) cfg.pheromone_deposit = strtod(argv[++i], NULL);
        else if (strcmp(argv[i], "--trace") == 0 && i + 2 < argc) { cfg.trace_x = atoi(argv[++i]); cfg.trace_y = atoi(argv[++i]); }
        else if (strcmp(argv[i], "--prefix") == 0 && i + 1 < argc) (void)snprintf(prefix, sizeof(prefix), "%s", argv[++i]);
        else if (strcmp(argv[i], "--schedule") == 0 && i + 1 < argc) (void)snprintf(schedule_path, sizeof(schedule_path), "%s", argv[++i]);
        else { fprintf(stderr, "Unknown or incomplete argument: %s\n", argv[i]); usage(argv[0]); return 2; }
    }
    if (interactive) return run_interactive() ? 0 : 1;
    if (test_name) {
        if (strcmp(test_name, "all") == 0) return run_all_system_tests() ? 0 : 1;
        return run_named_test(test_name, verbose) ? 0 : 1;
    }
    if (!run_custom) { usage(argv[0]); return 0; }
    if (schedule_path[0]) {
        if (!sim_load_schedule_csv(&cfg, schedule_path, error, sizeof(error))) {
            fprintf(stderr, "Schedule load failed: %s\n", error[0] ? error : "invalid schedule CSV"); return 2;
        }
    }
    if (cfg.pattern == TRAFFIC_SINGLE && !destination_set) {
        if (cfg.single_dst_x >= cfg.width) cfg.single_dst_x = cfg.width - 1;
        if (cfg.single_dst_y >= cfg.height) cfg.single_dst_y = cfg.height - 1;
    }
    if (demo_schedule) {
        cfg.schedule_count = 2;
        cfg.schedule[0].cycle = cfg.cycles / 3U;
        cfg.schedule[0].has_alpha = cfg.schedule[0].has_beta = cfg.schedule[0].has_vth = 1;
        cfg.schedule[0].alpha = 0.5; cfg.schedule[0].beta = 1.5; cfg.schedule[0].vth = 2;
        cfg.schedule[1].cycle = (cfg.cycles * 2U) / 3U;
        cfg.schedule[1].has_alpha = cfg.schedule[1].has_beta = cfg.schedule[1].has_vth = 1;
        cfg.schedule[1].alpha = 1.5; cfg.schedule[1].beta = 0.5; cfg.schedule[1].vth = 3;
    }
    if (!sim_validate_config(&cfg, error, sizeof(error))) { fprintf(stderr, "Invalid configuration: %s\n", error); return 2; }
    if (!sim_init(&sim, &cfg, prefix)) return 2;
    if (!sim_run(&sim)) fprintf(stderr, "Simulation ended early because a system invariant failed.\n");
    sim_close(&sim);
    return sim.invariant_failed ? 1 : 0;
}
