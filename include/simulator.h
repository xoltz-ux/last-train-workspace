#ifndef SIMULATOR_H
#define SIMULATOR_H

#include "state.h"

// Lifecycle controllers using primitive variables
void runSimulation(int& playerFloor, int& playerRoom,
                   int& energy, int& time, int& score,
                   char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                   bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                   char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                   char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]);

bool handleMoveCommand(int targetFloor, int targetRoom,
                       int& currentFloor, int& currentRoom,
                       int& energy, int& time,
                       const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                       const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                       int& emergencyTripsLeft, bool lift2Operational);

bool handleInspectCommand(int currentFloor, int currentRoom,
                          int& energy, int& time,
                          const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int entityCount,
                          bool objectives[NUM_OBJECTIVES], int& score);

bool handleCollectCommand(char itemSymbol, int currentFloor, int currentRoom,
                          int& energy, int& time, int& score,
                          char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int& entityCount,
                          char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                          bool objectives[NUM_OBJECTIVES]);

bool handleUseCommand(char itemSymbol, int currentFloor, int currentRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES]);

bool handleUnlockCabinetCommand(const char* code, int currentFloor, int currentRoom,
                                bool objectives[NUM_OBJECTIVES], int& score,
                                char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                                int& entityCount);

bool checkEndConditions(int energy, int time, const bool objectives[NUM_OBJECTIVES]);

// ===========================================================================
//  ADDED BY US: everything below this line is not in the skeleton.
//  The declarations above it are the skeleton's originals.
// ===========================================================================
// --- Shared by the console loop and the optional graphical front end ---

// Result of one typed command
const int cmdResult_rejected = 0;  // invalid: costs nothing
const int cmdResult_ok       = 1;  // action carried out
const int cmdResult_info     = 2;  // free command (map, help, save ...)
const int cmdResult_quit     = 3;  // player paused / left the game

int processCommand(const char* commandLine,
                   int& playerFloor, int& playerRoom,
                   int& energy, int& time, int& score,
                   char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                   bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                   const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                   char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]);

void recordAudit(char**& auditLog, int& auditCount, int& auditCapacity,
                 const char* commandText, int result,
                 int floor, int room, int energy, int time, int score);

void finishSession(bool gameOver,
                   int playerFloor, int playerRoom, int energy, int time, int score,
                   const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                   const bool objectives[NUM_OBJECTIVES], int emergencyTripsLeft,
                   const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                   const char* const* auditLog, int auditCount);

#endif // SIMULATOR_H
