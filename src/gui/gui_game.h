#ifndef GUI_GAME_H
#define GUI_GAME_H

#include "state.h"

// Connects the graphical version to the unchanged game logic.
// Every action goes through processCommand(), exactly like the console game,
// so the rules, the audit log, saving and the summary report stay identical.

// What kind of command the player typed in the command box
const int typed_game     = 0;   // normal game command: send to processCommand
const int typed_help     = 1;   // help: show the help screen
const int typed_menu     = 2;   // quit / pause: open the pause menu
const int typed_onScreen = 3;   // map, status, look ...: already visible on screen
int classifyTypedCommand(const char* line);

// Message log shown in the panel (newest last)
void clearMessageLog();
void addLogMessage(const char* text);
int getLogCount();
const char* getLogLine(int index);

// Everything printed with cout between these two calls goes into the log.
void beginCapture();
void endCapture();

// Runs one command through processCommand, records it in the audit log and
// starts the matching animations, sounds and pop-ups.
// Returns the cmdResult_ value from processCommand.
int runGuiCommand(const char* command,
                  int& playerFloor, int& playerRoom,
                  int& energy, int& time, int& score,
                  char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                  bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                  const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                  char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                  int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                  char**& auditLog, int& auditCount, int& auditCapacity);

// Keyboard shortcuts: build the command text for a key press.
// They return false (and write a hint to the log) when there is nothing to do.
const int dir_left  = 0;
const int dir_right = 1;
const int dir_up    = 2;
const int dir_down  = 3;
bool buildMoveCommand(int direction, int playerFloor, int playerRoom,
                      const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                      char* command, int commandSize);
bool buildCollectCommand(int playerFloor, int playerRoom, const bool objectives[NUM_OBJECTIVES],
                         const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                         const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                         char* command, int commandSize);
bool buildUseCommand(int playerFloor, int playerRoom, const bool objectives[NUM_OBJECTIVES],
                     const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                     const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                     const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                     char* command, int commandSize);

// Clicking an item in the room: returns false when the cabinet is still
// locked (the caller then opens the command box with "unlock ").
bool buildItemClickCommand(char itemSymbol, const bool objectives[NUM_OBJECTIVES],
                           char* command, int commandSize);

#endif // GUI_GAME_H
