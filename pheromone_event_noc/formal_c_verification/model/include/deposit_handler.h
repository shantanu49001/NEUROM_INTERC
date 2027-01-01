/* DEPOSIT-HANDLER INTERFACE: called on destination delivery and backward arrival. */

//[DONE]

//JUST DECLARE THE PARAMS AND FUNCTIONS 

#ifndef DEPOSIT_HANDLER_H            /* Prevent repeated inclusion. */
#define DEPOSIT_HANDLER_H            /* Mark this header as included. */

#include "global_config.h"           /* Use reward settings and pheromone limits. */

bool deposit_handler_on_receive(Router *router, Event *event, uint64_t now, const GlobalConfig *cfg, MeshMetrics *metrics); /* Apply one backward update. */


bool deposit_handler_create(Mesh *mesh, Router *router, const Event *spike, uint64_t now); /* Create a backward event. */

#endif                               /* End of include guard. */
