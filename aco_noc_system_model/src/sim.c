
#include "sim.h"
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint32_t parse_u32(const char *s, uint32_t fallback)
{
    char *end = NULL;
    unsigned long value;
    if (!s || !*s)
        return fallback;
    errno = 0;
    value = strtoul(s, &end, 10);
    if (errno || end == s || *end != '\0' || value > UINT32_MAX)
        return fallback;
    return (uint32_t)value;
}

uint32_t sim_random(Simulation *s)
{
    /* xorshift32: deterministic, compact PRNG so a seed reproduces a run. */
    uint32_t x = s->rng_state;
    if (x == 0U)
        x = 0xA341316CU;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng_state = x;
    return x;
}

void sim_default_config(SimConfig *cfg)
{
    if (!cfg)
        return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->width = 4;
    cfg->height = 4;
    cfg->fifo_depth = 4;
    cfg->cycles = 500;
    cfg->vth = 2;
    cfg->injection_per_mille = 120;
    cfg->seed = 1;
    cfg->alpha = 1.0;
    cfg->beta = 1.0;
    cfg->initial_pheromone = 0.2;
    cfg->pheromone_deposit = 0.08;
    cfg->pheromone_max = 1.0;
    cfg->pheromone_decay_fraction = 0.15;
    cfg->evaporation_period = 20;
    cfg->pattern = TRAFFIC_UNIFORM;
    cfg->hotspot_x = 2;
    cfg->hotspot_y = 2;
    cfg->moving_period = 40;
    cfg->burst_period = 40;
    cfg->burst_on_cycles = 10;
    cfg->single_dst_x = 3;
    cfg->single_dst_y = 3;
    cfg->trace_x = 0;
    cfg->trace_y = 0;
}

int sim_validate_config(const SimConfig *cfg, char *error, size_t error_size)
{
#define INVALID(msg)                                      \
    do                                                    \
    {                                                     \
        if (error && error_size)                          \
            (void)snprintf(error, error_size, "%s", msg); \
        return 0;                                         \
    } while (0)
    if (!cfg)
        INVALID("configuration pointer is null");
    if (cfg->width < 1 || cfg->width > MAX_MESH_DIM || cfg->height < 1 || cfg->height > MAX_MESH_DIM)
        INVALID("mesh width and height must each be in 1..16");
    if (cfg->fifo_depth < 1 || cfg->fifo_depth > MAX_FIFO_DEPTH)
        INVALID("FIFO depth must be in 1..64");
    if (cfg->cycles == 0)
        INVALID("cycle count must be greater than zero");
    if (cfg->vth == 0 || cfg->vth > UINT16_MAX)
        INVALID("VTH must be in 1..65535");
    if (cfg->injection_per_mille > 1000)
        INVALID("injection rate must be in 0..1000 per mille");
    if (cfg->alpha < 0.0 || cfg->beta < 0.0 || cfg->alpha > 1000.0 || cfg->beta > 1000.0)
        INVALID("alpha and beta must be in 0..1000");
    if (cfg->initial_pheromone < 0.0 || cfg->initial_pheromone > 1.0 ||
        cfg->pheromone_max <= 0.0 || cfg->pheromone_max > 1.0 ||
        cfg->pheromone_deposit < 0.0 || cfg->pheromone_deposit > cfg->pheromone_max)
        INVALID("invalid normalized pheromone initial/deposit/max values (tau max must be <= 1)");
    if (cfg->pheromone_decay_fraction < 0.0 || cfg->pheromone_decay_fraction > 1.0)
        INVALID("pheromone decay fraction must be in 0..1");
    if (cfg->evaporation_period == 0)
        INVALID("evaporation period must be at least one cycle");
    if ((cfg->pattern == TRAFFIC_HOTSPOT || cfg->pattern == TRAFFIC_BURSTY || cfg->pattern == TRAFFIC_MOVING_HOTSPOT) &&
        (cfg->hotspot_x < 0 || cfg->hotspot_x >= cfg->width || cfg->hotspot_y < 0 || cfg->hotspot_y >= cfg->height))
        INVALID("hotspot coordinates must be inside the mesh");
    if (cfg->pattern == TRAFFIC_SINGLE &&
        (cfg->single_dst_x < 0 || cfg->single_dst_x >= cfg->width ||
         cfg->single_dst_y < 0 || cfg->single_dst_y >= cfg->height))
        INVALID("single-spike destination must be inside the mesh");
    if (cfg->moving_period == 0 || cfg->burst_period == 0 || cfg->burst_on_cycles > cfg->burst_period)
        INVALID("moving period must be positive and burst on-cycles must not exceed burst period");
    if (cfg->trace_x < 0 || cfg->trace_x >= cfg->width || cfg->trace_y < 0 || cfg->trace_y >= cfg->height)
        INVALID("trace coordinates must be inside the mesh");
    if (cfg->schedule_count > MAX_TRAFFIC_SCHEDULE)
        INVALID("too many parameter schedule events");
    {
        size_t i;
        uint32_t previous_cycle = 0;
        int have_previous = 0;
        TrafficPattern active_pattern = cfg->pattern;
        int active_hotspot_x = cfg->hotspot_x, active_hotspot_y = cfg->hotspot_y;
        for (i = 0; i < cfg->schedule_count; ++i)
        {
            const ScheduleEvent *e = &cfg->schedule[i];
            if (e->cycle >= cfg->cycles || (have_previous && e->cycle <= previous_cycle))
                INVALID("scheduled cycles must be strictly increasing and within the run");
            if (e->has_alpha && (e->alpha < 0.0 || e->alpha > 1000.0))
                INVALID("scheduled alpha must be in 0..1000");
            if (e->has_beta && (e->beta < 0.0 || e->beta > 1000.0))
                INVALID("scheduled beta must be in 0..1000");
            if (e->has_vth && (e->vth == 0 || e->vth > UINT16_MAX))
                INVALID("scheduled VTH must be in 1..65535");
            if (e->has_pattern)
                active_pattern = e->pattern;
            if (e->has_hotspot_x)
                active_hotspot_x = e->hotspot_x;
            if (e->has_hotspot_y)
                active_hotspot_y = e->hotspot_y;
            if ((active_pattern == TRAFFIC_HOTSPOT || active_pattern == TRAFFIC_BURSTY || active_pattern == TRAFFIC_MOVING_HOTSPOT) &&
                (active_hotspot_x < 0 || active_hotspot_x >= cfg->width || active_hotspot_y < 0 || active_hotspot_y >= cfg->height))
                INVALID("scheduled hotspot must stay inside the mesh when hotspot traffic is active");
            previous_cycle = e->cycle;
            have_previous = 1;
        }
    }
    if (error && error_size)
        error[0] = '\0';
    return 1;
#undef INVALID
}

