/* INPUT VIRTUAL CHANNEL INTERFACE: called by router.c and mesh_top.c. */
//[DONE]

//DECLARE PARMS AND FUNCTION NAMES.
#ifndef INPUT_VCS_H                 /* Prevent repeated inclusion. */
#define INPUT_VCS_H                 /* Mark this header as included. */

#include "global_config.h"          /* Use configured VC depths. */

void input_vcs_init(InputVCs *vcs, const GlobalConfig *cfg); /* Create all class/port VCs. */

bool input_vcs_has_space(const InputVCs *vcs, EventType type, Port input_port); /* Check credits. */

bool input_vcs_enqueue(InputVCs *vcs, EventType type, Port input_port, const Event *event); /* Insert. */

QueueItem *input_vcs_peek(InputVCs *vcs, EventType type, Port input_port); /* Read oldest event. */

void input_vcs_pop(InputVCs *vcs, EventType type, Port input_port); /* Remove oldest event. */

void input_vcs_age_all(InputVCs *vcs, const GlobalConfig *cfg); /* Age every waiting event. */

uint32_t input_vcs_occupancy(const InputVCs *vcs); /* Count all events in this router. */

uint32_t input_vcs_max_one_vc(const InputVCs *vcs); /* Find largest neighbour-input VC occupancy. */

uint32_t input_vcs_max_local(const InputVCs *vcs); /* Find largest local injection VC occupancy. */

#endif                              /* End of include guard. */
