# Backpressure and blocked-spike retention — simulation report

Generated: 2026-12-17T22:46:50+05:30

## Result

- Overall checker status: **PASS**
- Cases executed: **12000**
- Cases passed: **12000**
- Cases failed: **0**
- Simultaneous-full legal-candidate scenarios: **6000**
- Selected-output-full / alternate-output-free scenarios: **6000**
- Longest continuous block interval tested: **16 cycles**

## Coverage

- Mesh sizes: 2x2, 3x3, 4x4, 5x5
- VC depths: 1, 2, 4, 8, 16
- Alpha values: 0.00, 0.50, 1.00, 2.00, 3.00
- Beta values: 0.30, 0.50, 0.70, 0.90, 1.00
- Spike classes: SPIKE, SPIKE_URGENT
- Credit-return delays: 1, 4 and 16 cycles
- Seeds: 1 and 7

## Properties exercised against the C model

1. A selected output whose downstream input VC is full causes a blocked transfer attempt.
2. While blocked, the source VC still contains the same event ID.
3. The event's cached route remains unchanged while it is blocked.
4. No forwarding or event drop occurs during the blocked interval.
5. When one slot returns in the selected downstream VC, the event is forwarded exactly once.
6. The same event ID and its one-hop path record are present at the next router.

The C helper is compiled against the project's existing `input_vcs.c`, `route_select.c`,
`arbiter.c`, `output_port.c`, `router.c`, `mesh_top.c`, and supporting C modules. It does not
reimplement the forwarding rule in Python.

## Important interpretation

This report does **not** claim that all virtual channels can never become full simultaneously.
The test deliberately creates a state in which **all legal minimal downstream candidate VCs
for the tested spike are full at the same time**. That state is possible and is consistent with
the earlier `Q-BMC1` counterexample. The tested safety property is that the spike is retained
rather than dropped while it is blocked.

The progress check is conditional: it releases one credit on the selected output after a finite
stall. The simulation then checks that the retained event forwards. No finite simulation can
prove progress if the environment keeps every downstream buffer full forever.

This is a finite component-level regression simulation over the listed mesh sizes, parameter
grid, seeds, event classes, and stall lengths. It is not an unbounded formal proof and does not
prove every possible network state or every possible traffic sequence. Invalid routes, the
maximum-hop guard, allocation failures, and unrelated drop conditions are outside this specific
backpressure test.

## Output files

- `backpressure_stress_results.csv`: one row per test configuration.
- `backpressure_parameter_summary.csv`: pass-rate summaries by VC depth, alpha, beta and scenario.
- `BACKPRESSURE_STRESS_REPORT.md`: this report.