void sim_print_config(const SimConfig *cfg, const char *label)
{
    if (!cfg)
        return;
    printf("\n=== %s ===\n", label ? label : "ACO NoC simulation configuration");
    printf("mesh=%dx%d, FIFO depth=%zu, cycles=%u\n", cfg->width, cfg->height, cfg->fifo_depth, cfg->cycles);
    printf("traffic=%s, hit probability=%u/1000, VTH=%u, seed=%u\n",
           traffic_name(cfg->pattern), cfg->injection_per_mille, cfg->vth, cfg->seed);
    printf("ACO: alpha=%.3f, beta=%.3f; pheromone initial=%.3f, deposit=%.3f, max=%.3f\n",
           cfg->alpha, cfg->beta, cfg->initial_pheromone,
           cfg->pheromone_deposit, cfg->pheromone_max);
    printf("evaporation: every %u cycles, decay fraction=%.3f\n",
           cfg->evaporation_period, cfg->pheromone_decay_fraction);
    printf("hotspot=(%d,%d), moving period=%u, burst=%u/%u cycles, VCD trace router=(%d,%d)\n",
           cfg->hotspot_x, cfg->hotspot_y, cfg->moving_period,
           cfg->burst_on_cycles, cfg->burst_period, cfg->trace_x, cfg->trace_y);
    printf("arbitration=REMOVED (all conflicts hold); crowding factor=REMOVED\n");
    printf("clock model=global evaluate -> edge commit; schedule events=%zu\n", cfg->schedule_count);
}

static void path_join(char *out, size_t cap, const char *prefix, const char *suffix)
{
    (void)snprintf(out, cap, "%s%s", prefix, suffix);
}

static void csv_headers(Simulation *s)
{
    fprintf(s->metrics_fp,
            "cycle,traffic_pattern,alpha,beta,vth,injection_per_mille,hotspot_x,hotspot_y,"
            "traffic_hits,neuron_fires,generated_total,injected_total,delivered_total,waiting_total,dropped_total,"
            "link_transfers_this_cycle,link_transfers_total,link_utilization_this_cycle,blocked_this_cycle,blocked_total,full_blocked_this_cycle,"
            "collision_events_this_cycle,collision_requests_this_cycle,collision_blocked_cycles_total,"
            "avg_latency_cycles,max_latency_cycles,avg_queue_wait_cycles,max_queue_wait_cycles,"
            "avg_fifo_occupancy,max_fifo_occupancy,congested_queues,congestion_episodes,"
            "pheromone_min,pheromone_max,pheromone_updates_total\n");
    fprintf(s->events_fp,
            "cycle,event_type,router_x,router_y,input_port,spike_id,src_x,src_y,dst_x,dst_y,"
            "output_port,status,score,selected_tau,free_space,hop_count,generation_cycle\n");
}

int sim_init(Simulation *s, const SimConfig *cfg, const char *output_prefix)
{
    char error[256], path[MAX_PATH_LEN + 40];
    if (!s || !cfg || !output_prefix)
        return 0;
    if (!sim_validate_config(cfg, error, sizeof(error)))
    {
        fprintf(stderr, "Configuration error: %s\n", error);
        return 0;
    }
    memset(s, 0, sizeof(*s));
    s->cfg = *cfg;
    s->rng_state = cfg->seed ? cfg->seed : 1U;
    s->next_spike_id = 1U;
    (void)snprintf(s->output_prefix, sizeof(s->output_prefix), "%s", output_prefix);
    if (!mesh_init(&s->mesh, cfg->width, cfg->height, cfg->fifo_depth, cfg->initial_pheromone))
    {
        fprintf(stderr, "Could not initialize mesh\n");
        return 0;
    }

    path_join(path, sizeof(path), output_prefix, "_metrics.csv");
    s->metrics_fp = fopen(path, "w");
    if (!s->metrics_fp)
    {
        perror(path);
        sim_close(s);
        return 0;
    }
    path_join(path, sizeof(path), output_prefix, "_events.csv");
    s->events_fp = fopen(path, "w");
    if (!s->events_fp)
    {
        perror(path);
        sim_close(s);
        return 0;
    }
    path_join(path, sizeof(path), output_prefix, "_summary.txt");
    s->summary_fp = fopen(path, "w");
    if (!s->summary_fp)
    {
        perror(path);
        sim_close(s);
        return 0;
    }
    path_join(path, sizeof(path), output_prefix, ".vcd");
    if (!vcd_open(&s->vcd, path, &s->mesh, cfg->trace_x, cfg->trace_y))
    {
        perror(path);
        sim_close(s);
        return 0;
    }
    s->outputs_open = 1;
    csv_headers(s);
    sim_print_config(cfg, "Simulation configuration before run");
    printf("Outputs: %s_metrics.csv, %s_events.csv, %s_summary.txt, %s.vcd\n",
           output_prefix, output_prefix, output_prefix, output_prefix);
    return 1;
}

