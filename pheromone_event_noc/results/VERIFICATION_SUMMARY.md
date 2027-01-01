# Verification and Example Results

This file records the checks run for this packaged C-model revision. The CSV files are reproducible simulation outputs, not claims of optimal routing.

## 1. Build and test verification

Command:

```bash
make clean
make all
make test
```

Result:

```text
Checks: 66, failures: 0
C_MODEL_TESTS: ALL PASSED
```

A second build of the test executable was run with AddressSanitizer and UndefinedBehaviorSanitizer. It completed with all 66 checks passing and no sanitizer report. See `sanitizer_test.log`.

## 2. Single-spike reference test

Command:

```bash
./pheromone_noc --traffic single --mesh 3x3 --cycles 100 --seed 1 --csv results/single_spike_reference.csv
```

Observed result:

| Metric | Result |
|---|---:|
| Generated spikes | 1 |
| Delivered spikes | 1 |
| Delivery ratio | 1.0 |
| Forward spike hops | 4 |
| Spike latency | 4 cycles |
| Deposits generated / completed | 1 / 1 |
| Forward plus reverse transfer count | 8 |
| Router-local tau updates | 4 |
| Dropped events | 0 |

The forward route is from the top-left router to the bottom-right router in the 3x3 mesh. The deposit retraces the path in reverse and updates the tau entry at each of the four routers that forwarded the spike.

## 3. Traffic sweep

Command: `--all-sweeps --cycles 3000 --seed 1`.

`traffic_sweep.csv` contains five independent cases:

| Traffic | Generated spikes | Delivered | Delivery ratio | Average latency (cycles) | Average hops |
|---|---:|---:|---:|---:|---:|
| Single | 1 | 1 | 1.000000 | 4.000 | 4.000 |
| Uniform | 2605 | 2605 | 1.000000 | 2.181 | 1.953 |
| Hotspot | 2639 | 2637 | 0.999242 | 2.289 | 1.557 |
| Bursty | 2075 | 2074 | 0.999518 | 2.972 | 1.995 |
| Moving hotspot | 2627 | 2625 | 0.999239 | 2.684 | 1.960 |

Some events may still be in flight at the final simulated cycle. Compare generated deposits with completed deposits separately from spike delivery.

## 4. Default buffer sweep

`buffer_sweep.csv` is produced by the 3,000-cycle all-sweep run using the baseline injection rate of 0.10. This is a light-load comparison; it is expected that larger buffers may not show a large advantage when queues rarely fill.

## 5. High-load buffer sweep

Command:

```bash
./pheromone_noc --buffer-sweep --cycles 1200 --injection-rate 0.80 --seed 19
```

`high_load_buffer_sweep.csv` records:

| VC depth | Generated spikes | Delivered spikes | Delivery ratio | Average latency | Blocked attempts | Source backpressure | Drops |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 2 | 471 | 284 | 0.6030 | 119.155 | 15,480 | 8,089 | 0 |
| 4 | 719 | 489 | 0.6801 | 61.147 | 17,578 | 7,827 | 0 |
| 8 | 1,312 | 1,071 | 0.8163 | 28.763 | 11,739 | 7,229 | 0 |
| 16 | 1,845 | 1,514 | 0.8206 | 28.757 | 8,064 | 6,668 | 0 |

This is a preliminary high-load buffer experiment. The simulation length is finite, so many accepted spikes may still be buffered or in flight at the end. Do not interpret the not-yet-delivered events as dropped; the `dropped_events` metric is zero in these cases.

## 6. Network and configuration sweeps

- `network_sweep.csv`: 2x2, 3x3, 4x4 and 5x5 meshes.
- `configuration_sweep.csv`: 20 one-factor-at-a-time cases covering alpha, beta, rho and Q (five values for each parameter).

The beta sweep is restricted to `0 < beta <= 1`, matching the PDF's definition of beta as a relative pheromone eligibility threshold. The model uses `alpha` as the exponent in `tau^alpha`; it does not use the previous additive alpha/beta/free-space score.

## 7. Interpretation cautions

- `blocked_transfers` counts blocked attempts, not unique packets. One queued event may contribute multiple attempts over multiple cycles.
- `source_backpressure` counts source generation attempts that could not enter a full local injection VC. Such attempts are not counted as accepted/generated events.
- `deposits_generated` and `deposits_completed` can differ at the end of a finite run because a backward deposit may still be travelling.
- The high-load buffer sweep uses a deliberately high injection rate (0.80) to expose backpressure and queue-depth effects; it is not directly comparable to the baseline 0.10 traffic sweep.
- These results validate this model implementation only. They do not prove optimality, deadlock freedom or FPGA synthesis feasibility.
