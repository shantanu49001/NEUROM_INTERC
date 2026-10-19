#include "vcd.h"
#include <string.h>

static void make_id(int n, char out[VCD_ID_LEN])
{
    static const char alphabet[] = "!#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~";
    int base = (int)(sizeof(alphabet) - 1U);
    int len = 0;
    do {
        out[len++] = alphabet[n % base];
        n /= base;
    } while (n > 0 && len < VCD_ID_LEN - 1);
    out[len] = '\0';
}

static int vcd_add(VcdWriter *v, const char *name, unsigned width)
{
    int h;
    if (!v || v->signal_count >= VCD_MAX_SIGNALS) return -1;
    h = v->signal_count++;
    (void)snprintf(v->signal[h].name, sizeof(v->signal[h].name), "%s", name);
    v->signal[h].width = width;
    make_id(h, v->signal[h].id);
    return h;
}

static void vcd_declare(VcdWriter *v, int h)
{
    if (h >= 0) fprintf(v->fp, "$var wire %u %s %s $end\n",
                        v->signal[h].width, v->signal[h].id, v->signal[h].name);
}

static void vcd_scalar(VcdWriter *v, int h, unsigned value)
{
    if (h >= 0) fprintf(v->fp, "%u%s\n", value ? 1U : 0U, v->signal[h].id);
}

static void vcd_vector(VcdWriter *v, int h, uint64_t value)
{
    char bits[65];
    unsigned width, i;
    if (h < 0) return;
    width = v->signal[h].width;
    if (width > 64U) width = 64U;
    for (i = 0; i < width; ++i) bits[width - 1U - i] = ((value >> i) & 1U) ? '1' : '0';
    bits[width] = '\0';
    fprintf(v->fp, "b%s %s\n", bits, v->signal[h].id);
}

static int add_named(VcdWriter *v, const char *name, unsigned width)
{
    return vcd_add(v, name, width);
}

