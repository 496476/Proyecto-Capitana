# Proyecto-Capitana
# Naval Fleet Simulation

## Overview

University project developed in C that simulates a naval environment in which multiple ships navigate a map, collect resources and interact with each other.

The main objective of this project is to apply operating system concepts, focusing on process management and inter-process communication (IPC) in Linux.

## Main Features

- Creation and management of multiple processes.
- Random and captain-controlled navigation modes.
- Inter-process communication using pipes, named pipes (FIFOs) and signals.
- Ship movement and resource management.
- Collision detection and interaction between ships.
- Dynamic map loading and memory management.

## Technologies

- C
- Linux
- POSIX system calls
- Inter-process communication (IPC)
- GCC
- Makefile

## Project Structure

- `captain.c`: Fleet and process management.
- `ship.c`: Ship behaviour, movement and resources.
- `ursula.c`: Coordination and interaction between ships.
- `map.c` / `map.h`: Map management.
- `Makefile`: Compilation automation.

## Compilation and Execution

Compile the project:

`make`

Launch Ursula:

`./ursula --name myfifo`

Launch the captain in random mode:

`./captain --map map.txt --name captain1 --random --ursula myfifo`

Launch the captain in controlled mode:

`./captain --map map.txt --name captain1 --ursula myfifo`

## Academic Context

Developed as a collaborative university project focused on operating systems, concurrent processes and inter-process communication.
