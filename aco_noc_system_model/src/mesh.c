#include "mesh.h"
#include <string.h>
#include <limits.h>

int mesh_init(Mesh *m, int width, int height, size_t fifo_depth,
              double initial_pheromone)
{
    int x, y;
    if (!m || width < 1 || width > MAX_MESH_DIM ||
        height < 1 || height > MAX_MESH_DIM ||
        fifo_depth < 1 || fifo_depth > MAX_FIFO_DEPTH) return 0;
    memset(m, 0, sizeof(*m));
    m->width = width;
    m->height = height;
    m->fifo_depth = fifo_depth;
    for (y = 0; y < height; ++y) {
        for (x = 0; x < width; ++x) {
            if (!router_init(&m->router[y][x], x, y, fifo_depth)) return 0;
        }
    }
    pheromone_init(&m->pheromone, width, height, initial_pheromone);
    return 1;
}

int mesh_connected(const Mesh *m, int x, int y, Port p)
{
    if (!m || x < 0 || x >= m->width || y < 0 || y >= m->height) return 0;
    switch (p) {
        case PORT_NORTH: return y + 1 < m->height;
        case PORT_SOUTH: return y > 0;
        case PORT_EAST:  return x + 1 < m->width;
        case PORT_WEST:  return x > 0;
        default:         return 0;
    }
}

Router *mesh_neighbor(Mesh *m, int x, int y, Port p)
{
    if (!mesh_connected(m, x, y, p)) return NULL;
    switch (p) {
        case PORT_NORTH: return &m->router[y + 1][x];
        case PORT_SOUTH: return &m->router[y - 1][x];
        case PORT_EAST:  return &m->router[y][x + 1];
        case PORT_WEST:  return &m->router[y][x - 1];
        default:         return NULL;
    }
}

const Router *mesh_neighbor_const(const Mesh *m, int x, int y, Port p)
{
    if (!mesh_connected(m, x, y, p)) return NULL;
    switch (p) {
        case PORT_NORTH: return &m->router[y + 1][x];
        case PORT_SOUTH: return &m->router[y - 1][x];
        case PORT_EAST:  return &m->router[y][x + 1];
        case PORT_WEST:  return &m->router[y][x - 1];
        default:         return NULL;
    }
}

size_t mesh_output_free_space(const Mesh *m, int x, int y, Port p)
{
    const Router *neighbor;
    Port incoming;
    if (!mesh_connected(m, x, y, p)) return 0;
    neighbor = mesh_neighbor_const(m, x, y, p);
    incoming = port_opposite(p);
    if (!neighbor || incoming == PORT_NONE) return 0;
    return fifo_free_space(&neighbor->input[(int)incoming]);
}

