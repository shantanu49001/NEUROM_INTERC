#include "fifo.h"
#include <string.h>

int fifo_init(Fifo *q, size_t depth)
{
    if (!q || depth == 0 || depth > MAX_FIFO_DEPTH) return 0;
    memset(q, 0, sizeof(*q));
    q->depth = depth;
    return 1;
}

int fifo_push_at(Fifo *q, const Spike *s, uint32_t cycle)
{
    if (!q || !s || q->depth == 0 || q->count >= q->depth) return 0;
    q->storage[q->tail] = *s;
    q->enqueue_cycle[q->tail] = cycle;
    q->tail = (q->tail + 1U) % q->depth;
    q->count++;
    return 1;
}

int fifo_pop_at(Fifo *q, Spike *out, uint32_t *enqueue_cycle)
{
    if (!q || !out || q->depth == 0 || q->count == 0) return 0;
    *out = q->storage[q->head];
    if (enqueue_cycle) *enqueue_cycle = q->enqueue_cycle[q->head];
    q->head = (q->head + 1U) % q->depth;
    q->count--;
    return 1;
}

int fifo_peek(const Fifo *q, Spike *out, uint32_t *enqueue_cycle)
{
    if (!q || !out || q->depth == 0 || q->count == 0) return 0;
    *out = q->storage[q->head];
    if (enqueue_cycle) *enqueue_cycle = q->enqueue_cycle[q->head];
    return 1;
}

int fifo_is_empty(const Fifo *q)
{
    return !q || q->count == 0;
}

int fifo_is_full(const Fifo *q)
{
    return !q || q->depth == 0 || q->count >= q->depth;
}

size_t fifo_occupancy(const Fifo *q)
{
    return q ? q->count : 0;
}

size_t fifo_free_space(const Fifo *q)
{
    return (q && q->depth >= q->count) ? q->depth - q->count : 0;
}