static void apply_scheduled_updates(Simulation *s)
{
    size_t i;
    for (i = 0; i < s->cfg.schedule_count; ++i)
    {
        ScheduleEvent *e = &s->cfg.schedule[i];
        if (e->cycle != s->cycle)
            continue;
        printf("[PARAM_UPDATE cycle=%u]", s->cycle);
        if (e->has_alpha)
        {
            s->cfg.alpha = e->alpha;
            printf(" alpha=%.3f", s->cfg.alpha);
        }
        if (e->has_beta)
        {
            s->cfg.beta = e->beta;
            printf(" beta=%.3f", s->cfg.beta);
        }
        if (e->has_vth)
        {
            s->cfg.vth = e->vth;
            printf(" vth=%u", s->cfg.vth);
        }
        if (e->has_pattern)
        {
            s->cfg.pattern = e->pattern;
            printf(" pattern=%s", traffic_name(s->cfg.pattern));
        }
        if (e->has_hotspot_x)
        {
            s->cfg.hotspot_x = e->hotspot_x;
            printf(" hotspot_x=%d", s->cfg.hotspot_x);
        }
        if (e->has_hotspot_y)
        {
            s->cfg.hotspot_y = e->hotspot_y;
            printf(" hotspot_y=%d", s->cfg.hotspot_y);
        }
        putchar('\n');
    }
}

static int traffic_hit_for_source(Simulation *s, int x, int y)
{
    uint32_t r;
    if (s->cfg.pattern == TRAFFIC_SINGLE)
        return s->cycle == 0U && x == 0 && y == 0;
    if (s->cfg.pattern == TRAFFIC_BURSTY && (s->cycle % s->cfg.burst_period) >= s->cfg.burst_on_cycles)
        return 0;
    r = sim_random(s) % 1000U;
    return r < s->cfg.injection_per_mille;
}

static void active_hotspot(const Simulation *s, int *hot_x, int *hot_y)
{
    int x = s->cfg.hotspot_x, y = s->cfg.hotspot_y;
    if (s->cfg.pattern != TRAFFIC_HOTSPOT && s->cfg.pattern != TRAFFIC_BURSTY &&
        s->cfg.pattern != TRAFFIC_MOVING_HOTSPOT)
    {
        if (x < 0 || x >= s->cfg.width)
            x = 0;
        if (y < 0 || y >= s->cfg.height)
            y = 0;
    }
    if (s->cfg.pattern == TRAFFIC_MOVING_HOTSPOT)
    {
        uint32_t cells = (uint32_t)(s->cfg.width * s->cfg.height);
        uint32_t start = (uint32_t)(s->cfg.hotspot_y * s->cfg.width + s->cfg.hotspot_x);
        uint32_t position = (start + (s->cycle / s->cfg.moving_period)) % cells;
        x = (int)(position % (uint32_t)s->cfg.width);
        y = (int)(position / (uint32_t)s->cfg.width);
    }
    if (hot_x)
        *hot_x = x;
    if (hot_y)
        *hot_y = y;
}

static void choose_destination(Simulation *s, int sx, int sy, int *dx, int *dy)
{
    if (s->cfg.pattern == TRAFFIC_SINGLE)
    {
        *dx = s->cfg.single_dst_x;
        *dy = s->cfg.single_dst_y;
    }
    else if (s->cfg.pattern == TRAFFIC_HOTSPOT || s->cfg.pattern == TRAFFIC_BURSTY)
    {
        *dx = s->cfg.hotspot_x;
        *dy = s->cfg.hotspot_y;
    }
    else if (s->cfg.pattern == TRAFFIC_MOVING_HOTSPOT)
    {
        active_hotspot(s, dx, dy);
    }
    else
    {
        uint32_t cells = (uint32_t)(s->cfg.width * s->cfg.height);
        uint32_t target = sim_random(s) % cells;
        uint32_t source = (uint32_t)(sy * s->cfg.width + sx);
        if (cells > 1U && target == source)
            target = (target + 1U) % cells;
        *dx = (int)(target % (uint32_t)s->cfg.width);
        *dy = (int)(target / (uint32_t)s->cfg.width);
    }
}

static void generate_traffic(Simulation *s)
{
    int x, y;
    memset(s->plan.injection, 0, sizeof(s->plan.injection));
    memset(s->plan.traffic_hit, 0, sizeof(s->plan.traffic_hit));
    memset(s->plan.neuron_fire, 0, sizeof(s->plan.neuron_fire));
    for (y = 0; y < s->cfg.height; ++y)
    {
        for (x = 0; x < s->cfg.width; ++x)
        {
            if (traffic_hit_for_source(s, x, y))
            {
                s->plan.traffic_hit[y][x] = 1;
                if (s->hit_accum[y][x] < UINT16_MAX)
                    s->hit_accum[y][x]++;
            }
            if (s->hit_accum[y][x] >= s->cfg.vth)
            {
                int dx, dy;
                InjectionEvent *event = &s->plan.injection[y][x];
                s->hit_accum[y][x] = 0;
                s->plan.neuron_fire[y][x] = 1;
                event->valid = 1;
                choose_destination(s, x, y, &dx, &dy);
                spike_init(&event->spike, s->next_spike_id++, (uint8_t)x, (uint8_t)y,
                           (uint8_t)dx, (uint8_t)dy, s->cycle);
                s->metrics.generated++;
                if (!s->cfg.quiet)
                {
                    printf("[FIRE cycle=%u] spike=%u source=(%d,%d) destination=(%d,%d) VTH=%u pattern=%s\n",
                           s->cycle, event->spike.spike_id, x, y, dx, dy,
                           s->cfg.vth, traffic_name(s->cfg.pattern));
                }
                event->ready = fifo_free_space(&s->mesh.router[y][x].input[PORT_LOCAL]) > 0;
                event->accepted = event->ready;
            }
        }
    }
}

