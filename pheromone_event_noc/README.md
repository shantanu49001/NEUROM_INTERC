# Pheromone-based event routing in neuromorphic meshes — C reference model

## 1. Purpose of this project

This C99 program is the software reference model for the architecture in the supplied research document, **“Pheromone-based event routing in neuromorphic meshes.”** The C hierarchy is intentionally organized to match the router diagram on page 5 so that the same boundaries can later be used for Verilog RTL.

The model has two event directions:

- **Forward events:** `SPIKE_URGENT`, `SPIKE`, and `BULK` travel from a source router to a destination router.
- **Backward events:** `DEPOSIT` travels back along the recorded forward path and reinforces the pheromone entry used at each router.

The central design rule is that long-lived learning state belongs to a router. A spike carries its message and path history; each router keeps its own pheromone table.

## 2. Important interpretation choices from the research document

This version follows the newly supplied PDF rather than the earlier simplified additive-score model.

| Item | Meaning used in this C model |
|---|---|
| Input storage | Priority-class virtual channels (VCs), with a separate VC for each event class and input port |
| Event classes | `DEPOSIT`, `SPIKE_URGENT`, `SPIKE`, `BULK` |
| Base priorities | 4, 3, 2, 1 respectively |
| Arbitration | `base_priority + AGE_STEP * waiting_age`, independently per output port |
| Alpha | Pheromone exponent in the route probability formula |
| Beta | Relative pheromone eligibility threshold; `0 < beta <= 1` |
| Route choice | Probability proportional to `tau^alpha` among allowed ports that pass the beta threshold |
| Pheromone state | `tau[destination][output_port]` stored locally in every router |
| Deposit reward | `Q / end_to_end_latency` |
| Evaporation | Lazy per-entry update using `rho` and a last-refresh timestamp |
| Update order | Evaporate up to the current cycle, then add the deposit |
| Main buffering design | Buffered virtual channels with downstream credit/backpressure; no deflection routing in this version |

### Distinctions from the earlier prototype

- This version uses **priority VCs**, as specified in the new PDF. It does not use the earlier standalone CAM queue as the main event storage.
- `alpha` is not a linear pheromone weight. It is the exponent in `tau^alpha`.
- `beta` is not a free-space weight. It filters ports using `tau >= beta * best_tau`.
- Free-space is not included in the route score in this version. Buffer occupancy matters through VC capacity and backpressure.
- `Vth` is a **per-neuron firing threshold**, not a router queue-depth threshold. `neuron_model.c` implements the document's homeostatic threshold update as a separate helper. It is not used as a routing-congestion detector.
- The document uses a reward `Q / latency`, not a separate fixed `DEPOSIT` gain. `Q` is the configurable reward numerator.
- Evaporation is lazy, so there is no `EVAP_PERIOD` in this implementation. `rho` is the fractional loss per elapsed cycle.
- Probabilistic route selection is used. The model does not select the largest additive `alpha*tau + beta*free_space` score.

The configurable urgent reward multiplier (`urgent_reward_scale`, default 1.5) is an **additional project extension** requested for the urgent-spike experiment. The PDF defines urgent priority, but does not prescribe this reward multiplier. Set it to 1.0 to use the same `Q/latency` reward for normal and urgent spikes.

## 3. File hierarchy — what each file does and who calls it

