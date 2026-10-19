#include "router.h"
#include <string.h>

int router_init(Router *r, int x, int y, size_t fifo_depth)
{
    int p;
    if (!r || fifo_depth == 0 || fifo_depth > MAX_FIFO_DEPTH) return 0;
    memset(r, 0, sizeof(*r));
    r->x = x;
    r->y = y;
    r->last_selected_port = PORT_NONE;
    for (p = 0; p < INPUT_COUNT; ++p) {
        if (!fifo_init(&r->input[p], fifo_depth)) return 0;
    }
    return 1;
}

size_t router_total_occupancy(const Router *r)
{
    int p;
    size_t total = 0;
    if (!r) return 0;
    for (p = 0; p < INPUT_COUNT; ++p) total += fifo_occupancy(&r->input[p]);
    return total;
}