static void write_request_events(Simulation *s)
{
    int x, y, in;
    for (y = 0; y < s->cfg.height; ++y)
    {
        for (x = 0; x < s->cfg.width; ++x)
        {
            for (in = 0; in < INPUT_COUNT; ++in)
            {
                TransferRequest *req = &s->plan.request[y][x][in];
                const char *status;
                if (!req->valid)
                    continue;
                if (req->collision)
                    status = "COLLISION_HELD";
                else if (req->blocked_full)
                    status = "FULL_HELD";
                else if (req->delivered)
                    status = "DELIVERED";
                else if (req->accepted)
                    status = "TRANSFERRED";
                else
                    status = "HELD";
                fprintf(s->events_fp,
                        "%u,REQUEST,%d,%d,%s,%u,%u,%u,%u,%u,%s,%s,%.6f,%.6f,%zu,%u,%u\n",
                        s->cycle, x, y, port_name((Port)req->input_port), req->spike_id,
                        req->spike_snapshot.src_x, req->spike_snapshot.src_y,
                        req->dst_x, req->dst_y, port_name((Port)req->output_port), status,
                        req->route.selected_score, req->route.selected_tau,
                        req->route.selected_free_space, req->spike_snapshot.hop_count,
                        req->spike_snapshot.generation_cycle);
            }
        }
    }
    for (y = 0; y < s->cfg.height; ++y)
    {
        for (x = 0; x < s->cfg.width; ++x)
        {
            InjectionEvent *e = &s->plan.injection[y][x];
            if (!e->valid)
                continue;
            fprintf(s->events_fp,
                    "%u,%s,%d,%d,LOCAL,%u,%u,%u,%u,%u,LOCAL,%s,0,0,%zu,0,%u\n",
                    s->cycle, e->accepted ? "INJECT" : "DROP_AT_SOURCE", x, y,
                    e->spike.spike_id, e->spike.src_x, e->spike.src_y,
                    e->spike.dst_x, e->spike.dst_y,
                    e->accepted ? "ACCEPTED" : "SOURCE_FIFO_FULL",
                    fifo_free_space(&s->mesh.router[y][x].input[PORT_LOCAL]),
                    e->spike.generation_cycle);
        }
    }
    fflush(s->events_fp);
}

static void monitor_invariants(Simulation *s)
{
    int x, y, p;
    char message[256];
    size_t waiting = mesh_total_occupancy(&s->mesh);
    for (y = 0; y < s->cfg.height; ++y)
    {
        for (x = 0; x < s->cfg.width; ++x)
        {
            for (p = 0; p < INPUT_COUNT; ++p)
            {
                const Fifo *q = &s->mesh.router[y][x].input[p];
                if (q->count > q->depth || q->depth == 0)
                {
                    (void)snprintf(message, sizeof(message), "FIFO invariant violated at router (%d,%d) input %s on cycle %u",
                                   x, y, port_name((Port)p), s->cycle);
                    fprintf(stderr, "INVARIANT FAIL: %s\n", message);
                    s->metrics.dropped++; /* account defensively; simulation will stop below */
                    s->invariant_failed = 1;
                    return;
                }
            }
        }
    }
    if (s->metrics.generated != s->metrics.delivered + s->metrics.dropped + waiting)
    {
        fprintf(stderr,
                "INVARIANT FAIL cycle=%u: generated=%llu delivered=%llu dropped=%llu waiting=%zu\n",
                s->cycle, (unsigned long long)s->metrics.generated,
                (unsigned long long)s->metrics.delivered,
                (unsigned long long)s->metrics.dropped, waiting);
        s->invariant_failed = 1;
    }
    if (s->metrics.injected != s->metrics.delivered + waiting)
    {
        fprintf(stderr,
                "INVARIANT FAIL cycle=%u: injected=%llu delivered=%llu waiting=%zu\n",
                s->cycle, (unsigned long long)s->metrics.injected,
                (unsigned long long)s->metrics.delivered, waiting);
        s->invariant_failed = 1;
    }
}

static void check_blocked_head_preservation(Simulation *s)
{
    int x, y, in;
    for (y = 0; y < s->cfg.height; ++y)
    {
        for (x = 0; x < s->cfg.width; ++x)
        {
            for (in = 0; in < INPUT_COUNT; ++in)
            {
                const TransferRequest *req = &s->plan.request[y][x][in];
                Spike head;
                if (!req->valid || (!req->collision && !req->blocked_full))
                    continue;
                if (!fifo_peek(&s->mesh.router[y][x].input[in], &head, NULL) ||
                    head.spike_id != req->spike_id)
                {
                    fprintf(stderr,
                            "INVARIANT FAIL cycle=%u: blocked spike %u was not preserved at router (%d,%d) input %s\n",
                            s->cycle, req->spike_id, x, y, port_name((Port)req->input_port));
                    s->invariant_failed = 1;
                }
            }
        }
    }
}

static uint32_t delivered_hash(uint32_t id)
{
    id ^= id >> 16;
    id *= 0x7feb352dU;
    id ^= id >> 15;
    id *= 0x846ca68bU;
    id ^= id >> 16;
    return id;
}