int vcd_open(VcdWriter *v, const char *path, const Mesh *mesh,
             int trace_x, int trace_y)
{
    char name[VCD_NAME_LEN];
    int x, y, p, i;
    static const char *in_names[INPUT_COUNT] = {"N", "S", "E", "W", "LOCAL"};
    if (!v || !path || !mesh) return 0;
    memset(v, 0, sizeof(*v));
    v->fp = fopen(path, "w");
    if (!v->fp) return 0;

    v->clk = add_named(v, "clk", 1);
    v->reset = add_named(v, "reset", 1);
    v->cycle = add_named(v, "cycle", 32);
    v->pattern = add_named(v, "traffic_pattern", 3);
    v->alpha_scaled = add_named(v, "alpha_x1000", 16);
    v->beta_scaled = add_named(v, "beta_x1000", 16);
    v->vth = add_named(v, "vth", 16);
    v->injection_rate = add_named(v, "injection_per_mille", 16);
    v->hotspot_x = add_named(v, "hotspot_x", 8);
    v->hotspot_y = add_named(v, "hotspot_y", 8);
    v->generated = add_named(v, "spikes_generated", 32);
    v->injected = add_named(v, "spikes_injected", 32);
    v->delivered = add_named(v, "spikes_delivered", 32);
    v->waiting = add_named(v, "spikes_waiting", 32);
    v->dropped = add_named(v, "spikes_dropped", 32);
    v->transfers = add_named(v, "link_transfers_total", 32);
    v->link_utilization_x1000 = add_named(v, "link_utilization_x1000", 16);
    v->blocked = add_named(v, "blocked_requests_total", 32);
    v->full_blocked = add_named(v, "full_blocked_total", 32);
    v->collision_events = add_named(v, "collision_events_total", 32);
    v->collision_requests = add_named(v, "collision_requests_total", 32);
    v->collision_cycles = add_named(v, "collision_blocked_cycles", 32);
    v->queue_occ_max = add_named(v, "fifo_occupancy_max", 8);
    v->queue_occ_avg_x1000 = add_named(v, "fifo_occupancy_avg_x1000", 24);
    v->latency_avg_x1000 = add_named(v, "avg_latency_x1000", 32);
    v->latency_max = add_named(v, "max_latency", 32);
    v->queue_wait_avg_x1000 = add_named(v, "avg_queue_wait_x1000", 32);
    v->queue_wait_max = add_named(v, "max_queue_wait", 32);
    v->pheromone_min_x10000 = add_named(v, "pheromone_min_x10000", 24);
    v->pheromone_max_x10000 = add_named(v, "pheromone_max_x10000", 24);
    v->pheromone_updates = add_named(v, "pheromone_update_count", 32);

    v->trace_hit = add_named(v, "trace_traffic_hit", 1);
    v->trace_fire = add_named(v, "trace_neuron_fire", 1);
    v->trace_inject_valid = add_named(v, "trace_inject_valid", 1);
    v->trace_inject_ready = add_named(v, "trace_inject_ready", 1);
    v->trace_inject_accepted = add_named(v, "trace_inject_accepted", 1);
    v->trace_selected_port = add_named(v, "trace_selected_output_port", 3);
    v->trace_req_valid = add_named(v, "trace_request_valid", 1);
    v->trace_transfer = add_named(v, "trace_transfer_valid", 1);
    v->trace_blocked = add_named(v, "trace_transfer_blocked", 1);
    v->trace_collision = add_named(v, "trace_collision", 1);
    v->trace_spike_id = add_named(v, "trace_spike_id", 32);
    v->trace_src_x = add_named(v, "trace_source_x", 8);
    v->trace_src_y = add_named(v, "trace_source_y", 8);
    v->trace_current_x = add_named(v, "trace_current_x", 8);
    v->trace_current_y = add_named(v, "trace_current_y", 8);
    v->trace_hop_count = add_named(v, "trace_hop_count", 16);
    v->trace_generation_cycle = add_named(v, "trace_generation_cycle", 32);
    v->trace_inject_spike_id = add_named(v, "trace_inject_spike_id", 32);
    v->trace_inject_src_x = add_named(v, "trace_inject_source_x", 8);
    v->trace_inject_src_y = add_named(v, "trace_inject_source_y", 8);
    v->trace_inject_dst_x = add_named(v, "trace_inject_destination_x", 8);
    v->trace_inject_dst_y = add_named(v, "trace_inject_destination_y", 8);
    v->trace_dst_x = add_named(v, "trace_destination_x", 8);
    v->trace_dst_y = add_named(v, "trace_destination_y", 8);
    v->trace_local_occupancy = add_named(v, "trace_local_fifo_occupancy", 8);
    v->trace_tau_x10000 = add_named(v, "trace_selected_tau_x10000", 24);
    v->trace_free_space = add_named(v, "trace_selected_free_space", 8);
    v->trace_route_score_x1000 = add_named(v, "trace_selected_score_x1000", 24);

    for (y = 0; y < mesh->height; ++y) {
        for (x = 0; x < mesh->width; ++x) {
            for (p = 0; p < INPUT_COUNT; ++p) {
                (void)snprintf(name, sizeof(name), "r%d_%d_q%s_occupancy", x, y, in_names[p]);
                v->queue_occ[y][x][p] = add_named(v, name, 8);
            }
            (void)snprintf(name, sizeof(name), "r%d_%d_neuron_fire", x, y);
            v->router_fire[y][x] = add_named(v, name, 1);
            (void)snprintf(name, sizeof(name), "r%d_%d_traffic_hit", x, y);
            v->router_hit[y][x] = add_named(v, name, 1);
            (void)snprintf(name, sizeof(name), "r%d_%d_selected_port", x, y);
            v->router_selected_port[y][x] = add_named(v, name, 3);
            (void)snprintf(name, sizeof(name), "r%d_%d_transfer_valid", x, y);
            v->router_transfer[y][x] = add_named(v, name, 1);
            (void)snprintf(name, sizeof(name), "r%d_%d_transfer_blocked", x, y);
            v->router_blocked[y][x] = add_named(v, name, 1);
        }
    }

    fprintf(v->fp, "$date generated by ACO NoC C model $end\n$version ACO Neuromorphic Mesh NoC cycle simulator $end\n$timescale 1ns $end\n$scope module aco_noc $end\n");
    for (i = 0; i < v->signal_count; ++i) vcd_declare(v, i);
    fprintf(v->fp, "$upscope $end\n$enddefinitions $end\n$dumpvars\n");
    for (i = 0; i < v->signal_count; ++i) {
        if (v->signal[i].width == 1U) vcd_scalar(v, i, 0U);
        else vcd_vector(v, i, 0U);
    }
    fprintf(v->fp, "$end\n#0\n0%s\n", v->signal[v->clk].id);
    (void)trace_x; (void)trace_y;
    return 1;
}

