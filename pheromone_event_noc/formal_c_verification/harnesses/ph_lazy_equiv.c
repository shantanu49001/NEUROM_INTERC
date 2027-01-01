/* PH-3: production lazy refresh equals repeated one-cycle evaporation. */
#include "tau_table.h"
extern unsigned int nondet_uint(void);
extern void __ESBMC_assume(_Bool);
extern void __ESBMC_assert(_Bool, const char *);
int main(void) {
    GlobalConfig c; TauTable t = {0}; unsigned int n = nondet_uint();
    double reference = 3.75; unsigned int i;
    config_reset_defaults(&c); c.rho = 0.125; c.tau_min = 0.000001; c.tau_max = 10.0;
    __ESBMC_assume(n >= 1 && n <= 8);
    t.entry[2][PORT_SOUTH].tau = reference; t.entry[2][PORT_SOUTH].last_cycle = 0;
    for (i=0; i<n; ++i) reference *= (1.0-c.rho);
    double lazy = tau_table_refresh(&t, 2, PORT_SOUTH, n, &c);
    __ESBMC_assert(lazy-reference < 1e-9 && reference-lazy < 1e-9, "lazy and per-cycle evaporation agree");
    return 0;
}
