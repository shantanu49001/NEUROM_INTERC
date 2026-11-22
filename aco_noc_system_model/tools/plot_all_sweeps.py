
import sys
from pathlib import Path

import pandas as pd
import matplotlib.pyplot as plt

BASE = Path("results/parameter_sweeps")

CATEGORIES = [
    "VTH",
    "ALPHA",
    "BETA",
    "DEPOSIT",
    "DECAY",
    "EVAP_PERIOD",
]

# First run: python tools/plot_all_sweeps.py
# It will automatically identify numeric columns in your CSV files.

for category in CATEGORIES:
    folder = BASE / category
    plot_folder = folder / "plots"
    plot_folder.mkdir(parents=True, exist_ok=True)

    csv_files = sorted(folder.glob("*_metrics.csv"))

    if not csv_files:
        print(f"No CSV files found in {folder}")
        continue

    # Read one final summary row from each simulation.
    records = []

    for csv_file in csv_files:
        df = pd.read_csv(csv_file)

        if df.empty:
            print(f"Skipping empty file: {csv_file}")
            continue

        numeric = df.select_dtypes(include="number")

        if numeric.empty:
            continue

        # Assumes each CSV's last row contains final metrics.
        record = {
            "case": csv_file.stem.replace("_metrics", "")
        }

        for column in numeric.columns:
            record[column] = numeric[column].iloc[-1]

        records.append(record)

    if not records:
        print(f"No numeric data found for {category}")
        continue

    summary = pd.DataFrame(records)
    summary.to_csv(
        plot_folder / f"{category}_summary.csv",
        index=False
    )

    excluded = ["cycle", "timestamp", "index"]

    metrics = [
        col for col in summary.select_dtypes(include="number").columns
        if not any(word in col.lower() for word in excluded)
    ]

    for metric in metrics:
        data = summary[["case", metric]].dropna()

        if data.empty:
            continue

        plt.figure(figsize=(9, 5))
        plt.plot(
            data["case"],
            data[metric],
            marker="o",
            linewidth=2
        )

        plt.title(f"{category}: {metric}")
        plt.xlabel("Test case")
        plt.ylabel(metric)
        plt.xticks(rotation=30)
        plt.grid(True, alpha=0.3)
        plt.tight_layout()

        output = plot_folder / f"{metric}_comparison.png"
        plt.savefig(output, dpi=300)
        plt.close()

        print(f"Saved: {output}")

print("\nAll available comparison plots generated.")
