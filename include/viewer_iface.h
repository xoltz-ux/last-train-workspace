#ifndef VIEWER_IFACE_H
#define VIEWER_IFACE_H

#include "state.h"

// Terminal Visualization using primitive variables
void renderDashboard(int playerFloor, int playerRoom, int energy, int time, int score,
                     const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                     int emergencyTripsLeft);

void renderRoomDetails(int floor, int room,
                       const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                       int entityCount);

void renderAsciiBuilding(int playerFloor, int playerRoom);
void renderObjectivesChecklist(const bool objectives[NUM_OBJECTIVES]);

// ===========================================================================
//  ADDED BY US: everything below this line is not in the skeleton.
//  The declarations above it are the skeleton's originals.
// ===========================================================================
// Live views built from the current game arrays
void renderLiveBuilding(int playerFloor, int playerRoom,
                        const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                        const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                        const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]);

void renderExits(int floor, int room,
                 const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]);

#endif // VIEWER_IFACE_H
