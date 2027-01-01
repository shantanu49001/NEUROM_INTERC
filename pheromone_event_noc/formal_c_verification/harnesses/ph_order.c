/* PH-2: production deposit is evaporation-then-deposit; reverse order differs. */
#include <assert.h>
#include "tau_table.h"
extern void __ESBMC_assert(_Bool, const char *);
int main(void) {
    GlobalConfig c; TauTable t = {0};
    config_reset_defaults(&c); c.rho = 0.20; c.tau_min = 0.01; c.tau_max = 10.0;
    t.entry[1][PORT_EAST].tau = 2.0;
    t.entry[1][PORT_EAST].last_cycle = 0;
    tau_table_deposit(&t, 1, PORT_EAST, 2, 1.0, &c);
    double production_order = t.entry[1][PORT_EAST].tau;
    double reverse_order = (2.0 + 1.0) * (1.0-c.rho) * (1.0-c.rho);
    __ESBMC_assert(production_order > reverse_order, "evaporate-then-deposit must differ from deposit-then-evaporate");
    __ESBMC_assert(production_order > 2.27 && production_order < 2.29, "production order numeric result");
    return 0;
}
