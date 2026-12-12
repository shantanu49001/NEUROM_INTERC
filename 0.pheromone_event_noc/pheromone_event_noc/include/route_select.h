/* ROUTE-SELECTION INTERFACE: called by router.c; reads local pheromone values. */

//DONE: DECLARE FUNCTIONS AMD PARAS

#ifndef ROUTE_SELECT_H               /* Prevent repeated inclusion. */
#define ROUTE_SELECT_H               /* Mark this header as included. */

#include "global_config.h"           /* Use alpha, beta and mesh dimensions. */
/* Choose one port. */
bool route_select_choose(Router *router, QueueItem *item, const GlobalConfig *cfg, uint64_t now, uint32_t *rng_state);

/* Find adjacent router. */
int route_neighbor_id(const Router *router, Port port, const GlobalConfig *cfg);

/* Return the opposite compass direction. */
Port port_opposite(Port port);       

#endif                               /* End of include guard. */
