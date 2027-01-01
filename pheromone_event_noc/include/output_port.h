/* OUTPUT-PORT INTERFACE: called by router.c after arbitration. */

//DONE: DECLARE FUCNTIONS JUST

#ifndef OUTPUT_PORT_H                /* Prevent repeated inclusion. */
#define OUTPUT_PORT_H                /* Mark this header as included. */

#include "global_config.h"           /* Use mesh settings and event definitions. */

bool output_port_send(Mesh *mesh, Router *router, Event *event, Port out_port, int target_router); /* Transfer or deliver an event. */

#endif                               /* End of include guard. */
