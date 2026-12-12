/* ROUTER INTERFACE: mesh_top.c calls these functions for every router. */

//DONE: DECLRE PARMS AND FUCTIONS 

#ifndef ROUTER_H                     /* Prevent repeated inclusion. */
#define ROUTER_H                     /* Mark this header as included. */

#include "global_config.h"           /* Include configuration and the shared Router definition. */

/* Initialize one router. */
void router_init(Router *router, int id, const GlobalConfig *cfg);

/* Accept an arrival. */
void router_receive(Router *router, Port in_port, Event *event, uint64_t now, const GlobalConfig *cfg, MeshMetrics *metrics);

/* Update waiting age. */
void router_age_queues(Router *router, const GlobalConfig *cfg);

/* Run route, arbitration and output. */
void router_process(Router *router, Mesh *mesh, const GlobalConfig *cfg); 

#endif                               /* End of include guard. */
