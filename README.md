# ZERO: Zombie Emergency Route Optimizer

ZERO is a console-based C++ data structures project that models a campus as a network of rooms, corridors, stairwells, and exits. It finds evacuation routes and simulates how an outbreak and rescue operation unfold over time.

## Features

- Display the campus locations, corridors, and current outbreak status.
- Find the fastest safe route to an exit using Dijkstra's algorithm.
- Check whether a location can still reach an open exit using breadth-first search (BFS).
- Barricade a corridor to block both movement and outbreak spread.
- Simulate an outbreak, rescue-team dispatch, evacuation, exit queues, and route changes as locations become unsafe.
- View room and exit logs, sort room results, search results by room code, and compare simulation runs from the current session.
- Save an outbreak log and an evacuation report after each simulation.

The project implements data structures including a dynamic array, linked list,
queue, binary-heap priority queue, and hash table. It also includes sorting and
searching algorithms used by the application.

## Project layout

```text
DS Project/
├── README.md
├── .gitignore
├── Report/
│   └── Final_Project_Report.docx
└── ZERO/
    ├── main.cpp
    ├── Campus.h
    ├── DataStructures.h
    ├── Simulator.h
    ├── campus_map.txt
    ├── connections.txt
    ├── outbreak_log.txt
    └── evacuation_report.txt
```

## Requirements

- A C++ compiler with C++11 support, such as `g++` from MinGW-w64.

## Build and run

Open a terminal in the `ZERO` directory so the program can find its input files:

```powershell
cd "ZERO"
g++ -std=c++11 main.cpp -o ZERO.exe
.\ZERO.exe
```

Keep `campus_map.txt` and `connections.txt` in the current working directory when launching the executable. The program loads them at startup.

## Using the program

Choose an action from the interactive menu:

| Option | Action |
| --- | --- |
| 1 | Show the campus map |
| 2 | Find the fastest safe route from a location |
| 3 | Check whether a location, or all rooms, can reach an exit |
| 4 | Barricade a corridor between two directly connected locations |
| 5 | Reload the campus map and connections from their files |
| 6 | Run an outbreak and evacuation simulation |
| 7 | View the evacuation log, sorted by a selected criterion |
| 8 | Search the latest run's room log by room code |
| 9 | Compare simulation runs from the current session |
| 0 | Exit |

Location codes are listed in the map display. For a simulation, enter an outbreak origin and choose the spread interval and the number of rescue teams that can be sent per minute. Blank input at the origin prompt cancels the run;
the interval and team-count prompts have defaults.

## Input files

Both data files are plain text. Blank lines and lines beginning with `#` are ignored. Fields are comma-separated; do not include commas inside field values.

### `campus_map.txt`

Each data line has four fields:

```text
code,name,type,value
```

- `code`: unique location code, such as `R101` or `E1`.
- `name`: human-readable location name.
- `type`: `ROOM`, `HALL`, `STAIR`, or `EXIT`.
- `value`: number of people in a room; exit throughput in people per minute for an exit; `0` for halls and stairs.

### `connections.txt`

Each data line has three fields:

```text
from,to,minutes
```

Connections are undirected: one line creates a corridor in both directions. Both location codes must exist in the map, and travel time must be a positive whole number of minutes.

## Generated files

After each simulation, the program writes these files in its current working directory, replacing the previous contents:

- `outbreak_log.txt` — outbreak events as minute, location code, name, type, and event note.
- `evacuation_report.txt` — summary, room and exit results, fastest routes, and the simulation timeline.

The sample campus data and sample output files are included in `ZERO/`.
