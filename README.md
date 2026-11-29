# Intelligent Warehouse Robot and Automated Order Fulfillment System

A console-based, menu-driven C++ system that simulates an automated e-commerce warehouse: it manages the
warehouse layout, product inventory, customer orders, a robot fleet, picking-plan generation, order execution,
battery charging, and an undo history.

> **Course:** CL2001 - Data Structures (BCS-3, Fall 2026) &nbsp;|&nbsp; **Type:** Semester Project

All core data structures are implemented **manually**. No STL containers (`vector`, `list`, `map`, `set`,
`stack`, `queue`, `priority_queue`, ...) are used in the core logic, and memory is managed with `new` / `delete`
and destructors.

---

## Table of Contents
- [Features](#features)
- [Data Structures and Algorithms](#data-structures-and-algorithms)
- [Project Structure](#project-structure)
- [Getting Started](#getting-started)
- [Input Files](#input-files)
- [Using the Program](#using-the-program)
- [Key Rules and Design Decisions](#key-rules-and-design-decisions)
- [Sample Dataset](#sample-dataset)
- [Team](#team)
- [Git Workflow](#git-workflow)

---

## Features

| Module | Description |
|---|---|
| **1. Warehouse Layout** | Undirected weighted graph; add/remove/block/reopen pathways; BFS connectivity; Dijkstra shortest route (blocked pathways ignored). |
| **2. Inventory** | AVL tree of products; each product has a linked list of racks, each rack a linked list of reservations; deterministic rack-allocation rule; low-stock report. |
| **3. Orders** | Order list with item lists; first-come-first-served queue; cancel from anywhere in the queue; duplicate-ID and quantity validation. |
| **4. Robot Fleet** | Base class `Robot` with `Picker`, `Carrier`, `HeavyDuty`; type-specific capacity and eligibility rules; maintenance mode. |
| **5. Planning** | Nearest-reachable-rack heuristic, multi-trip splitting, per-leg battery estimation, robot selection rule, all-or-nothing stock reservation. |
| **6. Execution** | Trip-by-trip execution; validate-then-apply; no double deduction; route recalculation; cancel assignment. |
| **7. Charging** | Stations with slots and per-station FIFO waiting queues; nearest reachable station; automatic start of the next queued robot. |
| **8. Undo** | Manual stack for quantity updates, pathway blocks and robot maintenance; unsafe undos are rejected without changing state. |

---

## Data Structures and Algorithms

| Structure / Algorithm | Used for |
|---|---|
| Graph (adjacency list) | Warehouse layout |
| AVL tree | Product indexing |
| Singly linked lists | Racks, reservations, orders, order items, robots, plan trips/visits/picks, routes |
| Queue (linked list) | Pending orders, charging waiting lists, BFS |
| Stack (linked list) | Undo history |
| BFS | Reachability between two locations |
| Dijkstra (O(V^2), array based) | Shortest weighted routes, planning, charger selection |

**Battery model**

```
consumption of a leg = distance x rate x (1 + 0.5 x carriedWeight / maxCapacity)
rates: Picker 0.20 | Carrier 0.25 | Heavy-duty 0.35
a plan may start only if battery >= total estimated consumption + 10
a robot needs charging below 20%
```

---

## Project Structure

```
.
├── main.cpp          # Main menu and one sub-menu per module
├── Warehouse.h       # File loading, planning, execution, charging and undo logic
├── Common.h          # Constants, validated input helpers, integer queue (BFS)
├── Graph.h           # Module 1: graph, BFS, Dijkstra, Path, DistMap
├── Inventory.h       # Module 2: AVL tree, racks, reservations, allocation
├── Orders.h          # Module 3: orders, items, FIFO order queue
├── Robots.h          # Module 4: Robot base class + derived types
├── Plan.h            # Picking plan (trips, rack visits, picks)
├── Charging.h        # Module 7: stations, slots, robot queues
├── History.h         # Module 8: undo stack
├── locations.txt     # Input data (see below)
├── pathways.txt
├── racks.txt
├── chargers.txt
├── products.txt
├── inventory.txt
├── robots.txt
└── orders.txt
```

---

## Getting Started

### Prerequisites
- Microsoft Visual Studio 2019 or later with the **Desktop development with C++** workload, **or**
- any compiler supporting C++11 (e.g. `g++`).

### Option A: Visual Studio
1. Create a new **Console App (C++)** project.
2. Remove the generated source file, then add `main.cpp` and all `.h` files (**Add > Existing Item**).
3. Make sure the `.txt` data files are in the program's working directory:
   **Project > Properties > Debugging > Working Directory** (or copy them next to the `.vcxproj`).
4. Press **F5** (or **Ctrl+F5**).

### Option B: Command line
```bash
git clone https://github.com/<owner>/<repo-name>.git
cd <repo-name>
g++ -std=c++11 -Wall -Wextra -o warehouse main.cpp
./warehouse            # Windows: warehouse.exe
```
Run the program from the folder that contains the `.txt` files.

On start-up you should see:
```
Loading warehouse data...
  Loaded 15 locations from locations.txt
  Loaded 23 pathways from pathways.txt
  ...
  Loaded 10 orders from orders.txt
```
If you see `Cannot open file`, the data files are not in the working directory.

---

## Input Files

Nothing is hardcoded. Blank lines and lines beginning with `#` are ignored; underscores in names are shown as
spaces. Invalid lines are rejected with a message and do not stop the program.

| File | Line format | Example |
|---|---|---|
| `locations.txt` | `ID TYPE NAME` | `L02 RACK Aisle_A1` |
| `pathways.txt` | `LOC_A LOC_B DISTANCE STATUS` | `L01 L02 4 OPEN` |
| `racks.txt` | `RACK_ID LOCATION_ID` | `RK01 L02` |
| `chargers.txt` | `CHARGER_ID LOCATION_ID SLOTS` | `C01 L10 2` |
| `products.txt` | `PRODUCT_ID NAME UNIT_WEIGHT_KG REORDER_LEVEL` | `P01 Small_Box 2.0 10` |
| `inventory.txt` | `PRODUCT_ID RACK_ID QUANTITY` | `P01 RK01 20` |
| `robots.txt` | `ROBOT_ID TYPE LOCATION BATTERY CAPACITY_KG` | `RB03 HEAVYDUTY L08 90 30` |
| `orders.txt` | `ORDER_ID CUSTOMER_ID PRODUCT:QTY ...` | `O105 CU05 P01:5 P02:4 P03:3` |

Identifier formats: location `L01`, rack `RK04`, product `P101`, robot `RB01`, charger `C01`, order `O101`,
customer `CU12`.

---

## Using the Program

The main menu has one entry per module:

```
1. Warehouse layout & pathways      5. Robot assignment & picking plan
2. Inventory & racks                6. Execute picking / delivery
3. Customer orders                  7. Battery & charging
4. Robot fleet                      8. History & undo
0. Exit
```

**Suggested walkthrough**
1. **Menu 1:** display the layout, then find the shortest route `L01 -> L08`.
2. Block pathway `L06-L08` and run the route again; Dijkstra selects the next-best route.
3. **Menu 5 > 1:** process the next order. Review the picking plan, confirm with `y` to reserve stock.
4. **Menu 6 (or answer `y` to "Execute now"):** run the trips; the order becomes `Completed`.
5. **Menu 3:** cancel a pending order and view the queue.
6. **Menu 7:** put a low-battery robot on a charger, queue a second robot, and complete charging.
7. **Menu 2 then 8:** update a rack quantity, then undo it.

---

## Key Rules and Design Decisions

- **Dijkstra tie-break:** equal distance -> fewer locations; if still equal, the predecessor finalised first wins
  (deterministic).
- **Rack allocation:** nearest rack that can supply the whole remaining quantity (ties: larger available quantity,
  then smaller RackID); otherwise take everything from the nearest rack and repeat.
- **Robot selection:** fewest trips -> smallest total distance -> smallest RobotID.
- **Capacity ranges:** Picker 1-15 kg, Carrier 15-30 kg, Heavy-duty 30-60 kg (the specification's ranges overlap;
  this is the documented choice).
- **Order status flow:** `Pending -> Reserved -> Assigned -> Partially Fulfilled / Completed`; `Cancelled` is allowed
  only for Pending, Reserved or Assigned orders that have not started a trip.
- **Safety:** all checks run before any data changes; collected picks carry a flag so nothing is deducted twice;
  executed trips are never placed on the undo stack.
- **Input safety:** every menu input is validated; the program does not crash on bad input.

---

## Sample Dataset

The supplied data satisfies the minimum requirements: 15 locations (2 packing, 2 charging, 10 rack locations),
10 products (several in multiple racks), 5 robots (Picker, Carrier and Heavy-duty), and 10 orders, including:

| Order | Purpose |
|---|---|
| O101 - O104 | Known arrival sequence (first come, first served) |
| O108 | Stock shortage (30 keyboards requested, 15 in stock) |
| O109 | 64 kg load, heavier than any single robot can carry in one trip (multi-trip plan) |

---

## Team

| Name | Roll Number | Contribution |
|---|---|---|
| Tayyba Fatima | 25F-0780 | Graph, BFS, Dijkstra, planning heuristic |
| Kiran Shahid | 25F-0601 | AVL tree, inventory, orders, FIFO queue |
| Mahida Nayyar | 25F-0795 | Robots, charging, undo, execution, menus |

**Section:** CS-3A

---

## Git Workflow

1. Never commit directly to `main`; create a branch: `git checkout -b feature/<name>-<task>`.
2. Commit small and often with clear messages: `git commit -m "Add comments to Dijkstra tie-break"`.
3. Push the branch and open a **Pull Request**; a teammate reviews and merges it.
4. Before new work: `git checkout main && git pull`.

---

*Developed for CL2001 - Data Structures, Fall 2026. Submitted work is the team's own.*
