
from pathlib import Path
import pandas as pd
import matplotlib.pyplot as plt

# ============================================================
# CONFIGURATION
# ============================================================

BASE = Path("results/parameter_sweeps/fast_v1")

OUTPUT_DIR = BASE / "combined_plots"

PARAMETERS = {
    "VTH": [1, 2, 3, 4, 5],
    "ALPHA": [0, 0.5, 1, 2, 3],
    "BETA": [0, 0.5, 1, 2, 3],
    "DEPOSIT": [0.01, 0.04, 0.08, 0.15, 0.30],
    "DECAY": [0.02, 0.05, 0.10, 0.20, 0.30],
    "EVAP_PERIOD": [1, 2, 5, 10, 20],
}

# Correct column name from your actual CSV files
DELIVERED_COLUMN = "delivered_total"

# ============================================================
# READ DELIVERED SPIKES FROM CSV
# ============================================================

def read_delivered_count(category, parameter_values):

    folder = BASE / category
    results = []

    for i, parameter_value in enumerate(parameter_values, start=1):

        filename = f"{category}{i:02d}_metrics.csv"
        filepath = folder / filename

        if not filepath.exists():
            raise FileNotFoundError(
                f"\nMissing simulation result:\n{filepath}"
            )

        df = pd.read_csv(filepath)

        if df.empty:
            raise ValueError(f"CSV file is empty: {filepath}")

        if DELIVERED_COLUMN not in df.columns:
            raise ValueError(
                f"\nColumn '{DELIVERED_COLUMN}' not found in {filename}."
                f"\nAvailable columns: {df.columns.tolist()}"
            )

        data = pd.to_numeric(
            df[DELIVERED_COLUMN],
            errors="coerce"
        ).dropna()

        if data.empty:
            raise ValueError(
                f"No numeric data found in {DELIVERED_COLUMN} "
                f"for {filename}"
            )

        # delivered_total is assumed to be a cumulative counter.
        # Therefore, take the final recorded value.
        delivered_count = data.iloc[-1]

        results.append({
            "parameter": category,
            "parameter_value": parameter_value,
            "delivered_spikes": delivered_count,
            "csv_file": filename
        })

    return results


# ============================================================
# CREATE INDIVIDUAL PLOTS
# ============================================================

def create_individual_plot(category, results):

    x = [item["parameter_value"] for item in results]
    y = [item["delivered_spikes"] for item in results]

    fig, ax = plt.subplots(figsize=(8, 5))

    ax.plot(
        x,
        y,
        marker="o",
        linewidth=2,
        markersize=7
    )

    ax.set_title(
        f"{category}: Delivered Spikes vs Parameter Value"
    )

    ax.set_xlabel(f"{category} value")
    ax.set_ylabel("Delivered spikes")

    ax.grid(True, alpha=0.3)

    # Display delivered spike count above each point
    for xv, yv in zip(x, y):
        ax.annotate(
            str(int(yv)),
            (xv, yv),
            textcoords="offset points",
            xytext=(0, 8),
            ha="center",
            fontsize=9
        )

    fig.tight_layout()

    output_file = OUTPUT_DIR / f"{category}_delivered_spikes.png"

    fig.savefig(
        output_file,
        dpi=300,
        bbox_inches="tight"
    )

    plt.close(fig)

    print(f"Saved: {output_file}")


# ============================================================
# CREATE COMBINED SIX-PANEL PLOT
# ============================================================

def create_combined_plot(all_results):

    fig, axes = plt.subplots(
        2,
        3,
        figsize=(16, 9)
    )

    axes = axes.flatten()

    for ax, (category, parameter_values) in zip(
        axes,
        PARAMETERS.items()
    ):

        category_results = [
            item for item in all_results
            if item["parameter"] == category
        ]

        x = [
            item["parameter_value"]
            for item in category_results
        ]

        y = [
            item["delivered_spikes"]
            for item in category_results
        ]

        ax.plot(
            x,
            y,
            marker="o",
            linewidth=2,
            markersize=6
        )

        ax.set_title(f"{category} tuning")
        ax.set_xlabel(f"{category} value")
        ax.set_ylabel("Delivered spikes")

        ax.grid(True, alpha=0.3)

        for xv, yv in zip(x, y):
            ax.annotate(
                str(int(yv)),
                (xv, yv),
                textcoords="offset points",
                xytext=(0, 7),
                ha="center",
                fontsize=8
            )

    fig.suptitle(
        "ACO NoC: Parameter Tuning vs Delivered Spikes",
        fontsize=16
    )

    fig.tight_layout(rect=[0, 0, 1, 0.95])

    output_file = OUTPUT_DIR / "ALL_PARAMETERS_delivered_spikes.png"

    fig.savefig(
        output_file,
        dpi=300,
        bbox_inches="tight"
    )

    plt.show()

    print(f"\nSaved combined plot: {output_file}")


# ============================================================
# SAVE ALL RESULTS INTO ONE SUMMARY CSV
# ============================================================

def save_summary(all_results):

    summary = pd.DataFrame(all_results)

    output_file = OUTPUT_DIR / "delivered_spikes_summary.csv"

    summary.to_csv(
        output_file,
        index=False
    )

    print(f"Saved summary CSV: {output_file}")


# ============================================================
# MAIN FUNCTION
# ============================================================

def main():

    print("\n==============================================")
    print(" ACO NoC PARAMETER TUNING - PLOT GENERATOR")
    print("==============================================\n")

    OUTPUT_DIR.mkdir(
        parents=True,
        exist_ok=True
    )

    all_results = []

    # Read all 30 experiment results
    for category, parameter_values in PARAMETERS.items():

        print(f"\nReading {category} experiments...")

        category_results = read_delivered_count(
            category,
            parameter_values
        )

        all_results.extend(category_results)

        # Generate one graph for this parameter
        create_individual_plot(
            category,
            category_results
        )

    # Generate combined six-panel graph
    create_combined_plot(all_results)

    # Save numerical results
    save_summary(all_results)

    print("\n==============================================")
    print(" ALL PLOTS GENERATED SUCCESSFULLY")
    print("==============================================")

    print("\nOutput directory:")
    print(OUTPUT_DIR.resolve())


if __name__ == "__main__":
    main()
