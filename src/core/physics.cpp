#include "physics.h"
#include "switches.h"
#include "util.h"

// Movement validation and resource adjustments without structures

// Staircases: { lowerFloor, lowerRoom, upperFloor, upperRoom }
static const int stair_count = 3;
static const int stair_table[stair_count][4] = {
    { 1, 1, 2, 1 },   // S1
    { 2, 1, 3, 1 },   // S2
    { 4, 1, 5, 1 }    // S3
};

// Lift 2 stops: { floor, room }. Floor 3 is bypassed.
static const int liftTwo_stopCount = 3;
static const int liftTwo_stops[liftTwo_stopCount][2] = {
    { 2, 4 }, { 4, 4 }, { 5, 4 }
};

static bool isLift2Stop(int floor, int room) {
    for (int i = 0; i < liftTwo_stopCount; i++) {
        if (liftTwo_stops[i][0] == floor && liftTwo_stops[i][1] == room) return true;
    }
    return false;
}

// Lift 1 is drawn on the map between R2 and R3, so both rooms can board it.
static bool isLift1Stop(int floor, int room,
                        const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    return (room == 2 || room == 3) && horizontalConn[floor - 1][1] == conn_liftOne;
}

// Returns true when one action can take the player from one room to the other.
// outConnType tells the caller which kind of passage it is.
bool isDirectlyConnected(int fromF, int fromR, int toF, int toR,
                         const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                         char& outConnType) {
    outConnType = CONN_NONE;
    if (!isValidRoom(fromF, fromR) || !isValidRoom(toF, toR)) return false;
    if (fromF == toF && fromR == toR) return false;

    // Same floor: only neighbouring rooms joined by a door, window or locked door.
    if (fromF == toF) {
        int difference = fromR - toR;
        if (difference != 1 && difference != -1) return false;
        int leftRoom = (fromR < toR) ? fromR : toR;
        char conn = horizontalConn[fromF - 1][leftRoom - 1];
        if (conn == CONN_DOOR || conn == CONN_WINDOW || conn == CONN_LOCKED_DOOR) {
            outConnType = conn;
            return true;
        }
        return false;
    }

    // Different floors: staircases first.
    for (int i = 0; i < stair_count; i++) {
        bool goingUp = stair_table[i][0] == fromF && stair_table[i][1] == fromR &&
                       stair_table[i][2] == toF && stair_table[i][3] == toR;
        bool goingDown = stair_table[i][2] == fromF && stair_table[i][3] == fromR &&
                         stair_table[i][0] == toF && stair_table[i][1] == toR;
        if (goingUp || goingDown) {
            outConnType = conn_stairs;
            return true;
        }
    }

    if (isLift2Stop(fromF, fromR) && isLift2Stop(toF, toR)) {
        outConnType = conn_liftTwo;
        return true;
    }

    if (canUseLift1(fromF, toF) && isLift1Stop(fromF, fromR, horizontalConn) &&
        isLift1Stop(toF, toR, horizontalConn)) {
        outConnType = conn_liftOne;
        return true;
    }
    return false;
}

// Checks the access rule of a passage (key, lift repair, emergency trips).
bool canTraverse(int targetFloor, int targetRoom, char connType,
                 const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                 int emergencyTripsLeft, bool lift2Operational) {
    if (!isValidRoom(targetFloor, targetRoom)) return false;
    switch (connType) {
        case CONN_DOOR:
        case CONN_WINDOW:
        case conn_stairs:
        case conn_liftOne:
            return true;
        case CONN_LOCKED_DOOR:
            return unlockFloor3Door(inventory, inventoryCount);
        case conn_liftTwo:
            if (lift2Operational) return true;
            return emergencyTripsLeft > 0 &&
                   hasItem(inventory, inventoryCount, ENT_EMERGENCY_CARD);
        default:
            return false;
    }
}

// Energy and Time always stay inside 0..MAX.
void applyResourceDelta(int& energy, int& time, int deltaEnergy, int deltaTime) {
    energy = clampInt(energy + deltaEnergy, 0, MAX_ENERGY);
    time = clampInt(time + deltaTime, 0, MAX_TIME);
}

void applyScoreDelta(int& score, int deltaScore) {
    score = clampInt(score + deltaScore, 0, score_max);
}

bool hasItem(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount, char itemSymbol) {
    for (int i = 0; i < inventoryCount && i < MAX_INVENTORY_CAPACITY; i++) {
        if (inventory[i] == itemSymbol) return true;
    }
    return false;
}

bool addItem(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount, char itemSymbol) {
    if (inventoryCount < 0 || inventoryCount >= MAX_INVENTORY_CAPACITY) return false;
    inventory[inventoryCount] = itemSymbol;
    inventoryCount++;
    return true;
}

// Removes one copy of the item and closes the gap it leaves.
bool removeItem(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount, char itemSymbol) {
    for (int i = 0; i < inventoryCount && i < MAX_INVENTORY_CAPACITY; i++) {
        if (inventory[i] != itemSymbol) continue;
        for (int j = i; j < inventoryCount - 1; j++) {
            inventory[j] = inventory[j + 1];
        }
        inventoryCount--;
        inventory[inventoryCount] = ENT_NONE;
        return true;
    }
    return false;
}