void mesh_evaluate(Mesh *m, MeshPlan *plan, double alpha, double beta)
{
    int x, y, in, p;
    if (!m || !plan) return;
    plan->transfers_this_cycle = 0;
    plan->delivered_this_cycle = 0;
    plan->blocked_this_cycle = 0;
    plan->full_blocked_this_cycle = 0;
    plan->collision_events_this_cycle = 0;
    plan->collision_requests_this_cycle = 0;
    plan->any_collision_this_cycle = 0;

    /* Clear only the request plans. Stimulus pulses in the plan are retained. */
    memset(plan->request, 0, sizeof(plan->request));
    for (y = 0; y < m->height; ++y) {
        for (x = 0; x < m->width; ++x) {
            Router *r = &m->router[y][x];
            unsigned requests_by_output[OUTPUT_COUNT] = {0, 0, 0, 0, 0};
            for (in = 0; in < INPUT_COUNT; ++in) {
                TransferRequest *req = &plan->request[y][x][in];
                Spike head;
                uint32_t enqueue_cycle = 0;
                double tau[4] = {0.0, 0.0, 0.0, 0.0};
                size_t free_space[4] = {0, 0, 0, 0};
                int connected[4] = {0, 0, 0, 0};
                RouteDecision decision;
                if (!fifo_peek(&r->input[in], &head, &enqueue_cycle)) continue;
                for (p = 0; p < 4; ++p) {
                    connected[p] = mesh_connected(m, x, y, (Port)p);
                    free_space[p] = mesh_output_free_space(m, x, y, (Port)p);
                    tau[p] = pheromone_get(&m->pheromone, head.dst_x, head.dst_y, (Port)p);
                }
                decision = routing_choose(&head, x, y, tau, free_space, connected,
                                          alpha, beta, m->fifo_depth);
                if (!decision.valid || decision.selected_port == PORT_NONE) continue;
                req->valid = 1;
                req->input_port = (uint8_t)in;
                req->output_port = (uint8_t)decision.selected_port;
                req->spike_id = head.spike_id;
                req->dst_x = head.dst_x;
                req->dst_y = head.dst_y;
                req->enqueue_cycle = enqueue_cycle;
                req->spike_snapshot = head;
                req->route = decision;
                requests_by_output[decision.selected_port]++;
            }

            /* No arbitration: every requester to a contested output is held. */
            for (in = 0; in < INPUT_COUNT; ++in) {
                TransferRequest *req = &plan->request[y][x][in];
                Port out;
                if (!req->valid) continue;
                out = (Port)req->output_port;
                if (requests_by_output[(int)out] > 1U) {
                    req->collision = 1;
                    plan->collision_requests_this_cycle++;
                    plan->blocked_this_cycle++;
                    plan->any_collision_this_cycle = 1;
                    continue;
                }
                if (port_is_directional(out) && mesh_output_free_space(m, x, y, out) == 0) {
                    req->blocked_full = 1;
                    plan->full_blocked_this_cycle++;
                    plan->blocked_this_cycle++;
                    continue;
                }
                req->accepted = 1;
            }
            for (p = 0; p < OUTPUT_COUNT; ++p) {
                if (requests_by_output[p] > 1U) plan->collision_events_this_cycle++;
            }

            /* Router trace fields represent the last head request seen this cycle. */
            r->last_selected_port = PORT_NONE;
            r->last_request_valid = 0;
            r->last_transfer = 0;
            r->last_blocked = 0;
            r->last_traffic_hit = 0;
            r->last_neuron_fire = 0;
            r->last_inject_valid = 0;
            r->last_inject_ready = 0;
            r->last_inject_accepted = 0;
            for (in = 0; in < INPUT_COUNT; ++in) {
                TransferRequest *req = &plan->request[y][x][in];
                if (!req->valid) continue;
                r->last_request_valid = 1;
                r->last_selected_port = req->output_port;
                r->last_spike_id = req->spike_id;
                r->last_dst_x = req->dst_x;
                r->last_dst_y = req->dst_y;
                if (req->accepted) r->last_transfer = 1;
                if (req->collision || req->blocked_full) r->last_blocked = 1;
            }
            r->last_traffic_hit = plan->traffic_hit[y][x];
            r->last_neuron_fire = plan->neuron_fire[y][x];
            if (plan->injection[y][x].valid) {
                r->last_inject_valid = 1;
                r->last_inject_ready = plan->injection[y][x].ready;
            }
        }
    }
    plan->collision_events_this_cycle = plan->collision_events_this_cycle;
}

typedef struct {
    int x, y;
    Port input_port;
    Port output_port;
    Spike spike;
} PendingMove;

