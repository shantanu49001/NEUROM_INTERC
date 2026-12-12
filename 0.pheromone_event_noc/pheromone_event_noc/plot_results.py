#!/usr/bin/env python3
"""Plot the CSV results produced by the pheromone neuromorphic NoC C model.

Run from the project root:
    python plot_results.py

The script reads files from ./results and saves PNG figures to
./results/plots. It uses only Python's standard csv/pathlib modules and
matplotlib; pandas and seaborn are not required.
"""

from __future__ import annotations

import csv
import math
from pathlib import Path
from typing import Iterable

import matplotlib.pyplot as plt


# Folder containing this script (the project root).
PROJECT_DIR = Path(__file__).resolve().parent

# C model writes its data files into this folder.
RESULTS_DIR = PROJECT_DIR / "results"

# All generated figures are collected here.
PLOTS_DIR = RESULTS_DIR / "plots"


# Read a CSV file as a list of dictionaries. Every value starts as text.
def read_csv_rows(filename: str) -> list[dict[str, str]]:
    path = RESULTS_DIR / filename

    # Missing files are skipped so the script can run with partial results.
    if not path.exists():
        print(f"[SKIP] {filename} was not found in {RESULTS_DIR}")
        return []

    # utf-8-sig also handles CSV files that contain a Windows BOM marker.
    with path.open("r", newline="", encoding="utf-8-sig") as csv_file:
        return list(csv.DictReader(csv_file))


# Convert a CSV cell to a number. Return None for empty or invalid values.
def number(row: dict[str, str], column: str) -> float | None:
    value = row.get(column, "")
    if value is None or value.strip() == "":
        return None

    try:
        result = float(value)
    except ValueError:
        return None

    # Avoid plotting NaN or infinity values.
    if not math.isfinite(result):
        return None
    return result


# Save one chart. Each metric gets its own separate PNG file.
def save_chart(
    rows: list[dict[str, str]],
    x_column: str,
    y_column: str,
    title: str,
    x_label: str,
    y_label: str,
    output_name: str,
    categorical_x: bool = False,
) -> None:
    # Keep only rows with valid x and y values.
    points: list[tuple[float | str, float]] = []
    for row in rows:
        y_value = number(row, y_column)
        if y_value is None:
            continue

        if categorical_x:
            x_value = row.get(x_column, "").strip()
            if not x_value:
                continue
        else:
            x_value = number(row, x_column)
            if x_value is None:
                continue

        points.append((x_value, y_value))

    # Do not create an empty chart when a CSV has no usable values.
    if not points:
        print(f"[SKIP] No usable values for {output_name}")
        return

    # Sort numerical x values so parameter and depth sweeps appear in order.
    if not categorical_x:
        points.sort(key=lambda item: float(item[0]))

    x_values = [point[0] for point in points]
    y_values = [point[1] for point in points]

    # Use category positions for traffic names and mesh labels.
    if categorical_x:
        positions = list(range(len(x_values)))
        plt.figure(figsize=(9, 5))
        plt.plot(positions, y_values, marker="o", linewidth=2)
        plt.xticks(positions, [str(value) for value in x_values], rotation=15)
    else:
        plt.figure(figsize=(8, 5))
        plt.plot([float(value) for value in x_values], y_values,
                 marker="o", linewidth=2)

    # Add labels and a light grid to make the values easy to compare.
    plt.title(title)
    plt.xlabel(x_label)
    plt.ylabel(y_label)
    plt.grid(True, alpha=0.3)
    plt.tight_layout()

    # Save the figure as a high-resolution PNG.
    output_path = PLOTS_DIR / output_name
    plt.savefig(output_path, dpi=160)
    plt.close()
    print(f"[PLOT] {output_path.relative_to(PROJECT_DIR)}")


# Create a set of plots for traffic-pattern comparisons.
def plot_traffic_sweep() -> None:
    rows = read_csv_rows("traffic_sweep.csv")
    if not rows:
        return

    metrics = [
        ("delivery_ratio", "Delivery ratio", "traffic_delivery_ratio.png"),
        ("avg_latency", "Average latency (cycles)", "traffic_average_latency.png"),
        ("throughput", "Throughput (spikes/cycle)", "traffic_throughput.png"),
        ("avg_hops", "Average forward hops", "traffic_average_hops.png"),
        ("blocked_transfers", "Blocked transfer attempts", "traffic_blocked_transfers.png"),
        ("avg_vc_occupancy", "Average VC occupancy", "traffic_average_vc_occupancy.png"),
        ("max_vc_occupancy", "Maximum VC occupancy", "traffic_max_vc_occupancy.png"),
    ]

    # The traffic column contains labels such as uniform and hotspot.
    for metric, label, filename in metrics:
        save_chart(rows, "traffic", metric,
                   f"Traffic-pattern comparison: {label}",
                   "Traffic pattern", label, filename, categorical_x=True)


