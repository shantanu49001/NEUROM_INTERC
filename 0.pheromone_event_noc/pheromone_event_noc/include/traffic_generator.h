/* TRAFFIC-GENERATOR INTERFACE: mesh_top.c calls one traffic step per cycle. */

//DONE: DEACRE VARS AND FUNCTION DEFINITIONS

#ifndef TRAFFIC_GENERATOR_H         /* Prevent repeated inclusion. */
#define TRAFFIC_GENERATOR_H         /* Mark this header as included. */

#include "global_config.h"          /* Use traffic rates and mesh dimensions. */

/* Generate this cycle's events. */
void traffic_generator_tick(Mesh *mesh, const GlobalConfig *cfg); 

#endif                              /* End of include guard. */
