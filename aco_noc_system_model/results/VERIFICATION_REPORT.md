# ACO NoC system-level verification report

Build: GCC, C11, `-Wall -Wextra -Werror -pedantic`

Latest full run: `./aco_noc_sim --test all`

Result: **10 passed, 0 failed**.

| Scenario | Verification focus |
|---|---|
| T1 | Single spike, legal path/hop count, unique delivery and accounting |
| T2 | Uniform traffic, throughput and end-to-end latency |
| T3 | Bursty hotspot, output collisions, full-buffer holds and drops |
| T4 | Moving destination hotspot and changing destination/route selection |
| T5 | Depth-one FIFO and full-buffer backpressure |
| T6 | Blocked requests do not pop or deposit pheromone |
| T7 | Successful deposits and idle-path evaporation |
| T8 | No disconnected or non-progressing route selections |
| T9 | Conservation and no duplicate delivered IDs |
| T10 | Per-cycle CSV, per-event reconciliation, runtime parameter changes and VCD signal values |

The full console log is `system_test_run.log`. Each test also writes `*_metrics.csv`, `*_events.csv`, `*_summary.txt`, and `.vcd` output under this directory.

This is a C reference model, not synthesizable RTL. Its edge contract and VCD are intended to support later comparison against Verilog simulation.
