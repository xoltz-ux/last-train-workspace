# The Last Train - Programming Fundamentals Project (Procedural / No Structs)

CS-1002: Programming Fundamentals (AI & DS)

## Architecture Overview
This project strictly follows primitive procedural programming concepts:
- **No Structs / No OOP**: All variables, game statuses, inventory, and building rooms are stored in primitive types (`int`, `char`, `bool`) and multi-dimensional parallel arrays.
- **No STL containers or `std::string`**: text is handled with `char` arrays and hand-written helpers in `util.cpp`. Only `<iostream>` and `<fstream>` are used.
- `include/`: Modular C++ header definitions (`config.h`, `state.h`, `level.h`, `simulator.h`, `physics.h`, `switches.h`, `logger.h`, `util.h`, `viewer_iface.h`).
- `src/core/`: Modular implementation files.
- `data/`: Building map (`building.txt`), configuration (`initial-state.txt`) and test command files (`test_*.txt`).
- `out/`: Runtime save states (`savegame.txt`) and session summary reports (`game_summary.txt`).
- `docs/`: Blueprint diagrams (`Project_Diagram.jpg`) and documentation.

| File | Responsibility |
|---|---|
| `level.cpp` | Parses the ASCII map and the initial state; validates the starting room by reachability |
| `physics.cpp` | Room connectivity, access rules, Energy/Time clamping, inventory array |
| `switches.cpp` | Lift 1 / Lift 2 rules, locked door, fuse installation, cabinet code |
| `simulator.cpp` | Start menu, command loop, command handlers, win/loss check |
| `logger.cpp` | `savegame.txt`, `game_summary.txt`, dynamically allocated session audit |
| `viewer_iface_core.cpp` | Dashboard, room view, live map, blueprint, objectives checklist |
| `util.cpp` | String, number and input helpers |

## Build Instructions (g++ C++17)
```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/core/*.cpp -o last_train
./last_train
```
Run the program from the project root so that `./data` and `./out` are found. The `out/` folder must exist.

## How to Play
At the start, type `new` (then a starting room such as `F1-R1`) or `resume`.

| Command | Effect | Cost (Energy / Time) |
|---|---|---|
| `move F2-R1` (or just `F2-R1`) | Go to a directly connected room | door or stairs 2/1, window 3/2, lift 4/3 |
| `inspect` | Search the room; notes clue digits | 1/1 |
| `collect <item>` | Pick up by symbol or name (`collect <`, `collect key`) | 1/1 |
| `use <item>` | `use fuse`, `use medkit`, `use carrier`, `use trainkey` | 1/1 |
| `unlock 427` | Open the cabinet in F5-R1 (needs all three clues) | 1/1 |
| `look` / `exits`, `map`, `blueprint`, `status`, `objectives`, `help` | Information | free |
| `save`, `load` | Write / read `out/savegame.txt` | free |
| `quit` | Pause: save and leave. Continue later with `resume` | free |

Energy Packs (+25 Energy), the Emergency Toolkit (+15 Energy) and the Observation Token (+15 Time) take effect when collected. Rejected or invalid commands cost nothing.

**Winning:** rescue the passenger (Medical Kit in F4-R1), secure the cat (Cat Carrier in F3-R3), start the train with the Train Key in F5-R2 and be on the platform. **Losing:** Energy or Time reaches 0 first.

## Verifying Deterministic Output
The same commands always give the same result. Each test file in `data/` is a list of commands:
```bash
./last_train < data/test_victory.txt > run1.txt
cp out/game_summary.txt summary1.txt
./last_train < data/test_victory.txt > run2.txt
cmp run1.txt run2.txt && cmp out/game_summary.txt summary1.txt && echo IDENTICAL
```
| Test file | What it shows |
|---|---|
| `test_victory.txt` | Full 520-point win from F1-R1 (Energy 28, Time 25 left) |
| `test_defeat.txt` | Defeat by running out of Energy |
| `test_invalid.txt` | Bad menu choices, bad rooms, blocked moves, unknown commands |
| `test_emergency.txt` | Emergency Access Card: exactly 3 trips on Lift 2 |
| `test_resume_part1.txt` then `test_resume_part2.txt` | Save, quit, resume: ends in the same state as `test_victory.txt` |

## Assumptions (where the brief and the skeleton disagree or are silent)
1. **Time starts at 100 and is capped at 100.** The brief clamps Energy and Time to 0..100; the skeleton had 50. The sample winning run from F1-R1 spends 90 Time (it ends with 25 left after the +15 token), so a start of 50 cannot be won. Changed in `config.h` and `data/initial-state.txt` only.
2. **Lift 1** carries the player from F1-R2 or F1-R3 to F2-R2 or F2-R3 (and back). It does not link R2 and R3 on the same floor.
3. **Locked door:** passing needs the Master Key in the inventory; there is no separate unlock action.
4. **Consumables** apply only the bonus in the brief's table (for example +25 Energy, 0 Time) and do not also pay the pickup cost.
5. **Clue digits** are found with `inspect`; other items can be collected without inspecting first.
6. **Lift 2** runs normally once the Fuse is installed and the Lift Pass is carried. Before that, each trip uses one of the 3 emergency trips.
7. **The train** can be prepared at any time with the Train Key, but the game is only won when the passenger and the cat are also safe.
8. **Starting rooms** F3-R2, F3-R3, F3-R4, F4-R3 and F4-R4 are refused, because the rest of the building cannot be reached from them.