static int delivered_table_resize(Simulation *s, size_t new_capacity)
{
    uint32_t *old_table = s->delivered_id_table;
    size_t old_capacity = s->delivered_id_capacity;
    size_t i;
    uint32_t *table = (uint32_t *)calloc(new_capacity, sizeof(uint32_t));
    if (!table)
        return 0;
    s->delivered_id_table = table;
    s->delivered_id_capacity = new_capacity;
    s->delivered_id_count = 0;
    for (i = 0; i < old_capacity; ++i)
    {
        uint32_t id = old_table[i];
        size_t slot;
        if (id == 0U)
            continue;
        slot = (size_t)delivered_hash(id) & (new_capacity - 1U);
        while (table[slot] != 0U)
            slot = (slot + 1U) & (new_capacity - 1U);
        table[slot] = id;
        s->delivered_id_count++;
    }
    free(old_table);
    return 1;
}

/* Returns 1 for a new ID, 0 for a duplicate, and -1 on allocation failure. */
static int remember_delivered_id(Simulation *s, uint32_t id)
{
    size_t slot;
    if (id == 0U)
        return 0;
    if (s->delivered_id_capacity == 0U && !delivered_table_resize(s, 1024U))
        return -1;
    if ((s->delivered_id_count + 1U) * 10U >= s->delivered_id_capacity * 7U)
    {
        if (!delivered_table_resize(s, s->delivered_id_capacity * 2U))
            return -1;
    }
    slot = (size_t)delivered_hash(id) & (s->delivered_id_capacity - 1U);
    while (s->delivered_id_table[slot] != 0U)
    {
        if (s->delivered_id_table[slot] == id)
            return 0;
        slot = (slot + 1U) & (s->delivered_id_capacity - 1U);
    }
    s->delivered_id_table[slot] = id;
    s->delivered_id_count++;
    return 1;
}

static int manhattan_distance(int x1, int y1, int x2, int y2)
{
    int dx = x1 - x2, dy = y1 - y2;
    if (dx < 0)
        dx = -dx;
    if (dy < 0)
        dy = -dy;
    return dx + dy;
}

static void check_routes_before_edge(Simulation *s)
{
    int x, y, in;
    for (y = 0; y < s->cfg.height; ++y)
    {
        for (x = 0; x < s->cfg.width; ++x)
        {
            for (in = 0; in < INPUT_COUNT; ++in)
            {
                TransferRequest *req = &s->plan.request[y][x][in];
                Port out;
                Router *neighbor;
                if (!req->valid)
                    continue;
                out = (Port)req->output_port;
                if (out == PORT_LOCAL)
                {
                    if (x != req->dst_x || y != req->dst_y)
                        s->metrics.illegal_route_decisions++;
                    continue;
                }
                if (!port_is_directional(out) || !mesh_connected(&s->mesh, x, y, out))
                {
                    s->metrics.illegal_route_decisions++;
                    continue;
                }
                neighbor = mesh_neighbor(&s->mesh, x, y, out);
                if (!neighbor || manhattan_distance(neighbor->x, neighbor->y, req->dst_x, req->dst_y) !=
                                     manhattan_distance(x, y, req->dst_x, req->dst_y) - 1)
                {
                    s->metrics.illegal_route_decisions++;
                }
            }
        }
    }
}

static void record_delivered_ids(Simulation *s)
{
    int x, y, in;
    for (y = 0; y < s->cfg.height; ++y)
    {
        for (x = 0; x < s->cfg.width; ++x)
        {
            for (in = 0; in < INPUT_COUNT; ++in)
            {
                TransferRequest *req = &s->plan.request[y][x][in];
                int result;
                if (!req->delivered)
                    continue;
                result = remember_delivered_id(s, req->spike_id);
                if (result == 0)
                {
                    s->metrics.duplicate_deliveries++;
                    fprintf(stderr, "INVARIANT FAIL cycle=%u: duplicate delivery of spike ID %u\n",
                            s->cycle, req->spike_id);
                    s->invariant_failed = 1;
                }
                else if (result < 0)
                {
                    fprintf(stderr, "INVARIANT FAIL: unable to allocate delivery-ID checker\n");
                    s->invariant_failed = 1;
                }
            }
        }
    }
}

