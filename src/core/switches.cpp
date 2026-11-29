#include "switches.h"
#include "physics.h"
#include "util.h"

// Door lock mechanics, lifts, and cabinet verification without structures

// ===========================================================================
//  OUR CODE STARTS HERE

// Lift 1 runs unconditionally, but only between Floors 1 and 2.
bool canUseLift1(int fromFloor, int toFloor) {
    bool fromFloorServed = (fromFloor == 1 || fromFloor == 2);
    bool toFloorServed = (toFloor == 1 || toFloor == 2);
    return fromFloorServed && toFloorServed && fromFloor != toFloor;
}

// Lift 2 serves Floors 2, 4 and 5. It needs either normal operation
// (fuse installed + Lift Pass) or an emergency trip that is still unused.
bool canUseLift2(int fromFloor, int toFloor, bool lift2Operational, int emergencyTripsLeft) {
    bool fromFloorServed = (fromFloor == 2 || fromFloor == 4 || fromFloor == 5);
    bool toFloorServed = (toFloor == 2 || toFloor == 4 || toFloor == 5);
    if (!fromFloorServed || !toFloorServed || fromFloor == toFloor) return false;
    return lift2Operational || emergencyTripsLeft > 0;
}

// The locked door on Floor 3 opens for anyone carrying the Master Key.
bool unlockFloor3Door(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount) {
    return hasItem(inventory, inventoryCount, ENT_MASTER_KEY);
}

// Moves the Fuse from the inventory into the Control Panel.
bool installFuseControlPanel(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                             bool objectives[NUM_OBJECTIVES], int& score) {
    if (objectives[OBJ_FUSE_INSTALLED]) return false;
    if (!removeItem(inventory, inventoryCount, ENT_FUSE)) return false;
    objectives[OBJ_FUSE_INSTALLED] = true;
    applyScoreDelta(score, SCORE_INSTALL_FUSE);
    return true;
}

// The code is accepted only after all three clue digits have been found.
bool verifyCabinetCode(const char* enteredCode, const bool objectives[NUM_OBJECTIVES]) {
    if (enteredCode == nullptr) return false;
    if (!objectives[OBJ_CLUE_4] || !objectives[OBJ_CLUE_2] || !objectives[OBJ_CLUE_7]) {
        return false;
    }
    return stringEquals(enteredCode, cabinet_secretCode);
}
