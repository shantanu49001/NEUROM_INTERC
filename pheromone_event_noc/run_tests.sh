#!/usr/bin/env bash                           # Run this script with Bash.
set -e                                         # Stop immediately if a command fails.
make clean                                    # Remove old executables.
make test                                     # Compile and run the C unit/integration test suite.