int sim_step(Simulation *s)
{
    uint64_t occ_sum = 0;
    size_t occ_max = 0, congested_queues = 0, queue_count = 0;
    size_t waiting;
    double tau_min = 0.0, tau_max = 0.0;
    double avg_latency, avg_wait, avg_occ, link_utilization;
    size_t directed_links;
    int active_hot_x, active_hot_y;
    uint64_t generated_before;
    int x, y;
    if (!s || s->cycle >= s->cfg.cycles)
        return 0;

    apply_scheduled_updates(s);
    generated_before = s->metrics.generated;
    generate_traffic(s); /* input-side activity is prepared before the active clock edge */
    mesh_evaluate(&s->mesh, &s->plan, s->cfg.alpha, s->cfg.beta);
    check_routes_before_edge(s);
    mesh_commit(&s->mesh, &s->plan, s->cycle,
                s->cfg.evaporation_period, s->cfg.pheromone_decay_fraction,
                s->cfg.pheromone_deposit, s->cfg.pheromone_max,
                &s->metrics.delivered, &s->metrics.latency_sum,
                &s->metrics.latency_max, &s->metrics.queue_wait_sum,
                &s->metrics.queue_wait_max, &s->metrics.queue_wait_samples,
                s->metrics.hop_histogram, &s->metrics.pheromone_updates,
                &s->metrics.max_hops);
    record_delivered_ids(s);
    check_blocked_head_preservation(s);

    /* Count source-side handshakes after the edge has committed. */
    for (y = 0; y < s->cfg.height; ++y)
    {
        for (x = 0; x < s->cfg.width; ++x)
        {
            InjectionEvent *e = &s->plan.injection[y][x];
            if (!e->valid)
                continue;
            if (e->accepted)
            {
                s->metrics.injected++;
                if (!s->cfg.quiet)
                    printf("[INJECT cycle=%u] spike=%u into router=(%d,%d)\n",
                           s->cycle, e->spike.spike_id, x, y);
            }
            else
            {
                s->metrics.dropped++;
                if (!s->cfg.quiet)
                    printf("[DROP cycle=%u] spike=%u source FIFO full at (%d,%d)\n",
                           s->cycle, e->spike.spike_id, x, y);
            }
        }
    }
    s->metrics.transfers += s->plan.transfers_this_cycle;
    s->metrics.blocked_transfers += s->plan.blocked_this_cycle;
    s->metrics.full_blocked_transfers += s->plan.full_blocked_this_cycle;
    s->metrics.collision_events += s->plan.collision_events_this_cycle;
    s->metrics.collision_blocked_requests += s->plan.collision_requests_this_cycle;
    if (s->plan.any_collision_this_cycle)
        s->metrics.collision_blocked_cycles++;
    if (s->metrics.delivered > 0)
        s->metrics.latency_samples = s->metrics.delivered;
    if (s->plan.transfers_this_cycle || s->plan.delivered_this_cycle ||
        s->plan.injection[0][0].valid || s->metrics.generated > generated_before)
        s->metrics.cycles_with_traffic++;

    mesh_occupancy_stats(&s->mesh, &occ_sum, &occ_max, &congested_queues, &queue_count);
    s->metrics.queue_occupancy_sum += occ_sum;
    s->metrics.queue_occupancy_samples += queue_count;
    if (occ_max > s->metrics.queue_occupancy_max)
        s->metrics.queue_occupancy_max = occ_max;
    if (congested_queues > 0 && !s->was_congested)
        s->metrics.congestion_episodes++;
    s->was_congested = (uint8_t)(congested_queues > 0);

    waiting = mesh_total_occupancy(&s->mesh);
    pheromone_min_max(&s->mesh.pheromone, s->mesh.width, s->mesh.height, &tau_min, &tau_max);
    avg_latency = s->metrics.latency_samples ? (double)s->metrics.latency_sum / (double)s->metrics.latency_samples : 0.0;
    avg_wait = s->metrics.queue_wait_samples ? (double)s->metrics.queue_wait_sum / (double)s->metrics.queue_wait_samples : 0.0;
    avg_occ = s->metrics.queue_occupancy_samples ? (double)s->metrics.queue_occupancy_sum / (double)s->metrics.queue_occupancy_samples : 0.0;
    active_hotspot(s, &active_hot_x, &active_hot_y);
    directed_links = (size_t)(2 * (s->cfg.height * (s->cfg.width - 1) + s->cfg.width * (s->cfg.height - 1)));
    link_utilization = directed_links ? (double)s->plan.transfers_this_cycle / (double)directed_links : 0.0;

    {
        uint64_t hits = 0, fires = 0;
        for (y = 0; y < s->cfg.height; ++y)
        {
            for (x = 0; x < s->cfg.width; ++x)
            {
                hits += s->plan.traffic_hit[y][x] ? 1U : 0U;
                fires += s->plan.neuron_fire[y][x] ? 1U : 0U;
            }
        }
        fprintf(s->metrics_fp,
                "%u,%s,%.4f,%.4f,%u,%u,%d,%d,%llu,%llu,%llu,%llu,%llu,%zu,%llu,"
                "%u,%llu,%.6f,%u,%llu,%u,%u,%u,%llu,%.6f,%u,%.6f,%u,%.6f,%zu,%zu,%llu,%.6f,%.6f,%llu\n",
                s->cycle, traffic_name(s->cfg.pattern), s->cfg.alpha, s->cfg.beta,
                s->cfg.vth, s->cfg.injection_per_mille, active_hot_x, active_hot_y,
                (unsigned long long)hits, (unsigned long long)fires,
                (unsigned long long)s->metrics.generated, (unsigned long long)s->metrics.injected,
                (unsigned long long)s->metrics.delivered, waiting,
                (unsigned long long)s->metrics.dropped,
                s->plan.transfers_this_cycle, (unsigned long long)s->metrics.transfers, link_utilization,
                s->plan.blocked_this_cycle, (unsigned long long)s->metrics.blocked_transfers,
                s->plan.full_blocked_this_cycle, s->plan.collision_events_this_cycle,
                s->plan.collision_requests_this_cycle,
                (unsigned long long)s->metrics.collision_blocked_cycles,
                avg_latency, s->metrics.latency_max, avg_wait, s->metrics.queue_wait_max,
                avg_occ, s->metrics.queue_occupancy_max, congested_queues,
                (unsigned long long)s->metrics.congestion_episodes,
                tau_min, tau_max, (unsigned long long)s->metrics.pheromone_updates);
    }
    write_request_events(s);
    vcd_dump_cycle(&s->vcd, s->cycle, &s->mesh, &s->plan, s->cfg.pattern,
                   s->cfg.alpha, s->cfg.beta, s->cfg.vth, s->cfg.injection_per_mille,
                   active_hot_x, active_hot_y,
                   s->metrics.generated, s->metrics.injected, s->metrics.delivered,
                   s->metrics.dropped, waiting, s->metrics.transfers, link_utilization,
                   s->metrics.blocked_transfers, s->metrics.full_blocked_transfers,
                   s->metrics.collision_events, s->metrics.collision_blocked_requests,
                   s->metrics.collision_blocked_cycles, s->metrics.queue_occupancy_max,
                   avg_occ, avg_latency, s->metrics.latency_max, avg_wait,
                   s->metrics.queue_wait_max, tau_min, tau_max,
                   s->metrics.pheromone_updates, s->cfg.trace_x, s->cfg.trace_y);
    monitor_invariants(s);
    fflush(s->metrics_fp);
    s->cycle++;
    return 1;
}

