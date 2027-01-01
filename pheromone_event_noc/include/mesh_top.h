/* MESH INTERFACE: main.c initializes, steps, runs and destroys the network here. */

//DONE 

//DECLARE PARAMS, FUNCTIONS

#ifndef MESH_TOP_H                   /* Prevent repeated inclusion. */
#define MESH_TOP_H                   /* Mark this header as included. */

#include "global_config.h"           /* Use the global simulation settings. */

bool mesh_init(Mesh *mesh, const GlobalConfig *cfg); /* Allocate and initialize the complete mesh. */

void mesh_destroy(Mesh *mesh);        /* Free all dynamically allocated mesh memory. */

void mesh_step(Mesh *mesh, const GlobalConfig *cfg); /* Advance one simulation cycle. */

void mesh_run(Mesh *mesh, const GlobalConfig *cfg); /* Execute the requested number of cycles. */

bool mesh_set_parameter(Mesh *mesh, GlobalConfig *cfg, const char *name, double value); /* Apply a safe update between simulation cycles. */

bool mesh_schedule_transfer(Mesh *mesh, int target_router, Port input_port, const Event *event); /* Schedule one link arrival. */

bool mesh_schedule_local(Mesh *mesh, int target_router, const Event *event); /* Schedule a local event. */

void mesh_print_summary(const Mesh *mesh, const GlobalConfig *cfg); /* Print end-of-run performance. */

#endif                               /* End of include guard. */