void vcd_dump_cycle(VcdWriter *v, uint32_t cycle, const Mesh *mesh,
                    const MeshPlan *plan, TrafficPattern pattern,
                    double alpha, double beta, uint32_t vth,
                    uint32_t injection_rate, int hotspot_x, int hotspot_y,
                    uint64_t generated, uint64_t injected, uint64_t delivered,
                    uint64_t dropped, uint64_t waiting, uint64_t transfers, double link_utilization,
                    uint64_t blocked, uint64_t full_blocked,
                    uint64_t collision_events, uint64_t collision_requests,
                    uint64_t collision_cycles, size_t queue_occ_max,
                    double queue_occ_avg, double latency_avg,
                    uint32_t latency_max, double queue_wait_avg,
                    uint32_t queue_wait_max, double pheromone_min,
                    double pheromone_max, uint64_t pheromone_updates,
                    int trace_x, int trace_y)
{
    int x, y, p;
    Router const *trace_router;
    const InjectionEvent *trace_inj;
    const TransferRequest *trace_req = NULL;
    uint64_t trace_id = 0, trace_dst_x = 0, trace_dst_y = 0;
    uint64_t trace_src_x = 0, trace_src_y = 0, trace_current_x = 0, trace_current_y = 0;
    uint64_t trace_hops = 0, trace_generation_cycle = 0;
    uint64_t trace_port = PORT_NONE, trace_valid = 0, trace_transfer = 0;
    uint64_t trace_blocked = 0, trace_collision = 0, trace_tau = 0;
    uint64_t trace_space = 0, trace_score = 0;
    if (!v || !v->fp || !mesh || !plan) return;

    /* One full clock period is 2 time units; state below is sampled after commit. */
    fprintf(v->fp, "#%llu\n", (unsigned long long)cycle * 2ULL);
    vcd_scalar(v, v->clk, 0U);
    fprintf(v->fp, "#%llu\n", (unsigned long long)cycle * 2ULL + 1ULL);
    vcd_scalar(v, v->clk, 1U);
    vcd_scalar(v, v->reset, cycle == 0U);
    vcd_vector(v, v->cycle, cycle);
    vcd_vector(v, v->pattern, (uint64_t)pattern);
    vcd_vector(v, v->alpha_scaled, (uint64_t)(alpha * 1000.0 + 0.5));
    vcd_vector(v, v->beta_scaled, (uint64_t)(beta * 1000.0 + 0.5));
    vcd_vector(v, v->vth, vth);
    vcd_vector(v, v->injection_rate, injection_rate);
    vcd_vector(v, v->hotspot_x, (uint64_t)hotspot_x);
    vcd_vector(v, v->hotspot_y, (uint64_t)hotspot_y);
    vcd_vector(v, v->generated, generated);
    vcd_vector(v, v->injected, injected);
    vcd_vector(v, v->delivered, delivered);
    vcd_vector(v, v->waiting, waiting);
    vcd_vector(v, v->dropped, dropped);
    vcd_vector(v, v->transfers, transfers);
    vcd_vector(v, v->link_utilization_x1000, (uint64_t)(link_utilization * 1000.0 + 0.5));
    vcd_vector(v, v->blocked, blocked);
    vcd_vector(v, v->full_blocked, full_blocked);
    vcd_vector(v, v->collision_events, collision_events);
    vcd_vector(v, v->collision_requests, collision_requests);
    vcd_vector(v, v->collision_cycles, collision_cycles);
    vcd_vector(v, v->queue_occ_max, queue_occ_max);
    vcd_vector(v, v->queue_occ_avg_x1000, (uint64_t)(queue_occ_avg * 1000.0 + 0.5));
    vcd_vector(v, v->latency_avg_x1000, (uint64_t)(latency_avg * 1000.0 + 0.5));
    vcd_vector(v, v->latency_max, latency_max);
    vcd_vector(v, v->queue_wait_avg_x1000, (uint64_t)(queue_wait_avg * 1000.0 + 0.5));
    vcd_vector(v, v->queue_wait_max, queue_wait_max);
    vcd_vector(v, v->pheromone_min_x10000, (uint64_t)(pheromone_min * 10000.0 + 0.5));
    vcd_vector(v, v->pheromone_max_x10000, (uint64_t)(pheromone_max * 10000.0 + 0.5));
    vcd_vector(v, v->pheromone_updates, pheromone_updates);

    trace_router = (trace_x >= 0 && trace_x < mesh->width && trace_y >= 0 && trace_y < mesh->height)
                   ? &mesh->router[trace_y][trace_x] : &mesh->router[0][0];
    trace_inj = &plan->injection[trace_router->y][trace_router->x];
    for (p = 0; p < INPUT_COUNT; ++p) {
        const TransferRequest *r = &plan->request[trace_router->y][trace_router->x][p];
        if (r->valid) { trace_req = r; break; }
    }
    if (trace_req) {
        trace_id = trace_req->spike_id;
        trace_dst_x = trace_req->dst_x;
        trace_dst_y = trace_req->dst_y;
        trace_src_x = trace_req->spike_snapshot.src_x;
        trace_src_y = trace_req->spike_snapshot.src_y;
        trace_current_x = trace_req->spike_snapshot.current_x;
        trace_current_y = trace_req->spike_snapshot.current_y;
        trace_hops = trace_req->spike_snapshot.hop_count;
        trace_generation_cycle = trace_req->spike_snapshot.generation_cycle;
        trace_port = trace_req->output_port;
        trace_valid = 1;
        trace_transfer = trace_req->accepted;
        trace_blocked = trace_req->collision || trace_req->blocked_full;
        trace_collision = trace_req->collision;
        trace_tau = (uint64_t)(trace_req->route.selected_tau * 10000.0 + 0.5);
        trace_space = trace_req->route.selected_free_space;
        trace_score = (uint64_t)(trace_req->route.selected_score * 1000.0 + 0.5);
    }
    vcd_scalar(v, v->trace_hit, plan->traffic_hit[trace_router->y][trace_router->x]);
    vcd_scalar(v, v->trace_fire, plan->neuron_fire[trace_router->y][trace_router->x]);
    vcd_scalar(v, v->trace_inject_valid, trace_inj->valid);
    vcd_scalar(v, v->trace_inject_ready, trace_inj->ready);
    vcd_scalar(v, v->trace_inject_accepted, trace_inj->accepted);
    vcd_vector(v, v->trace_selected_port, trace_port);
    vcd_scalar(v, v->trace_req_valid, trace_valid);
    vcd_scalar(v, v->trace_transfer, trace_transfer);
    vcd_scalar(v, v->trace_blocked, trace_blocked);
    vcd_scalar(v, v->trace_collision, trace_collision);
    vcd_vector(v, v->trace_spike_id, trace_id);
    vcd_vector(v, v->trace_src_x, trace_src_x);
    vcd_vector(v, v->trace_src_y, trace_src_y);
    vcd_vector(v, v->trace_current_x, trace_current_x);
    vcd_vector(v, v->trace_current_y, trace_current_y);
    vcd_vector(v, v->trace_hop_count, trace_hops);
    vcd_vector(v, v->trace_generation_cycle, trace_generation_cycle);
    vcd_vector(v, v->trace_inject_spike_id, trace_inj->valid ? trace_inj->spike.spike_id : 0);
    vcd_vector(v, v->trace_inject_src_x, trace_inj->valid ? trace_inj->spike.src_x : 0);
    vcd_vector(v, v->trace_inject_src_y, trace_inj->valid ? trace_inj->spike.src_y : 0);
    vcd_vector(v, v->trace_inject_dst_x, trace_inj->valid ? trace_inj->spike.dst_x : 0);
    vcd_vector(v, v->trace_inject_dst_y, trace_inj->valid ? trace_inj->spike.dst_y : 0);
    vcd_vector(v, v->trace_dst_x, trace_dst_x);
    vcd_vector(v, v->trace_dst_y, trace_dst_y);
    vcd_vector(v, v->trace_local_occupancy, fifo_occupancy(&trace_router->input[PORT_LOCAL]));
    vcd_vector(v, v->trace_tau_x10000, trace_tau);
    vcd_vector(v, v->trace_free_space, trace_space);
    vcd_vector(v, v->trace_route_score_x1000, trace_score);

    for (y = 0; y < mesh->height; ++y) {
        for (x = 0; x < mesh->width; ++x) {
            const Router *r = &mesh->router[y][x];
            for (p = 0; p < INPUT_COUNT; ++p)
                vcd_vector(v, v->queue_occ[y][x][p], fifo_occupancy(&r->input[p]));
            vcd_scalar(v, v->router_fire[y][x], plan->neuron_fire[y][x]);
            vcd_scalar(v, v->router_hit[y][x], plan->traffic_hit[y][x]);
            vcd_vector(v, v->router_selected_port[y][x], r->last_selected_port);
            vcd_scalar(v, v->router_transfer[y][x], r->last_transfer);
            vcd_scalar(v, v->router_blocked[y][x], r->last_blocked);
        }
    }
    fflush(v->fp);
}

void vcd_close(VcdWriter *v)
{
    if (!v) return;
    if (v->fp) fclose(v->fp);
    v->fp = NULL;
}
