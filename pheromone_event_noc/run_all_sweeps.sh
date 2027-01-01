#!/usr/bin/env bash                           # Run this script with Bash.
set -e                                         # Stop if compilation or simulation fails.
make                                           # Build the simulator first.
./pheromone_noc --all-sweeps --cycles 3000 --seed 1 # Run traffic, buffer, network and configuration sweeps.
