#ifndef LOGGER_H
#define LOGGER_H

#include "state.h"

// State Persistence using primitive variables
bool saveGameStateToFile(const char* filename,
                         int playerFloor, int playerRoom,
                         int energy, int time, int score,
                         const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                         const bool objectives[NUM_OBJECTIVES], int emergencyTripsLeft,
                         const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                         const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]);

bool loadGameStateFromFile(const char* filename,
                           int& playerFloor, int& playerRoom,
                           int& energy, int& time, int& score,
                           char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                           bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                           char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                           int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]);

void writeGameSummaryReport(const char* filename,
                            int score, int remainingEnergy, int remainingTime,
                            const bool objectives[NUM_OBJECTIVES], bool victory);

// ===========================================================================
//  ADDED BY US: everything below this line is not in the skeleton.
//  The declarations above it are the skeleton's originals.
// ===========================================================================
// Session audit: a dynamically allocated, growing list of text lines.
// entries is an array of pointers; each pointer owns one heap-allocated line.
bool appendAuditEntry(char**& entries, int& count, int& capacity, const char* text);
void freeAuditLog(char**& entries, int& count, int& capacity);
bool appendSessionAudit(const char* filename, const char* const* entries, int count);

// True when the save file holds a game that has already been won or lost
bool isSavedGameFinished(const char* filename);

#endif // LOGGER_H