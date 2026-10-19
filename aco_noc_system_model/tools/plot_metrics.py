#!/usr/bin/env python3
"""Plot per-cycle CSV metrics from the ACO NoC C reference simulator.

Requires matplotlib: python -m pip install matplotlib
Example:
  python tools/plot_metrics.py results/T3_hotspot_burst_congestion_metrics.csv
"""
import argparse
import csv
from pathlib import Path


def load_rows(path: Path):
    with path.open("r", newline="", encoding="utf-8") as handle:
        rows = list(csv.DictReader(handle))
    if not rows:
        raise ValueError(f"No cycle rows found in {path}")
    return rows


def column(rows, name, cast=float):
    return [cast(row[name]) for row in rows]


def save_line_plot(plt, x, series, title, ylabel, output_path):
    plt.figure(figsize=(10, 5.5))
    for label, y in series:
        plt.plot(x, y, label=label)
    plt.title(title)
    plt.xlabel("Simulated clock cycle")
    plt.ylabel(ylabel)
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(output_path, dpi=150)
    plt.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("metrics_csv", type=Path, help="per-cycle *_metrics.csv file")
    parser.add_argument("--outdir", type=Path, default=None, help="folder for PNG charts (default: next to CSV)")
    args = parser.parse_args()

    try:
        import matplotlib.pyplot as plt
    except ImportError as exc:
        raise SystemExit("matplotlib is required; install it with: python -m pip install matplotlib") from exc

    rows = load_rows(args.metrics_csv)
    outdir = args.outdir or (args.metrics_csv.parent / (args.metrics_csv.stem + "_plots"))
    outdir.mkdir(parents=True, exist_ok=True)
    cycles = column(rows, "cycle", int)

    save_line_plot(plt, cycles, [
        ("Generated / fired", column(rows, "generated_total", int)),
        ("Injected", column(rows, "injected_total", int)),
        ("Delivered", column(rows, "delivered_total", int)),
        ("Waiting in FIFOs", column(rows, "waiting_total", int)),
        ("Dropped at source", column(rows, "dropped_total", int)),
    ], "Spike accounting versus clock cycle", "Cumulative spikes / current waiting spikes",
       outdir / "spike_counts_vs_cycle.png")

    save_line_plot(plt, cycles, [
        ("Average end-to-end latency", column(rows, "avg_latency_cycles")),
        ("Maximum end-to-end latency", column(rows, "max_latency_cycles", int)),
        ("Average queue wait", column(rows, "avg_queue_wait_cycles")),
        ("Maximum queue wait", column(rows, "max_queue_wait_cycles", int)),
    ], "Latency and queue wait versus clock cycle", "Cycles",
       outdir / "latency_vs_cycle.png")

    save_line_plot(plt, cycles, [
        ("Average FIFO occupancy", column(rows, "avg_fifo_occupancy")),
        ("Maximum FIFO occupancy", column(rows, "max_fifo_occupancy", int)),
    ], "FIFO occupancy versus clock cycle", "Entries per FIFO",
       outdir / "fifo_occupancy_vs_cycle.png")

    save_line_plot(plt, cycles, [
        ("Blocked requests in this cycle", column(rows, "blocked_this_cycle", int)),
        ("Full-buffer blocks in this cycle", column(rows, "full_blocked_this_cycle", int)),
        ("Collision events in this cycle", column(rows, "collision_events_this_cycle", int)),
    ], "Backpressure and output collisions versus clock cycle", "Events / requests in cycle",
       outdir / "blocking_vs_cycle.png")

    save_line_plot(plt, cycles, [
        ("Minimum pheromone", column(rows, "pheromone_min")),
        ("Maximum pheromone", column(rows, "pheromone_max")),
    ], "Pheromone range versus clock cycle", "Pheromone value",
       outdir / "pheromone_vs_cycle.png")

    save_line_plot(plt, cycles, [
        ("Alpha", column(rows, "alpha")),
        ("Beta", column(rows, "beta")),
        ("VTH", column(rows, "vth", int)),
    ], "Runtime configuration changes versus clock cycle", "Parameter value",
       outdir / "parameters_vs_cycle.png")

    print(f"Read {len(rows)} clock-cycle rows from {args.metrics_csv}")
    print(f"Wrote six PNG plots to {outdir}")


if __name__ == "__main__":
    main()
