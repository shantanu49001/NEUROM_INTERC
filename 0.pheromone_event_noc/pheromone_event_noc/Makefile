CC = gcc                                      # Use GCC as the C compiler.
CFLAGS = -std=c99 -O2 -Wall -Wextra -Wpedantic -Iinclude # Compile as C99 with useful warnings.
LDLIBS = -lm                                  # Link math functions such as pow.

SRC = src/global_config.c src/input_vcs.c src/arbiter.c src/tau_table.c src/route_select.c src/output_port.c src/deposit_handler.c src/neuron_model.c src/router.c src/mesh_top.c src/traffic_generator.c # List the model modules.
APP_SRC = $(SRC) src/main.c                  # Add main.c for the simulator executable.
TEST_SRC = $(SRC) tests/test_model.c         # Add test_model.c for the unit/integration test executable.

all: pheromone_noc                         # Make the simulator the default target.

pheromone_noc: $(APP_SRC)                    # Build the simulation program.
	$(CC) $(CFLAGS) $(APP_SRC) $(LDLIBS) -o pheromone_noc # Compile and link the application.

test_model: $(TEST_SRC)                      # Build the test executable.
	$(CC) $(CFLAGS) $(TEST_SRC) $(LDLIBS) -o test_model # Compile and link all tests.

test: test_model                             # Run all module and integration tests.
	./test_model                               # Execute the test binary.

clean:                                       # Remove compiled executables and temporary object files.
	rm -f pheromone_noc test_model *.o          # Keep source and CSV results untouched.

.PHONY: all test clean                       # Mark utility targets as not representing real files.