# Create plots for the normal and high-load buffer-depth studies.
def plot_buffer_sweep(csv_name: str, prefix: str, heading: str) -> None:
    rows = read_csv_rows(csv_name)
    if not rows:
        return

    metrics = [
        ("delivery_ratio", "Delivery ratio", "delivery_ratio"),
        ("avg_latency", "Average latency (cycles)", "average_latency"),
        ("throughput", "Throughput (spikes/cycle)", "throughput"),
        ("blocked_transfers", "Blocked transfer attempts", "blocked_transfers"),
        ("avg_vc_occupancy", "Average VC occupancy", "average_vc_occupancy"),
        ("max_vc_occupancy", "Maximum VC occupancy", "max_vc_occupancy"),
    ]

    for metric, label, suffix in metrics:
        save_chart(rows, "vc_depth", metric,
                   f"{heading}: {label}",
                   "VC depth (entries)", label,
                   f"{prefix}_{suffix}.png")


# Create plots for the mesh-size study.
def plot_network_sweep() -> None:
    rows = read_csv_rows("network_sweep.csv")
    if not rows:
        return

    # Build a readable x-axis label such as 3x3 or 5x5.
    for row in rows:
        row["mesh_label"] = f"{row.get('mesh_w', '?')}x{row.get('mesh_h', '?')}"

    metrics = [
        ("delivery_ratio", "Delivery ratio", "network_delivery_ratio.png"),
        ("avg_latency", "Average latency (cycles)", "network_average_latency.png"),
        ("avg_hops", "Average forward hops", "network_average_hops.png"),
        ("throughput", "Throughput (spikes/cycle)", "network_throughput.png"),
        ("blocked_transfers", "Blocked transfer attempts", "network_blocked_transfers.png"),
        ("avg_vc_occupancy", "Average VC occupancy", "network_average_vc_occupancy.png"),
    ]

    for metric, label, filename in metrics:
        save_chart(rows, "mesh_label", metric,
                   f"Network-size comparison: {label}",
                   "Mesh size", label, filename, categorical_x=True)


# Create a separate parameter-vs-performance chart for each sweep group.
def plot_configuration_sweep() -> None:
    rows = read_csv_rows("configuration_sweep.csv")
    if not rows:
        return

    # The label column identifies which parameter changed in each group.
    parameter_groups = {
        "alpha": ("alpha", "ALPHA"),
        "beta": ("beta", "BETA (eligibility factor)"),
        "rho": ("rho", "RHO (evaporation rate)"),
        "reward_q": ("q", "Q (deposit reward scale)"),
    }

    metrics = [
        ("delivery_ratio", "Delivery ratio", "delivery_ratio"),
        ("avg_latency", "Average latency (cycles)", "average_latency"),
        ("avg_hops", "Average forward hops", "average_hops"),
        ("throughput", "Throughput (spikes/cycle)", "throughput"),
        ("tau_updates", "Pheromone update count", "tau_updates"),
        ("deposits_completed", "Completed deposit events", "deposits_completed"),
    ]

    for group_name, (x_column, display_name) in parameter_groups.items():
        group_rows = [row for row in rows if row.get("label") == group_name]
        if not group_rows:
            print(f"[SKIP] No rows for configuration group {group_name}")
            continue

        for metric, metric_label, suffix in metrics:
            save_chart(group_rows, x_column, metric,
                       f"{display_name} sweep: {metric_label}",
                       display_name, metric_label,
                       f"config_{group_name}_{suffix}.png")


# Print a concise message explaining where the images were saved.
def main() -> None:
    # Make the output folder if it does not already exist.
    PLOTS_DIR.mkdir(parents=True, exist_ok=True)

    print("Reading C-model CSV files...")
    plot_traffic_sweep()
    plot_buffer_sweep("buffer_sweep.csv", "buffer", "Normal-load buffer sweep")
    plot_buffer_sweep("high_load_buffer_sweep.csv", "high_load_buffer",
                      "High-load buffer sweep")
    plot_network_sweep()
    plot_configuration_sweep()

    print("\nPlot generation finished.")
    print(f"Open this folder to view the PNG charts: {PLOTS_DIR}")


if __name__ == "__main__":
    main()
