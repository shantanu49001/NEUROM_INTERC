/* PH-3n: floor-free reference is a negative control for the tau_min clamp. */
#include "tau_table.h"
extern void __ESBMC_assert(_Bool, const char *);
int main(void) {
    GlobalConfig c; TauTable t = {0};
    config_reset_defaults(&c); c.rho = 0.5; c.tau_min = 0.1; c.tau_max = 5.0;
    t.entry[0][PORT_EAST].tau = 0.2; t.entry[0][PORT_EAST].last_cycle = 0;
    double actual = tau_table_refresh(&t, 0, PORT_EAST, 4, &c);
    double no_floor = 0.2 * 0.5 * 0.5 * 0.5 * 0.5;
    __ESBMC_assert(actual == c.tau_min && no_floor < c.tau_min, "minimum clamp prevents floor-free decay");
    return 0;
}
