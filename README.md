# Train-Scheduler

Concurrent train scheduling simulator implemented in C using POSIX threads.

## Overview

This project simulates an automated railway control system in which multiple trains compete for access to a shared main track.
Each train is represented by a thread, and the system must schedule trains according to a strict set of priority, direction, and fairness rules.

The simulator models real operating system concerns such as:
- thread coordination
- mutual exclusion
- priority-based scheduling
- deadlock avoidance
- starvation prevention

Only one train may occupy the main track at any given time.

## Problem Description

Trains approach a single main track from two directions (Eastbound and Westbound).  
Each train must:
1. Load cargo at its station
2. Wait for permission to cross the main track
3. Cross the track
4. Exit the system

All trains begin loading simultaneously at simulation time 0. Loading and crossing durations are simulated using timed thread sleeps.

## Train Model

Each train is represented by a thread and has the following attributes:

- **Train ID**: unique integer assigned by input order
- **Direction**:
  - Eastbound (from West station → East station)
  - Westbound (from East station → West station)
- **Priority**:
  - High priority (uppercase input)
  - Low priority (lowercase input)
- **Loading Time**: time required before the train is ready to depart
- **Crossing Time**: time required to traverse the main track

Time values are measured in tenths of a second.

## Specs
- **Language**: C
- **Concurrency**: POSIX threads (`pthread`)
- **Synchronization**:
  - Mutexes for shared state protection
  - Condition variables for scheduling coordination
- **Deadlock Avoidance**:
  - Strict resource-acquisition ordering
  - Controlled signaling between waiting threads
- **Fairness**:
  - Direction alternation logic prevents starvation

The simulator was tested on Linux systems consistent with university ECS environments.

## Scheduling Rules

The automated control system enforces the following rules:

1. **Mutual Exclusion**
   - Only one train may be on the main track at a time.

2. **Loading Constraint**
   - Only trains that have completed loading may be scheduled.

3. **Priority Scheduling**
   - High-priority trains are always scheduled before low-priority trains.

4. **Tie-Breaking Rules**
   - If multiple loaded trains have the same priority:
     - **Same direction**:
       - The train that finished loading first crosses first.
       - If tied, the train appearing earlier in the input file is chosen.
     - **Opposite directions**:
       - The train traveling in the opposite direction of the last dispatched train is chosen.
       - If no train has crossed yet, Westbound trains are favored.

5. **Starvation Prevention**
   - If two trains in the same direction cross consecutively, a waiting train in the opposite direction must be given an opportunity to cross (if one exists).

## Input Format

The simulator accepts a single command-line argument: the input file describing trains.

Each line of the input file specifies one train.

example input:

    e 10 6 # eastbound train, low priority, loading time = 10ms, crossing time = 6ms
    W 6 7 # westbound train, high priority, loading time = 6ms, crossing time = 7ms
    E 3 10 # eastbound train, high priorty, loading time = 3ms, crossing time = 10ms

## Build & Run

```bash
make
./mts <input_file>