int sim_run(Simulation *s)
{
    if (!s)
        return 0;
    while (s->cycle < s->cfg.cycles && !s->invariant_failed)
    {
        if (!sim_step(s))
            break;
    }
    return s->cycle >= s->cfg.cycles && !s->invariant_failed;
}

static void write_summary(Simulation *s)
{
    FILE *f = s->summary_fp;
    double avg_latency = s->metrics.latency_samples ? (double)s->metrics.latency_sum / (double)s->metrics.latency_samples : 0.0;
    double avg_wait = s->metrics.queue_wait_samples ? (double)s->metrics.queue_wait_sum / (double)s->metrics.queue_wait_samples : 0.0;
    double avg_occ = s->metrics.queue_occupancy_samples ? (double)s->metrics.queue_occupancy_sum / (double)s->metrics.queue_occupancy_samples : 0.0;
    double throughput = s->cfg.cycles ? (double)s->metrics.delivered / (double)s->cfg.cycles : 0.0;
    size_t directed_links = (size_t)(2 * (s->cfg.height * (s->cfg.width - 1) + s->cfg.width * (s->cfg.height - 1)));
    double link_utilization = (s->cfg.cycles && directed_links) ? (double)s->metrics.transfers / ((double)s->cfg.cycles * (double)directed_links) : 0.0;
    double tau_min, tau_max;
    int i;
    if (!f)
        return;
    pheromone_min_max(&s->mesh.pheromone, s->mesh.width, s->mesh.height, &tau_min, &tau_max);
    fprintf(f, "ACO Neuromorphic Mesh NoC — System-level simulation summary\n");
    fprintf(f, "===========================================================\n\n");
    fprintf(f, "Configuration\nmesh=%dx%d, FIFO depth=%zu, cycles=%u, pattern=%s, seed=%u\n",
            s->cfg.width, s->cfg.height, s->cfg.fifo_depth, s->cfg.cycles,
            traffic_name(s->cfg.pattern), s->cfg.seed);
    fprintf(f, "alpha=%.4f, beta=%.4f, VTH=%u, injection_per_mille=%u\n",
            s->cfg.alpha, s->cfg.beta, s->cfg.vth, s->cfg.injection_per_mille);
    fprintf(f, "evaporation_period=%u, decay_fraction=%.4f, deposit=%.4f, tau_max=%.4f\n\n",
            s->cfg.evaporation_period, s->cfg.pheromone_decay_fraction,
            s->cfg.pheromone_deposit, s->cfg.pheromone_max);
    fprintf(f, "Spike accounting (at end of simulation)\n");
    fprintf(f, "generated/fired : %llu\n", (unsigned long long)s->metrics.generated);
    fprintf(f, "injected        : %llu (accepted into a source FIFO)\n", (unsigned long long)s->metrics.injected);
    fprintf(f, "delivered       : %llu (reached destination and left its FIFO)\n", (unsigned long long)s->metrics.delivered);
    fprintf(f, "waiting         : %zu (still stored in router FIFOs)\n", mesh_total_occupancy(&s->mesh));
    fprintf(f, "dropped         : %llu (source neuron fired but its local FIFO was full)\n", (unsigned long long)s->metrics.dropped);
    fprintf(f, "conservation    : generated == delivered + waiting + dropped : %s\n\n",
            s->metrics.generated == s->metrics.delivered + mesh_total_occupancy(&s->mesh) + s->metrics.dropped ? "PASS" : "FAIL");
    fprintf(f, "Performance\naverage end-to-end latency : %.6f cycles\nmaximum end-to-end latency : %u cycles\n",
            avg_latency, s->metrics.latency_max);
    fprintf(f, "throughput                  : %.6f delivered spikes/cycle\n", throughput);
    fprintf(f, "average directed-link utilization : %.6f (0..1)\n", link_utilization);
    fprintf(f, "average queue wait          : %.6f cycles per dequeue\nmaximum queue wait          : %u cycles\n",
            avg_wait, s->metrics.queue_wait_max);
    fprintf(f, "average FIFO occupancy      : %.6f entries per FIFO\nmaximum FIFO occupancy      : %zu entries\n",
            avg_occ, s->metrics.queue_occupancy_max);
    fprintf(f, "link transfers              : %llu\nblocked transfers           : %llu\nfull-buffer blocks           : %llu\n",
            (unsigned long long)s->metrics.transfers,
            (unsigned long long)s->metrics.blocked_transfers,
            (unsigned long long)s->metrics.full_blocked_transfers);
    fprintf(f, "collision events            : %llu\ncollision-blocked requests   : %llu\ncycles with any collision   : %llu\n",
            (unsigned long long)s->metrics.collision_events,
            (unsigned long long)s->metrics.collision_blocked_requests,
            (unsigned long long)s->metrics.collision_blocked_cycles);
    fprintf(f, "congestion episodes         : %llu\npheromone updates            : %llu\npheromone min/max             : %.6f / %.6f\n",
            (unsigned long long)s->metrics.congestion_episodes,
            (unsigned long long)s->metrics.pheromone_updates, tau_min, tau_max);
    fprintf(f, "illegal route decisions     : %llu\nduplicate deliveries         : %llu\ninvariant failure flag       : %d\n\n",
            (unsigned long long)s->metrics.illegal_route_decisions,
            (unsigned long long)s->metrics.duplicate_deliveries, s->invariant_failed);
    fprintf(f, "Delivered hop-count histogram (bucket 63 includes 63 or more hops)\n");
    for (i = 0; i < HOP_HIST_BINS; ++i)
    {
        if (s->metrics.hop_histogram[i] != 0)
            fprintf(f, "hops=%d,count=%llu\n", i, (unsigned long long)s->metrics.hop_histogram[i]);
    }
    fprintf(f, "\nParameter schedule events configured: %zu\n", s->cfg.schedule_count);
    fclose(f);
    s->summary_fp = NULL;
}

