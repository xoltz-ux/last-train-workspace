#include "viewer_iface.h"
#include "level.h"
#include "physics.h"
#include "util.h"
#include <fstream>
#include <iostream>

using namespace std;

// Terminal UI and dashboard rendering using primitive parameters

// ===========================================================================
//  OUR CODE STARTS HERE

static const int meterBar_width = 20;

// Draws a text meter such as [##########----------] 50/100
static void printBar(const char* label, int value, int maxValue) {
    int filledCells = 0;
    if (maxValue > 0) filledCells = clampInt(value * meterBar_width / maxValue, 0, meterBar_width);
    cout << label << " [";
    for (int i = 0; i < meterBar_width; i++) {
        if (i < filledCells) cout << '#';
        else cout << '-';
    }
    cout << "] " << value << "/" << maxValue;
}

void renderDashboard(int playerFloor, int playerRoom, int energy, int time, int score,
                     const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                     int emergencyTripsLeft) {
    cout << "\n--------------------------------------------------------------\n";
    cout << " Location: F" << playerFloor << "-R" << playerRoom
              << " (" << getRoomName(playerFloor, playerRoom) << ")"
              << "    Score: " << score << "/" << score_max << "\n";
    cout << " ";
    printBar("Energy", energy, MAX_ENERGY);
    cout << "\n ";
    printBar("Time  ", time, MAX_TIME);
    cout << "\n Inventory (" << inventoryCount << "/" << MAX_INVENTORY_CAPACITY << "): ";
    if (inventoryCount <= 0) {
        cout << "empty";
    }
    for (int i = 0; i < inventoryCount && i < MAX_INVENTORY_CAPACITY; i++) {
        if (i > 0) cout << ", ";
        const char* itemName = getEntityName(inventory[i]);
        if (inventory[i] == ENT_CABINET_TRAIN_KEY) itemName = "Train Key";
        cout << itemName << " " << inventory[i];
    }
    cout << "\n";
    if (emergencyTripsLeft > 0) {
        cout << " Emergency Lift 2 trips left: " << emergencyTripsLeft << "\n";
    }
    cout << "--------------------------------------------------------------\n";
}

void renderRoomDetails(int floor, int room,
                       const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                       int entityCount) {
    if (!isValidRoom(floor, room)) return;
    cout << " In this room: ";
    if (entityCount <= 0) {
        cout << "nothing";
    }
    for (int itemIdx = 0; itemIdx < entityCount && itemIdx < MAX_ENTITIES_PER_ROOM; itemIdx++) {
        char itemSymbol = roomEntities[floor - 1][room - 1][itemIdx];
        if (itemIdx > 0) cout << ", ";
        cout << "[" << itemSymbol << "] " << getEntityName(itemSymbol);
    }
    cout << "\n";
}

// Lists every room that can be entered from here in one action.
void renderExits(int floor, int room,
                 const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    cout << " Exits: ";
    int exitsShown = 0;
    for (int targetFloor = 1; targetFloor <= NUM_FLOORS; targetFloor++) {
        for (int targetRoom = 1; targetRoom <= ROOMS_PER_FLOOR; targetRoom++) {
            char connType = CONN_NONE;
            if (!isDirectlyConnected(floor, room, targetFloor, targetRoom, horizontalConn, connType)) continue;
            if (exitsShown > 0) cout << ", ";
            cout << "F" << targetFloor << "-R" << targetRoom << " (";
            switch (connType) {
                case CONN_DOOR:        cout << "door"; break;
                case CONN_WINDOW:      cout << "window"; break;
                case CONN_LOCKED_DOOR: cout << "locked door"; break;
                case conn_stairs:      cout << "stairs"; break;
                case conn_liftOne:       cout << "Lift 1"; break;
                case conn_liftTwo:       cout << "Lift 2"; break;
                default:               cout << "passage"; break;
            }
            cout << ")";
            exitsShown++;
        }
    }
    if (exitsShown == 0) cout << "none";
    cout << "\n";
}

