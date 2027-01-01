# ESBMC C-source verification add-on

## Purpose

This add-on checks selected properties by compiling the **actual C implementation copied from the root `src/` and `include/` directories** of the supplied `pheromone_event_noc(6).zip`.

The original project is not modified. The copied production files are under `model/`. Each harness calls production functions; the harnesses do not reimplement those functions in Python.

## Current scope

| Test ID | Production C function(s) called | Property |
|---|---|---|
| PH-C-01 | `tau_table_deposit`, `tau_table_refresh` | Deposit keeps selected pheromone inside configured bounds and increments update count once |
| PH-C-02 | `tau_table_refresh` | Lazy evaporation keeps pheromone inside bounds and advances the refresh timestamp |
| VC-C-01 | `input_vcs_init`, `input_vcs_enqueue`, `input_vcs_peek`, `input_vcs_pop`, `input_vcs_has_space` | Enqueue/peek/pop behaviour and full-VC rejection for depth one |
| RT-C-01 | `route_select_choose`, `route_neighbor_id`, and `tau_table_refresh` | Actual selected route stays in the mesh and reduces Manhattan distance for a 3x3 mesh |
| NR-C-01 | `neuron_init`, `neuron_on_spike` | Actual neuron threshold update stays within configured bounds |
| BP-C-01 | `router_process`, `input_vcs_*`, `arbiter_*`, `route_select_choose`, `output_port_send` | With the selected downstream VC full, the actual router pipeline retains the source event |
| NEG-C-01 | Deliberately mutated copy of `input_vcs.c` | Removing the enqueue credit check must produce a counterexample |

### Backpressure harness boundary

`BP-C-01` calls the actual router, input-VC, arbiter, route-selector, pheromone and output-port C implementations. It supplies small environment stubs for `mesh_schedule_transfer`, `deposit_handler_create`, and `deposit_handler_on_receive` so the tested path can be linked without the full dynamic mesh simulator. In the tested scenario, the downstream VC is full, so the transfer/deposit services should not be reached. This is an integration harness for the blocked-send path, not a proof of the entire mesh scheduler.

## Important verification limitations

1. This is an initial C-source suite, **not** a port of all 42 Python/Z3 checks.
2. The checks are bounded ESBMC checks using the supplied `--unwind` limits. They are not automatically inductive proofs.
3. `RT-C-01` checks progress for the actual selected minimal route. It does not establish deadlock freedom for the complete channel-dependency graph.
4. No result is claimed until the user runs the suite with their installed ESBMC and shares the logs.
5. The floating-point source functions are compiled with ESBMC's `--floatbv` mode. Solver support and runtime may depend on the ESBMC build and its SMT backend.
6. `NEG-C-01` is expected to fail its assertion because its input-VC implementation is intentionally faulty. That expected counterexample is a successful negative-control outcome.

## Installation

Extract the ZIP into the outer `pheromone_event_noc` project directory. It creates:

```text
pheromone_event_noc/
  src/
  include/
  pheromone_formal_model/
  formal_c_verification/
    model/
    harnesses/
    negative_controls/
    scripts/
    results/
```

The `model/src` and `model/include` directories are copies for verification. Do not edit them manually if you want the suite to remain traceable to the uploaded baseline; update them deliberately from the production source when the model changes.

## Run on Windows / VS Code PowerShell

From the outer `pheromone_event_noc` directory:

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass
$env:Path += ";C:\Tools\release\bin"
esbmc --version
.\formal_c_verification\scripts\run_all.ps1
```

Run one group at a time:

```powershell
.\formal_c_verification\scripts\run_all.ps1 -Only PHEROMONE
.\formal_c_verification\scripts\run_all.ps1 -Only VC
.\formal_c_verification\scripts\run_all.ps1 -Only ROUTING
.\formal_c_verification\scripts\run_all.ps1 -Only NEURON
.\formal_c_verification\scripts\run_all.ps1 -Only BACKPRESSURE
.\formal_c_verification\scripts\run_all.ps1 -Only NEGATIVE
```

You can also pass the executable explicitly:

```powershell
.\formal_c_verification\scripts\run_all.ps1 -Esbmc "C:\Tools\release\bin\esbmc.exe"
```

The runner intentionally does **not** pass `--unwinding-assertions`, because that option was rejected by the ESBMC 8.9.0 command line shown by the user.

## Results

Each test writes a separate `.log` file under:

```text
formal_c_verification/results/
```

The runner also writes:

```text
formal_c_verification/results/summary.csv
```

Expected interpretation:

- `VERIFICATION SUCCESSFUL` for a normal test: the assertions held for the explored bounded executions and assumptions.
- A counterexample for `NEG-C-01`: expected; it demonstrates that the faulty credit-check mutant is detected.
- `UNKNOWN`, timeout, parser error, unsupported operation or tool error: inconclusive, not a pass.

## Traceability

The copied production files come from:

```text
pheromone_event_noc/src/
pheromone_event_noc/include/
```

The add-on includes `source_manifest.csv` with SHA-256 hashes for the copied C source and headers.
