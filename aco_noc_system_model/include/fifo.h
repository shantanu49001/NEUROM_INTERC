#ifndef ACO_NOC_FIFO_H
#define ACO_NOC_FIFO_H

#include "spike.h"
#include <stddef.h>
#include <stdint.h>
#include "common.h"

typedef struct {
    Spike storage[MAX_FIFO_DEPTH];
    uint32_t enqueue_cycle[MAX_FIFO_DEPTH];
    size_t depth;
    size_t head;
    size_t tail;
    size_t count;
} Fifo;

int fifo_init(Fifo *q, size_t depth);
int fifo_push_at(Fifo *q, const Spike *s, uint32_t cycle);
int fifo_pop_at(Fifo *q, Spike *out, uint32_t *enqueue_cycle);
int fifo_peek(const Fifo *q, Spike *out, uint32_t *enqueue_cycle);
int fifo_is_empty(const Fifo *q);
int fifo_is_full(const Fifo *q);
size_t fifo_occupancy(const Fifo *q);
size_t fifo_free_space(const Fifo *q);

#endif
