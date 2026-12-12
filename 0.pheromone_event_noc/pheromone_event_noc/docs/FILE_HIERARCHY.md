# C Model File Hierarchy and Call Flow

This guide explains the purpose of every source file and which file calls it. The C model is organized to match the router architecture in Figure 1 (page 5) of the research document.

## 1. Project tree

```text
pheromone_event_noc/
|
|-- include/                  Header files: shared data and module interfaces.
|   |-- noc_types.h           Enums and structures used by the whole model.
|   |-- global_config.h       Runtime-editable global configuration structure/API.
|   |-- traffic_generator.h   Traffic generator interface.
|   |-- input_vcs.h           Input virtual-channel interface.
|   |-- arbiter.h              Priority/aging arbiter interface.
|   |-- route_select.h         Pheromone route-selection interface.
|   |-- output_port.h          Forwarding/egress interface.
|   |-- deposit_handler.h      Backward-deposit interface.
|   |-- tau_table.h            Router-local pheromone-table interface.
|   |-- router.h               Individual-router interface.
|   |-- mesh_top.h             Complete-mesh interface.
|   `-- neuron_model.h         Separate per-neuron Vth helper interface.
|
|-- src/                      C implementation files.
|   |-- global_config.c        Defaults, validation and runtime parameter updates.
|   |-- traffic_generator.c    Creates single/uniform/hotspot/bursty/moving-hotspot events.
|   |-- input_vcs.c            Stores and retrieves events in priority VCs.
|   |-- arbiter.c              Calculates priority-plus-age scores and grants outputs.
|   |-- route_select.c         Filters legal ports and samples using pheromone.
|   |-- output_port.c          Sends events or delivers them at local egress.
|   |-- deposit_handler.c      Creates and processes backward deposit events.
|   |-- tau_table.c             Stores pheromone and performs lazy evaporation.
|   |-- router.c                Coordinates the blocks inside one router.
|   |-- mesh_top.c              Connects routers and advances the global simulation.
|   |-- neuron_model.c          Implements the separate per-neuron threshold rule.
|   `-- main.c                  Parses options, starts runs, sweeps and writes CSV.
|
|-- tests/
|   `-- test_model.c            Independent module and small system tests.
|
|-- results/                    CSV files and verification logs produced by runs.
|-- docs/                       Project guides.
|-- Makefile                    GCC build and test commands.
|-- run_tests.sh                Clean build and run the tests.
`-- run_all_sweeps.sh           Build and execute all sweep groups.
```

## 2. Exact router hierarchy

The router hierarchy mirrors Figure 1 in the research document:

```text
                       mesh_top.c
                           |
                      router.c (one
                     instance per node)
                           |
       +-------------------+-------------------+
       |                   |                   |
   input_vcs.c          arbiter.c          route_select.c
       |                   |                   |
       +-------------------+-------------------+
                           |
                     output_port.c
                           |
                next router / local egress

   Backward deposit arrival
             |
      deposit_handler.c
             |
        tau_table.c
             |
      route_select.c reads the updated local tau values
```

More precisely, `router.c` does the following for one router in one cycle:

1. Calls `arbiter_prepare_scores()` to calculate `base_priority + AGE_STEP * waiting_age` for the head event in every non-empty VC.
2. Reads the head event from each non-empty VC using `input_vcs.c`.
3. Calls `route_select_choose()` to assign a legal route to each head event. Route selection reads/refreshes the router's local table through `tau_table.c`.
4. Calls `arbiter_select_outputs()` to grant at most one event to each output port.
5. Calls `output_port_send()` for each output winner.
6. Removes an event from its source VC only if forwarding or local delivery succeeds. If a downstream VC is full, the event remains stored.

`router_receive()` handles arrivals. A backward deposit updates the current router's local pheromone table through `deposit_handler.c`, then continues through the appropriate DEPOSIT VC until its recorded reverse path is complete.

## 3. File purpose and caller table

| File | Purpose | Who calls it / what it calls |
|---|---|---|
| `noc_types.h` | Shared `EventType`, `Port`, `TrafficPattern`, `Event`, `VirtualChannel`, `Router`, `Mesh` and metric structures. | Included by module headers. It contains definitions, not executable logic. |
| `global_config.h/.c` | Owns `GlobalConfig`, defaults, validation, printing and supported run-time updates. | `main.c` initializes it; `mesh_top.c` and router modules read it. |
| `traffic_generator.h/.c` | Generates typed events for the selected traffic pattern. | `mesh_top.c` calls it once per simulation cycle; it attempts insertion into the source router's local VC. |
| `input_vcs.h/.c` | Implements bounded VCs indexed by event class and input port. | `router.c` inserts/peeks/ages/removes; `mesh_top.c` checks downstream VC credit. |
| `arbiter.h/.c` | Calculates priority-plus-age scores and selects one winner per output. | Called by `router.c`. |
| `route_select.h/.c` | Applies west-first minimal candidates, beta eligibility and probability proportional to `tau^alpha`. | Called by `router.c`; reads local pheromone using `tau_table.c`. |
| `output_port.h/.c` | Checks downstream space, schedules a next-cycle transfer, or performs local delivery. | Called by `router.c`; uses `mesh_top.c` to schedule transfers and `deposit_handler.c` to create a deposit. |
| `deposit_handler.h/.c` | Creates a backward deposit at the destination and updates one router's entry when the deposit arrives. | Called by `output_port.c` on spike delivery and by `router.c` on deposit arrival; updates `tau_table.c`. |
| `tau_table.h/.c` | Stores `tau[destination][port]` and `last_cycle`; applies lazy decay and bounded deposit. | Called by `route_select.c` and `deposit_handler.c`. |
| `router.h/.c` | Coordinates all router blocks and represents one router instance. | `mesh_top.c` calls it once per router per cycle. |
| `mesh_top.h/.c` | Creates routers, delivers pending arrivals, advances cycles, samples occupancy and collects metrics. | Called by `main.c`; calls `traffic_generator.c` and `router.c`. |
| `neuron_model.h/.c` | Implements per-neuron homeostatic Vth as a separate helper. | Called by its own tests or a future neuron model. It is not part of router arbitration/routing. |
| `main.c` | Command-line interface, single-run execution, sweeps and CSV reporting. | Program entry point; calls config and mesh functions. |
| `tests/test_model.c` | Tests each important module and a complete small mesh. | Built as a separate executable; not part of the simulated hardware hierarchy. |