```text
pheromone_event_noc/
|
|-- include/
|   |-- noc_types.h
|   |-- global_config.h
|   |-- input_vcs.h
|   |-- arbiter.h
|   |-- route_select.h
|   |-- output_port.h
|   |-- deposit_handler.h
|   |-- tau_table.h
|   |-- router.h
|   |-- mesh_top.h
|   |-- traffic_generator.h
|   `-- neuron_model.h
|
|-- src/
|   |-- global_config.c
|   |-- traffic_generator.c
|   |-- input_vcs.c
|   |-- arbiter.c
|   |-- route_select.c
|   |-- output_port.c
|   |-- deposit_handler.c
|   |-- tau_table.c
|   |-- router.c
|   |-- mesh_top.c
|   |-- neuron_model.c
|   `-- main.c
|
|-- tests/
|   `-- test_model.c
|
|-- results/
|   `-- CSV files and simulation logs
|
|-- formal_esbmc/
|   |-- validity/       C validity harnesses
|   |-- induction/      C k-induction harnesses
|   |-- bmc/            bounded C model-checking harnesses
|   |-- deadlock/       west-first channel-rank certificate
|   |-- negative_controls/ optional expected-failure probes
|   |-- scripts/        Windows PowerShell runners
|   `-- README.md       ESBMC setup, scope and result interpretation
|
|-- docs/
|   `-- FILE_HIERARCHY.md
|
|-- Makefile
|-- run_tests.sh
`-- run_all_sweeps.sh
```

### Shared definitions

| File | Purpose | Used/called by |
|---|---|---|
| `include/noc_types.h` | Shared enums and structures: ports, event types, event packets, VCs, router, tau table, mesh and metrics | Included by all module headers |
| `include/global_config.h` | Defines the `GlobalConfig` structure and configuration API | `main.c`, `mesh_top.c`, and all modules that use run settings |
| `src/global_config.c` | Owns `g_cfg`, default values, validation, printing and safe parameter updates | Called by `main.c`; the update API can also be called by a run-time controller |

### The exact router hierarchy from the PDF

| Router block in the PDF | C file | Purpose | Main caller / dependency |
|---|---|---|---|
| Input VCs | `input_vcs.c` | One bounded circular queue for every event class and input port; supports enqueue, peek, pop, age and occupancy | Called by `router.c` and `mesh_top.c` |
| Arbiter | `arbiter.c` | Calculates priority-plus-age scores and selects one winner per output port | Called by `router.c` |
| Route select | `route_select.c` | Builds legal minimal west-first directions, refreshes tau, applies beta eligibility and samples using `tau^alpha` | Called by `router.c`; reads `tau_table.c` |
| Output port | `output_port.c` | Delivers locally or schedules one next-hop event; checks downstream VC space before forwarding | Called by `router.c`; uses `mesh_top.c` and `deposit_handler.c` |
| Deposit handler | `deposit_handler.c` | Creates backward deposits at destinations and applies a deposit when it reaches a router on the recorded path | Called by `output_port.c` and `router.c`; updates `tau_table.c` |
| Tau table | `tau_table.c` | Stores `tau[destination][port]` and `t_last`; applies lazy evaporation and bounded reinforcement | Called by `route_select.c` and `deposit_handler.c` |
| Router coordinator | `router.c` | Connects the six router blocks and runs one router's work for a cycle | Called by `mesh_top.c` |
| Complete mesh | `mesh_top.c` | Instantiates routers, schedules next-cycle arrivals, advances cycles and collects metrics | Called by `main.c` |

### Other supporting files

- `src/traffic_generator.c` creates the five requested traffic patterns and injects typed events into source routers.
- `src/neuron_model.c` is separate from the router hierarchy. It models the PDF's per-neuron homeostatic threshold rule: lazy decay toward `Vth_base`, then `theta_plus` after a firing event.
- `src/main.c` parses command-line options, executes one run or parameter sweeps, and writes CSV files.
- `tests/test_model.c` contains independent module checks and small integration tests.

## 4. How a router works in one cycle

The module boundaries match the PDF's blocks. In the C implementation, route selection first calculates the preferred output request for each non-empty VC head; the arbiter then resolves collisions independently for each output. The arbiter also prepares the priority-plus-age score before route selection.

1. `input_vcs.c` provides the oldest event from each non-empty event-class/input-port VC.
2. `arbiter.c` calculates `base_priority + AGE_STEP * waiting_age` for those VC heads.
3. `route_select.c` selects a legal output for each head. A selected port is held while the event waits for downstream credit, so a blocked event does not randomly change direction every cycle.
4. `arbiter.c` selects the highest-score request for each output port. One router can use different output ports in the same cycle, but each output carries at most one event per cycle.
5. `output_port.c` checks the target router's corresponding input VC. If it has space, the event is scheduled to arrive next cycle and removed from the source VC. If it is full, the event remains queued and the blocked counter increases.
6. When a spike reaches its destination, `deposit_handler.c` creates a backward `DEPOSIT` event with reward `Q / latency`.
7. The deposit retraces the recorded path. When it reaches each router that forwarded the original spike, `deposit_handler.c` updates exactly `tau[original_destination][forward_port]` in that router's `tau_table.c`.

## 5. Route selection equations

For one event with destination `d`, first construct the deadlock-safe minimal allowed output set `P`.

The implemented west-first rule is:

- If the destination is west of the current router, only WEST is allowed until the x-coordinate is corrected.
- Otherwise, minimal EAST and/or NORTH/SOUTH directions that reduce Manhattan distance are allowed.
- If the destination is the current router, the event is sent to LOCAL egress.
- If the event reaches `HOP_LIMIT`, the model uses deterministic minimal X-first routing as the fallback described in the PDF.

Each allowed tau entry is lazily refreshed. Then:

```text
best_tau = maximum tau over allowed ports
theta    = beta * best_tau
eligible = ports whose tau is at least theta
weight   = tau raised to alpha
P(port)  = weight(port) / sum(weight over eligible ports)
```

The best port always qualifies for `0 < beta <= 1`, so the eligible set cannot be empty unless the route itself is invalid.

## 6. Pheromone update and lazy evaporation

Each router owns its own table:

```text
tau[destination][NORTH]
tau[destination][SOUTH]
tau[destination][EAST]
tau[destination][WEST]
```

Each entry stores both its current `tau` and `last_cycle`.

When a table entry is read or updated at `now`:

```text
tau = max(tau_min, tau * (1 - rho)^(now - last_cycle))
last_cycle = now
```

When a backward deposit reaches the router:

```text
refresh tau first
tau = min(tau_max, tau + deposit_reward)
last_cycle = now
```

This follows the document's **evaporate first, then deposit** order. A deposit only changes the destination/port pair that the original spike used at that router.

The reward is:

```text
delta = Q / end_to_end_latency
```

The optional urgent-event extension multiplies this reward by `urgent_reward_scale`. It is not part of the base equation in the PDF.

## 7. Global constants and run-time editing

`src/global_config.c` is the separate global-constants file. It initializes the `GlobalConfig` structure to defaults. `main.c` copies those defaults, applies command-line overrides and passes the active configuration to the mesh and routers.

Defaults include:

| Parameter | Default | Meaning |
|---|---:|---|
| Mesh | 3 x 3 | Number of routers |
| VC depth | 4 | Slots in each neighbour input VC (the PDF's example) |
| Local injection depth | 8 | Slots in each local-core injection VC |
| `rho` | 0.05 | Pheromone loss per elapsed cycle |
| `tau_min` | 0.10 | Minimum pheromone |
| `tau_max` | 5.0 | Maximum pheromone |
| `tau_initial` | 1.0 | Initial value of every destination/port entry |
| `alpha` | 1.0 | Pheromone exponent |
| `beta` | 0.5 | Relative eligibility threshold |
| `Q` | 10.0 | Reward numerator in `Q / latency` |
| `AGE_STEP` | 0.5 | Priority score increase per waiting cycle |
| `HOP_LIMIT` | 64 | Deterministic-routing fallback limit |
| Priority table | 4, 3, 2, 1 | DEPOSIT, URGENT, SPIKE, BULK |

`config_set_value()` updates supported settings such as alpha, beta, rho, Q, tau bounds, age step, event-age limit, traffic mix/rates, reward scales and neuron threshold parameters. For an active simulation, call `mesh_set_parameter()` between `mesh_step()` calls. For changes to `rho`, `tau_min` or `tau_max`, that function first refreshes every router's tau entries using the old settings, then applies the new value; changing rho without this refresh would misinterpret the elapsed lazy-decay interval.

`tau_initial` is used when a new mesh is initialized; it does not overwrite pheromone entries that have already learned values. `vth_base` is used when a neuron state is initialized; an already-created neuron stores its own base threshold.

Mesh dimensions and physical VC depths determine allocated state. Change these between runs, then initialize a new mesh. Do not resize them in the middle of a running mesh.

Each independent experiment creates a fresh mesh and initializes every router's tau table again. Sweep cases copy the same baseline `GlobalConfig`, so settings from one case do not leak into the next. See `docs/FILE_HIERARCHY.md` for the complete file-by-file call map and runtime-editing table.

## 8. Neuron Vth is separate from router buffering

The PDF places `Vth` in the neuron, not in the spike or router queue. `neuron_model.c` implements the homeostatic Rule A helper:

- On firing: `Vth += theta_plus`.
- When refreshed: decay the excess threshold toward `Vth_base` using `rho_th`.
- Clamp to `[Vth_min, Vth_max]`.

This helper is unit-tested, but synthetic network traffic is currently generated by `traffic_generator.c`; the C performance model does not yet simulate membrane potential, synaptic weights or full neuron firing dynamics. Therefore a neuron Vth sweep is not reported as a router-buffer or routing-performance sweep.

## 9. Build and run

### Requirements

- GCC with C99 support.
- `make` is optional; direct GCC commands are provided below.
- The program links the standard math library (`-lm`) for `pow()`.

### Linux / macOS / Git Bash

From the project root:

```bash
make clean
make
make test
```

Run one 3x3 spike and deposit example:

```bash
./pheromone_noc --traffic single --mesh 3x3 --cycles 100 --seed 1
```

Run uniform traffic:

```bash
./pheromone_noc --traffic uniform --mesh 3x3 --cycles 10000 --injection-rate 0.10 --seed 7
```

### Windows PowerShell with MinGW GCC

Build the simulator:

```powershell
gcc -std=c99 -O2 -Wall -Wextra -Wpedantic -Iinclude src/global_config.c src/input_vcs.c src/arbiter.c src/tau_table.c src/route_select.c src/output_port.c src/deposit_handler.c src/neuron_model.c src/router.c src/mesh_top.c src/traffic_generator.c src/main.c -lm -o pheromone_noc.exe
```

Build and run the independent tests:

```powershell
gcc -std=c99 -O2 -Wall -Wextra -Wpedantic -Iinclude src/global_config.c src/input_vcs.c src/arbiter.c src/tau_table.c src/route_select.c src/output_port.c src/deposit_handler.c src/neuron_model.c src/router.c src/mesh_top.c src/traffic_generator.c tests/test_model.c -lm -o test_model.exe
.\test_model.exe
```

Show all command-line options:

```powershell
.\pheromone_noc.exe --help
```

### ESBMC formal verification

The direct-C ESBMC add-on is in `formal_esbmc/`. It runs harnesses against
production C functions and separates validity, k-induction, bounded model
checking, and deadlock ranking. Read `formal_esbmc/README.md` for the exact
properties, bounds, assumptions, and limitations. With ESBMC installed and
available on `PATH`, run from the project root:

```powershell
esbmc --version
.\formal_esbmc\run_all.ps1
```

To use a specific executable path:

```powershell
.\formal_esbmc\run_all.ps1 -Esbmc "C:\Tools\ESBMC\esbmc.exe"
```

The separate malformed-deposit-path negative control is intentionally not
part of the normal suite:

```powershell
.\formal_esbmc\scripts\run_negative_control.ps1
```

## 10. Experiment sweeps

Run an experiment group from the project root. Output is written to `results/`.

```bash
./pheromone_noc --traffic-sweep --cycles 3000
./pheromone_noc --buffer-sweep --cycles 3000
./pheromone_noc --network-sweep --cycles 3000
./pheromone_noc --config-sweep --cycles 3000
```

Run all experiment groups:

```bash
./pheromone_noc --all-sweeps --cycles 3000 --seed 1
```

The experiment grids are:

| Sweep | Values |
|---|---|
| Traffic | single, uniform, hotspot, bursty, moving_hotspot |
| Buffer depth | 2, 4, 8, 16 slots per neighbour VC |
| Network | 2x2, 3x3, 4x4, 5x5 |
| Alpha | 0, 0.5, 1, 2, 3 |
| Beta | 0.3, 0.5, 0.7, 0.9, 1.0 |
| Rho | 0.02, 0.05, 0.10, 0.20, 0.30 |
| Q reward | 2, 5, 10, 15, 20 |

The beta grid stays within the document's `0 < beta <= 1` definition. Q values are exploratory sweep points; Q=10 is the worked-example default. There is no separate DEPOSIT gain or EVAP_PERIOD sweep in the lazy-evaporation model.

## 11. CSV result files and metrics

| Result file | Contents |
|---|---|
| `results/traffic_sweep.csv` | Five traffic-pattern cases |
| `results/buffer_sweep.csv` | Four virtual-channel depths at baseline load |
| `results/high_load_buffer_sweep.csv` | Four virtual-channel depths at an intentionally high injection rate (0.80) |
| `results/network_sweep.csv` | Four mesh sizes |
| `results/configuration_sweep.csv` | Twenty one-factor-at-a-time alpha/beta/rho/Q cases |

Main metrics include generated and delivered spikes, delivery ratio, generated/completed deposits, forwards, blocked transfer attempts, source backpressure, dropped events, tau updates, average latency, average forward hops, throughput, mean router occupancy, maximum neighbour-VC occupancy and maximum local-injection occupancy. See `results/VERIFICATION_SUMMARY.md` for the checked 3,000-cycle sweep sample and a separate high-load buffer comparison.

`blocked_transfers` counts attempts, not unique packets. One event that waits for multiple cycles may contribute multiple blocked attempts. A deposit may still be in flight at the end of a finite simulation; compare `deposits_generated` and `deposits_completed` separately.

## 12. C test suite availability

The Makefile expects `tests/test_model.c`, and the existing results directory
contains a historical test log/report describing 66 checks. However, the
source archive supplied for this revision does **not** contain
`tests/test_model.c`. Therefore `make test` and the documented GCC test-build
command cannot be rerun from this ZIP until that source file is restored. The
prebuilt `test_model.exe` is not a substitute for the missing C source.

The historical 66-check coverage is described in `results/VERIFICATION_SUMMARY.md`
and the log files; it includes:

1. Global configuration defaults and validation.
2. Runtime parameter updates for alpha, traffic mix and burst rate; rejection of invalid beta and invalid combined event fractions.
3. VC insertion, per-class isolation, full detection, FIFO head behaviour, aging, removal and occupancy.
4. Priority arbitration and aging (an old BULK event can overtake a fresh urgent event).
5. Lazy evaporation, last-refresh timestamps and evaporate-then-deposit ordering.
6. Beta filtering and alpha's effect on route-selection probability.
7. West-first minimal routing candidate selection.
8. Backward deposit retracing and selective destination/port updates at each router.
9. Homeostatic neuron-threshold increment and lazy decay.
10. Optional urgent-spike reward scaling.
11. Credit/backpressure: a full downstream VC leaves the source event stored and does not drop it.
12. A complete 3x3 single-spike forward path and backward deposit.

When `tests/test_model.c` is restored, the ordinary C suite can be built and
run with `make test`. Its archived historical log reports 66 checks with zero
failures; that historical result is not a fresh execution of the missing test
source in this packaged revision.

## 13. Current modelling limits

- This is a cycle-stepped C functional/performance model, not yet RTL or a synthesis result.
- The buffered main design is implemented; the bufferless deflection alternative from the PDF is not implemented.
- The route selector uses minimal west-first candidates. Other deadlock-safe turn restrictions can be added as separate routing policies.
- Synthetic traffic is generated directly; neuron membrane integration and synaptic-weight/STDP learning are not yet coupled to the traffic generator.
- The urgent reward multiplier is a configurable extension, not a formula specified in the PDF.
- The model uses a fixed pseudo-random seed for reproducible probabilistic route choices.
- Formal deadlock, starvation and bounded-delivery proofs are not claimed by the historical C test results. The scope and limitations of the new ESBMC harnesses are documented separately in `formal_esbmc/README.md`.