void mesh_commit(Mesh *m, MeshPlan *plan, uint32_t cycle,
                 uint32_t evaporation_period, double decay_fraction,
                 double pheromone_deposit_amount, double pheromone_max,
                 uint64_t *delivered_total, uint64_t *latency_sum,
                 uint32_t *latency_max, uint64_t *queue_wait_sum,
                 uint32_t *queue_wait_max, uint64_t *queue_wait_samples,
                 uint64_t *hop_histogram, uint64_t *pheromone_updates,
                 uint32_t *max_hops)
{
    PendingMove pending[MAX_MESH_ROUTERS * INPUT_COUNT];
    size_t pending_count = 0;
    int x, y, in;
    if (!m || !plan) return;

    /* Pop only transfers accepted from the pre-edge snapshot. No queue is pushed yet. */
    for (y = 0; y < m->height; ++y) {
        for (x = 0; x < m->width; ++x) {
            Router *r = &m->router[y][x];
            for (in = 0; in < INPUT_COUNT; ++in) {
                TransferRequest *req = &plan->request[y][x][in];
                Spike moving;
                uint32_t enqueue_cycle = 0;
                uint32_t wait;
                if (!req->valid || !req->accepted) continue;
                if (!fifo_pop_at(&r->input[in], &moving, &enqueue_cycle)) {
                    /* This indicates an internal model error: the pre-edge head vanished. */
                    req->accepted = 0;
                    continue;
                }
                wait = cycle >= enqueue_cycle ? cycle - enqueue_cycle : 0;
                if (queue_wait_sum) *queue_wait_sum += wait;
                if (queue_wait_samples) (*queue_wait_samples)++;
                if (queue_wait_max && wait > *queue_wait_max) *queue_wait_max = wait;

                if ((Port)req->output_port == PORT_LOCAL) {
                    uint32_t latency = cycle >= moving.generation_cycle ? cycle - moving.generation_cycle : 0;
                    uint32_t bucket = moving.hop_count < HOP_HIST_BINS ? moving.hop_count : HOP_HIST_BINS - 1;
                    req->delivered = 1;
                    plan->delivered_this_cycle++;
                    if (delivered_total) (*delivered_total)++;
                    if (latency_sum) *latency_sum += latency;
                    if (latency_max && latency > *latency_max) *latency_max = latency;
                    if (hop_histogram) hop_histogram[bucket]++;
                    if (max_hops && moving.hop_count > *max_hops) *max_hops = moving.hop_count;
                } else if (port_is_directional((Port)req->output_port)) {
                    Router *neighbor = mesh_neighbor(m, x, y, (Port)req->output_port);
                    if (!neighbor || pending_count >= (sizeof(pending) / sizeof(pending[0]))) {
                        req->accepted = 0;
                        continue;
                    }
                    spike_record_hop(&moving, (uint8_t)neighbor->x, (uint8_t)neighbor->y);
                    pending[pending_count].x = neighbor->x;
                    pending[pending_count].y = neighbor->y;
                    pending[pending_count].input_port = port_opposite((Port)req->output_port);
                    pending[pending_count].output_port = (Port)req->output_port;
                    pending[pending_count].spike = moving;
                    pending_count++;
                    plan->transfers_this_cycle++;
                }
            }
        }
    }

    /* Deliver every planned link move only after every accepted source pop. */
    for (size_t i = 0; i < pending_count; ++i) {
        PendingMove *move = &pending[i];
        Router *target = &m->router[move->y][move->x];
        if (!fifo_push_at(&target->input[(int)move->input_port], &move->spike, cycle)) {
            /* Pre-edge space was reserved by evaluate; failure means a model bug. */
            /* Keep code fail-safe: never overwrite an existing FIFO entry. */
        }
    }

    /* Source injection is also edge-committed, and never routes in its birth cycle. */
    for (y = 0; y < m->height; ++y) {
        for (x = 0; x < m->width; ++x) {
            InjectionEvent *event = &plan->injection[y][x];
            Router *r = &m->router[y][x];
            if (!event->valid) continue;
            if (event->accepted) {
                if (fifo_push_at(&r->input[PORT_LOCAL], &event->spike, cycle)) {
                    r->last_inject_accepted = 1;
                } else {
                    /* Defensive path; pre-edge ready should guarantee successful push. */
                    event->accepted = 0;
                }
            }
        }
    }

    /* Evaporate stale destination/port paths, then reinforce only successful link moves. */
    pheromone_tick(&m->pheromone, m->width, m->height,
                   evaporation_period, decay_fraction);
    for (size_t i = 0; i < pending_count; ++i) {
        PendingMove *move = &pending[i];
        pheromone_deposit(&m->pheromone, move->spike.dst_x, move->spike.dst_y,
                          move->output_port, pheromone_deposit_amount, pheromone_max);
        if (pheromone_updates) (*pheromone_updates)++;
    }
}

size_t mesh_total_occupancy(const Mesh *m)
{
    int x, y;
    size_t total = 0;
    if (!m) return 0;
    for (y = 0; y < m->height; ++y)
        for (x = 0; x < m->width; ++x)
            total += router_total_occupancy(&m->router[y][x]);
    return total;
}

void mesh_occupancy_stats(const Mesh *m, uint64_t *sum, size_t *max_value,
                          size_t *congested_queues, size_t *queue_count)
{
    int x, y, p;
    uint64_t occ_sum = 0;
    size_t occ_max = 0, congested = 0, count = 0;
    if (m) {
        for (y = 0; y < m->height; ++y) {
            for (x = 0; x < m->width; ++x) {
                for (p = 0; p < INPUT_COUNT; ++p) {
                    const Fifo *q = &m->router[y][x].input[p];
                    size_t occ = fifo_occupancy(q);
                    occ_sum += occ;
                    if (occ > occ_max) occ_max = occ;
                    if (q->depth && occ * 4 >= q->depth * 3) congested++;
                    count++;
                }
            }
        }
    }
    if (sum) *sum = occ_sum;
    if (max_value) *max_value = occ_max;
    if (congested_queues) *congested_queues = congested;
    if (queue_count) *queue_count = count;
}
