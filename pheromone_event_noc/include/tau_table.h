/* PHEROMONE TABLE INTERFACE: called by route_select.c and deposit_handler.c. */

// DONE: DECLARE PARSM AND FUNCTIONS

#ifndef TAU_TABLE_H                  /* Prevent repeated inclusion. */
#define TAU_TABLE_H                  /* Mark this header as included. */

#include "global_config.h"           /* Use rho and pheromone bounds. */


/* Initialize all destination/port entries. */
void tau_table_init(TauTable *table, const GlobalConfig *cfg);

/* Apply lazy evaporation. */
double tau_table_refresh(TauTable *table, int dest, Port port, uint64_t now, const GlobalConfig *cfg);

/* Evaporate then add. */
void tau_table_deposit(TauTable *table, int dest, Port port, uint64_t now, double reward, const GlobalConfig *cfg); 


#endif                               /* End of include guard. */