void sim_close(Simulation *s)
{
    if (!s)
        return;
    if (s->summary_fp)
        write_summary(s);
    if (s->metrics_fp)
        fclose(s->metrics_fp);
    if (s->events_fp)
        fclose(s->events_fp);
    vcd_close(&s->vcd);
    free(s->delivered_id_table);
    s->delivered_id_table = NULL;
    s->delivered_id_capacity = 0;
    s->metrics_fp = NULL;
    s->events_fp = NULL;
    s->summary_fp = NULL;
    s->outputs_open = 0;
}

static char *trim(char *s)
{
    char *end;
    while (isspace((unsigned char)*s))
        s++;
    if (*s == '\0')
        return s;
    end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end))
        *end-- = '\0';
    return s;
}

static int parse_double_field(const char *s, double *v)
{
    char *end = NULL;
    double x;
    if (!s || strcmp(s, "-") == 0 || *s == '\0')
        return 0;
    x = strtod(s, &end);
    if (end == s || *end != '\0' || !isfinite(x))
        return -1;
    *v = x;
    return 1;
}

static int parse_int_field(const char *s, int *v)
{
    char *end = NULL;
    long x;
    if (!s || strcmp(s, "-") == 0 || *s == '\0')
        return 0;
    x = strtol(s, &end, 10);
    if (end == s || *end != '\0' || x < INT32_MIN || x > INT32_MAX)
        return -1;
    *v = (int)x;
    return 1;
}

int sim_load_schedule_csv(SimConfig *cfg, const char *path, char *error, size_t error_size)
{
    FILE *f;
    char line[512];
    unsigned line_num = 0;
    uint32_t last_cycle = 0;
    int have_event = 0;
    if (!cfg || !path)
        return 0;
    f = fopen(path, "r");
    if (!f)
    {
        if (error && error_size)
            (void)snprintf(error, error_size, "could not open schedule file: %s", path);
        return 0;
    }
    while (fgets(line, sizeof(line), f))
    {
        char *field[7], *tok;
        size_t nf = 0;
        ScheduleEvent e;
        int i, int_status;
        double d;
        ++line_num;
        tok = trim(line);
        if (*tok == '\0' || *tok == '#')
            continue;
        while (nf < 7 && (tok = (nf == 0 ? strtok(tok, ",") : strtok(NULL, ","))) != NULL)
        {
            field[nf++] = trim(tok);
        }
        if (nf > 0 && strcmp(field[0], "cycle") == 0)
            continue;
        if (nf != 7)
        {
            if (error && error_size)
                (void)snprintf(error, error_size, "schedule line %u must have 7 comma-separated fields", line_num);
            fclose(f);
            return 0;
        }
        if (cfg->schedule_count >= MAX_TRAFFIC_SCHEDULE)
        {
            if (error && error_size)
                (void)snprintf(error, error_size, "schedule exceeds %d events", MAX_TRAFFIC_SCHEDULE);
            fclose(f);
            return 0;
        }
        memset(&e, 0, sizeof(e));
        e.cycle = parse_u32(field[0], UINT32_MAX);
        if (e.cycle == UINT32_MAX || (have_event && e.cycle <= last_cycle))
        {
            if (error && error_size)
                (void)snprintf(error, error_size, "schedule cycles must be numeric and strictly increasing (line %u)", line_num);
            fclose(f);
            return 0;
        }
        int_status = parse_double_field(field[1], &d);
        if (int_status < 0)
        {
            fclose(f);
            return 0;
        }
        if (int_status)
        {
            e.has_alpha = 1;
            e.alpha = d;
        }
        int_status = parse_double_field(field[2], &d);
        if (int_status < 0)
        {
            fclose(f);
            return 0;
        }
        if (int_status)
        {
            e.has_beta = 1;
            e.beta = d;
        }
        int_status = parse_int_field(field[3], &i);
        if (int_status < 0)
        {
            fclose(f);
            return 0;
        }
        if (int_status)
        {
            if (i < 1 || (long)i > (long)UINT16_MAX)
            {
                fclose(f);
                return 0;
            }
            e.has_vth = 1;
            e.vth = (uint32_t)i;
        }
        if (strcmp(field[4], "-") != 0)
        {
            if (!traffic_from_name(field[4], &e.pattern))
            {
                fclose(f);
                return 0;
            }
            e.has_pattern = 1;
        }
        int_status = parse_int_field(field[5], &i);
        if (int_status < 0)
        {
            fclose(f);
            return 0;
        }
        if (int_status)
        {
            e.has_hotspot_x = 1;
            e.hotspot_x = i;
        }
        int_status = parse_int_field(field[6], &i);
        if (int_status < 0)
        {
            fclose(f);
            return 0;
        }
        if (int_status)
        {
            e.has_hotspot_y = 1;
            e.hotspot_y = i;
        }
        cfg->schedule[cfg->schedule_count++] = e;
        last_cycle = e.cycle;
        have_event = 1;
    }
    fclose(f);
    if (error && error_size)
        error[0] = '\0';
    return 1;
}
