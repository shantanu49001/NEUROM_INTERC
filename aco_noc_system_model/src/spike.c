#include "spike.h"
#include <limits.h>

void spike_init(Spike *s, uint32_t id,
                uint8_t src_x, uint8_t src_y,
                uint8_t dst_x, uint8_t dst_y,
                uint32_t generation_cycle)
{
    if (!s) return;
    s->spike_id = id;
    s->src_x = src_x;
    s->src_y = src_y;
    s->dst_x = dst_x;
    s->dst_y = dst_y;
    s->current_x = src_x;
    s->current_y = src_y;
    s->generation_cycle = generation_cycle;
    s->hop_count = 0;
}

void spike_record_hop(Spike *s, uint8_t new_x, uint8_t new_y)
{
    if (!s) return;
    s->current_x = new_x;
    s->current_y = new_y;
    if (s->hop_count < UINT16_MAX) s->hop_count++;
}

int spike_equal(const Spike *a, const Spike *b)
{
    if (!a || !b) return 0;
    return a->spike_id == b->spike_id &&
           a->src_x == b->src_x && a->src_y == b->src_y &&
           a->dst_x == b->dst_x && a->dst_y == b->dst_y &&
           a->current_x == b->current_x && a->current_y == b->current_y &&
           a->generation_cycle == b->generation_cycle &&
           a->hop_count == b->hop_count;
}
