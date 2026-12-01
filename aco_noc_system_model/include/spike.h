#ifndef ACO_NOC_SPIKE_H
#define ACO_NOC_SPIKE_H

#include <stdint.h>

typedef struct {
    uint32_t spike_id;
    uint8_t src_x, src_y;
    uint8_t dst_x, dst_y;
    uint8_t current_x, current_y;
    uint32_t generation_cycle;
    uint16_t hop_count;
} Spike;

void spike_init(Spike *s, uint32_t id,
                uint8_t src_x, uint8_t src_y,
                uint8_t dst_x, uint8_t dst_y,
                uint32_t generation_cycle);
void spike_record_hop(Spike *s, uint8_t new_x, uint8_t new_y);
int spike_equal(const Spike *a, const Spike *b);

#endif
