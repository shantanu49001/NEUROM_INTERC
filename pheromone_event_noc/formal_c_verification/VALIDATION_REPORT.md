# Preparation validation report

## Source integrity

- Uploaded source archive: `pheromone_event_noc(6).zip`
- Authoritative source locations used: root `pheromone_event_noc/src/` and `pheromone_event_noc/include/`
- Copied production files: 24 (12 `.c` files and 12 `.h` files)
- Byte-for-byte comparison against uploaded archive: PASS (no mismatches)

## Harness syntax checks

The following harness/source combinations passed GCC C99 syntax-only checking with `-Wall -Wextra -Wpedantic`:

- `tau_deposit_bounds.c` + production `tau_table.c`
- `tau_refresh_bounds.c` + production `tau_table.c`
- `vc_enqueue_pop.c` + production `input_vcs.c`
- `route_west_first_progress.c` + production `route_select.c` and `tau_table.c`
- `neuron_threshold_bounds.c` + production `neuron_model.c`
- `router_backpressure_retention.c` + production `router.c`, `input_vcs.c`, `arbiter.c`, `route_select.c`, `tau_table.c`, and `output_port.c`
- `negative_vc_overflow.c` + deliberately mutated `input_vcs_no_credit_check.c`

## Not performed

- ESBMC was not available in the preparation environment, so no ESBMC proof/counterexample result is claimed.
- GCC syntax-only checks do not prove the assertions and do not replace ESBMC.
- The PowerShell runner has been authored for the user's Windows ESBMC installation but must be run on that machine.
