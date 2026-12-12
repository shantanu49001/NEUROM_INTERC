/* ARBITER INTERFACE: called by router.c after reading input VC heads. */

//[done]

//just declare variables and functions in this interface.

#ifndef ARBITER_H                    /* Prevent repeated inclusion. */
#define ARBITER_H                    /* Mark this header as included. */


#include "global_config.h"           /* Use priority and aging settings. */

void arbiter_prepare_scores(Router *router, const GlobalConfig *cfg); /* Calculate priority-plus-age for each VC head. */

void arbiter_select_outputs(Router *router, ArbiterWinner winners[OUTPUT_PORT_COUNT]); /* Select one winner per output. */

#endif                               /* End of include guard. */
