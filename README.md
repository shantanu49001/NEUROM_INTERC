# Neuromorphic Pheromone-Based Communication Fabric for SoC Integration
**Last Updated:** 01 January 2027

## 1. Project Overview

This repository contains the development history and implementation files for a pheromone-based adaptive communication fabric intended for neuromorphic spike routing and eventual integration into a System-on-Chip (SoC).

The project has progressed through multiple C-model versions, routing experiments, RTL development, and formal verification. The current development direction is based on a multi-spike architecture, in which spikes are handled as categorized communication events rather than being treated as a single undifferentiated traffic type.

The long-term objective is to develop a complete RTL communication fabric that can be integrated between components of an open-source SoC.

## 2. Repository Structure and Model Lineage

### `aco_noc_system_model/`

Contains an earlier C-based system model used for ACO/pheromone routing experiments and parameter simulations.

The model was developed to study routing behaviour under different configurations, including:

- Voltage threshold (VTH)
- Alpha and beta routing parameters
- Pheromone decay
- Evaporation behaviour

This version belongs to the earlier model generation and does not implement the newer categorized multi-spike architecture.

### `RTL_01/`

Contains the earlier RTL development files, including the RTL top-level and traffic-aware deposition-rate implementation.

This RTL development was based on the older C model, before the introduction of spike categories and the multi-spike architecture.

It should therefore be considered an earlier RTL development stage rather than the RTL implementation of the current multi-spike C model.

### `0.pheromone_event_noc/pheromone_event_noc/`

Contains an earlier version of the pheromone-event C model.

This directory is retained as part of the project's development history and provides the previous C-model implementation.

### `pheromone_event_noc/`

**Current C-model development and formal verification project.**

This is the latest C-model implementation, based on the multi-spike architecture.

The model extends the earlier implementation by introducing categorized spike handling and the corresponding pheromone-based communication behaviour.

The project also contains its associated formal verification suite, prepared against the current C-model development.

The formal verification work is intended to examine properties of the implementation, including:

- Pheromone value bounds and update behaviour.
- Routing candidate validity and progress.
- Routing probability properties.
- Event identity and conservation.
- Queue and virtual-channel behaviour.
- Backpressure and event retention.
- Arbitration and starvation-related properties.
- Deadlock-related routing properties.

The formal verification suite is maintained within this project so that the verification work remains associated with the C-model version it is intended to examine.

### `1.Neuromorphic Pheromone Routing.pdf`

Contains the project's neuromorphic pheromone-routing architecture documentation.

### `2.mermaid-diagram.png`

Contains the corresponding architecture/communication-flow diagram.

### `3.formal_verif.pdf`

Contains the formal verification documentation and results from the earlier verification documentation stage.

### `4.neuromorphic_formal.zip`

Contains the packaged formal verification material associated with the earlier documentation stage.

## 3. Important Version Distinction

The repository contains multiple stages of development. The distinction between the older and current models is important when interpreting the source code and RTL files.

| Project component | Model generation | Spike categories |
|---|---|---|
| `aco_noc_system_model/` | Older C model | Not implemented |
| `RTL_01/` | RTL based on older C model | Not implemented |
| `0.pheromone_event_noc/pheromone_event_noc/` | Earlier pheromone-event C model | Not implemented |
| `pheromone_event_noc/` | Current C model | Multi-spike architecture |

The older `aco_noc_system_model` and `RTL_01` implementations should not be treated as direct RTL equivalents of the current multi-spike C model.

The current `pheromone_event_noc` project is the reference point for the latest C-model architecture and its associated formal verification suite.

## 4. Current RTL Development Status

The current hardware development is focused on testing the top-level RTL wrapper and evaluating its integration with open-source SoC RTL components.

Candidate integration platforms include open-source processor and SoC implementations such as the Ibex core.

At this stage, the top-level RTL wrapper is under testing. The objective is to establish a working interface between the neuromorphic communication fabric and existing SoC components.

The complete RTL implementation is not yet finished.

The present integration work is intended to determine how the communication fabric can be connected between components of an open-source SoC, while preserving the required interfaces and communication behaviour.

## 5. Current Development Log

### 01 January 2027 — Current Development Stage

- Updated the repository with the latest C-model development and formal verification suite.
- Established the current `pheromone_event_noc` project as the multi-spike C-model implementation.
- Prepared the formal verification suite within the current C-model project.
- Retained earlier C-model and RTL implementations for development history and comparison.
- Continued testing of the top-level RTL wrapper against open-source SoC RTL components.
- Began evaluating integration with platforms such as Ibex.

**Current status:** C-model and formal verification development are available in the current project directory. Top-level RTL integration testing is ongoing.

## 6. Next Development Milestones

The remaining development work is focused on completing the transition from the verified C-model architecture to an integrated RTL communication fabric.

1. **Top-level RTL wrapper validation**  
   Test the existing wrapper and verify its interface behaviour.

2. **Open-source SoC integration**  
   Identify suitable interfaces between the communication fabric and components of an open-source SoC, including candidate platforms such as Ibex.

3. **Component-level RTL integration**  
   Establish communication paths between selected SoC components through the neuromorphic communication fabric.

4. **Complete RTL implementation**  
   Develop and connect the remaining RTL blocks required to implement the multi-spike communication architecture.

5. **RTL verification**  
   Verify the integrated RTL for functional correctness, communication behaviour, and relevant system-level properties.

6. **Complete SoC-level demonstration**  
   Demonstrate the neuromorphic communication fabric operating as an integrated communication subsystem within an open-source SoC environment.

