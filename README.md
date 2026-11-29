# The Last Train - Programming Fundamentals Project (Procedural / No Structs)

CS-1002: Programming Fundamentals (AI & DS)

## Architecture Overview
This project strictly follows primitive procedural programming concepts:
- **No Structs / No OOP**: All variables, game statuses, inventory, and building rooms are stored in primitive types (`int`, `char`, `bool`) and multi-dimensional parallel arrays.
- `include/`: Modular C++ header definitions (`config.h`, `state.h`, `level.h`, `simulator.h`, `physics.h`, `switches.h`, `logger.h`, `util.h`, `viewer_iface.h`).
- `src/core/`: Modular implementation files.
- `data/`: Building map (`building.txt`), configuration (`initial-state.txt`) and test command files (`test_*.txt`).
- `out/`: Runtime save states (`savegame.txt`) and session summary reports (`game_summary.txt`).
- `docs/`: Blueprint diagrams (`Project_Diagram.jpg`) and documentation.

## Build Instructions (g++ C++17)
```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/core/*.cpp -o last_train
./last_train
```
Run from the project root so that `data/` and `out/` are found. At the start, type `new` and a starting room (e.g. `F1-R1`), or `resume`. Type `help` in the game to see all commands.

## Verifying Deterministic Output
Run the same command file twice and compare the results:
```bash
./last_train < data/test_victory.txt > run1.txt
cp out/game_summary.txt summary1.txt
./last_train < data/test_victory.txt > run2.txt
cmp run1.txt run2.txt && cmp out/game_summary.txt summary1.txt && echo IDENTICAL
```
In Windows Command Prompt:
```bat
last_train.exe < data\test_victory.txt > run1.txt
copy out\game_summary.txt summary1.txt
last_train.exe < data\test_victory.txt > run2.txt
fc run1.txt run2.txt && fc out\game_summary.txt summary1.txt
```

Other test files in `data/`: `test_defeat.txt`, `test_invalid.txt`, `test_emergency.txt`, and `test_resume_part1.txt` followed by `test_resume_part2.txt`.

**Note:** Time starts at 100 instead of the brief's 50 (set in `config.h` and `data/initial-state.txt`), because the full mission cannot be completed from F1-R1 with 50 Time.