// Prints the original blueprint from building.txt and marks the player's
// room with [P]. Items are shown where they were at the start of the game.
void renderAsciiBuilding(int playerFloor, int playerRoom) {
    ifstream file(buildingFile_path);
    if (!file.is_open()) {
        cout << "The blueprint file " << buildingFile_path << " could not be opened.\n";
        return;
    }
    char line[MAX_LINE_LEN];
    while (readLine(file, line, MAX_LINE_LEN)) {
        int lineLength = stringLength(line);
        for (int column = 0; column + 8 < lineLength; column++) {
            bool isPlayerLabel = line[column] == 'F' && line[column + 1] == '0' + playerFloor &&
                                 line[column + 2] == '-' && line[column + 3] == 'R' &&
                                 line[column + 4] == '0' + playerRoom;
            bool hasSpaceForMarker = line[column + 6] == ' ' && line[column + 7] == ' ' &&
                                 line[column + 8] == ' ';
            if (isPlayerLabel && hasSpaceForMarker) {
                line[column + 6] = '[';
                line[column + 7] = 'P';
                line[column + 8] = ']';
                break;
            }
        }
        cout << line << "\n";
    }
    cout << "[P] = you. Items are drawn at their starting positions.\n";
}

// Draws the building from the live arrays, so collected items disappear.
void renderLiveBuilding(int playerFloor, int playerRoom,
                        const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                        const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                        const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    const char* floorDivider = "      +-----------+-----------+-----------+-----------+";
    cout << "\n";
    for (int floor = NUM_FLOORS; floor >= 1; floor--) {
        cout << floorDivider << "\n";

        // Label row: room names, the player marker and the connectors.
        cout << "  F" << floor << "  |";
        for (int room = 1; room <= ROOMS_PER_FLOOR; room++) {
            bool playerHere = (floor == playerFloor && room == playerRoom);
            cout << " F" << floor << "-R" << room << ' ';
            if (playerHere) cout << "[P] ";
            else cout << "    ";
            if (room < ROOMS_PER_FLOOR) {
                char connector = horizontalConn[floor - 1][room - 1];
                if (connector == CONN_NONE) cout << '|';
                else cout << connector;
            } else {
                cout << '|';
            }
        }
        if (floor == 2 || floor == 4 || floor == 5) cout << " <-- Lift 2";
        cout << "\n";

        // Item row: the symbols that are still in each room.
        cout << "      |";
        for (int room = 1; room <= ROOMS_PER_FLOOR; room++) {
            int itemCount = clampInt(entityCounts[floor - 1][room - 1], 0, MAX_ENTITIES_PER_ROOM);
            int charsPrinted = 1;
            cout << ' ';
            for (int itemIdx = 0; itemIdx < itemCount; itemIdx++) {
                cout << roomEntities[floor - 1][room - 1][itemIdx] << ' ';
                charsPrinted += 2;
            }
            for (int padColumn = charsPrinted; padColumn < 11; padColumn++) cout << ' ';
            cout << '|';
        }
        cout << "\n";
    }
    cout << floorDivider << "\n";
    cout << " [P] you   D door   W window   L locked door   # wall   1 Lift 1 shaft\n";
    cout << " Stairs: F1-R1<->F2-R1, F2-R1<->F3-R1, F4-R1<->F5-R1\n";
    cout << " Lift 1: F1-R2/R3 <-> F2-R2/R3      Lift 2: F2-R4, F4-R4, F5-R4\n";
}

void renderObjectivesChecklist(const bool objectives[NUM_OBJECTIVES]) {
    cout << "\n Objectives\n";
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        if (i == OBJ_MISSION_FAILED) continue;
        cout << "  ";
        if (objectives[i]) cout << "[X] ";
        else cout << "[ ] ";
        cout << getObjectiveName(i);
        if (getObjectivePoints(i) > 0) cout << " (+" << getObjectivePoints(i) << ")";
        cout << "\n";
    }
}