## 4. Global configuration: what can be edited

`GlobalConfig` is declared in `include/global_config.h`; its defaults and validation are implemented in `src/global_config.c`. Keeping these values outside the router modules means one experiment can change them without editing route/arbiter source code.

### Editable routing/learning settings

| Name accepted by `config_set_value()` / `mesh_set_parameter()` | Meaning | Live update note |
|---|---|---|
| `alpha` | Pheromone exponent | Used by the next route decision. |
| `beta` | Relative eligibility factor, `0 < beta <= 1` | Used by the next route decision. |
| `rho` | Lazy evaporation loss per elapsed cycle | `mesh_set_parameter()` first refreshes all entries using the old rho. |
| `q` | Reward numerator in `Q / latency` | Used for deposits generated after the update. |
| `tau_min` | Lower pheromone clamp | Existing table entries are refreshed and then clamped. |
| `tau_max` | Upper pheromone clamp | Existing table entries are refreshed and then clamped. |
| `age_step` | Priority score increase per waiting cycle | Used by the next arbitration. |
| `max_event_age` | Saturation limit for event waiting age | Used by subsequent queue aging. |
| `urgent_reward_scale` | Optional urgent-event reward extension | Project extension; set to 1.0 to use the PDF's unscaled reward. |
| `normal_reward_scale` | Normal-event reward scale | Used for later deposit creation. |
| `injection_rate` | Source event-generation probability | Used by subsequent traffic-generation cycles. |
| `urgent_fraction` | Fraction of generated events marked urgent | Used by subsequent traffic-generation cycles. |
| `bulk_fraction` | Fraction of generated events marked BULK | Used by subsequent traffic-generation cycles. |
| `burst_on_rate` | Active-period burst injection probability | Used by subsequent bursty cycles. |
| `burst_off_rate` | Quiet-period injection probability | Used by subsequent bursty cycles. |
| `theta_plus` | Neuron threshold increment after firing | Used by subsequent neuron updates. |
| `rho_th` | Neuron threshold lazy-decay rate | Used by subsequent neuron refreshes. |
| `vth_base` | Base threshold for newly initialized neuron states | Existing neuron states keep their own stored base value. |

`tau_initial` changes the value used when a new mesh is initialized; it does not overwrite every already-learned entry during a live run.

### Settings that require a new mesh/run

Mesh width/height and physical VC depths determine allocated storage and router topology. Change these between experiments, then call `mesh_init()` again. The sweep code copies the baseline `GlobalConfig` into each case and initializes a fresh mesh, so learned pheromone and queues do not leak from one case to the next.

### How to apply an update between cycles

A simulation controller can call `mesh_step()` one cycle at a time and use `mesh_set_parameter()` between calls. Do not change `rho` by directly editing the struct while a mesh is running: use `mesh_set_parameter()` so each table entry first receives the decay owed under the old rho.

## 5. Parameters that mean different things

- `alpha` is the exponent in `tau^alpha`.
- `beta` is the relative pheromone eligibility factor. It is not a free-space weight and must satisfy `0 < beta <= 1`.
- Free space is not added to the route score in this PDF-based model. Queue space is used for credit/backpressure.
- `rho` is per-cycle lazy evaporation. There is no `EVAP_PERIOD` in this version.
- `Q` is the reward numerator in `delta = Q / latency`. There is no separate fixed DEPOSIT gain in the PDF's base algorithm.
- `Vth` is a per-neuron firing threshold. It is not router queue occupancy or buffer depth.

## 6. Per-cycle call order

`mesh_step()` performs the following operations:

1. Deliver transfers that were scheduled in the previous cycle.
2. Generate new source events.
3. Process each router: score waiting events, select routes, arbitrate outputs and attempt transfers.
4. Sample occupancy metrics.
5. Increase the local waiting age of events that remain queued.
6. Increment the global cycle counter.

This ordering means a successfully forwarded event arrives at the next router on the following cycle. A blocked event remains at its current router and continues to age.

## 7. Tests

`tests/test_model.c` covers configuration validation/runtime updates, input VCs, priority aging, lazy evaporation, probabilistic route selection, west-first candidate restrictions, backward deposits, neuron Vth helper, urgent reward extension, downstream credit/backpressure, live rho update and the complete 3x3 single-spike/backward-deposit path. Run `make test` to execute all checks.
