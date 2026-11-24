#include "viewer_iface.h"
#include "level.h"
#include "physics.h"
#include "util.h"
#include <fstream>
#include <iostream>

// Terminal UI and dashboard rendering using primitive parameters

static const int meterBar_width = 20;

// Draws a text meter such as [##########----------] 50/100
static void printBar(const char* label, int value, int maxValue) {
    int filledCells = 0;
    if (maxValue > 0) filledCells = clampInt(value * meterBar_width / maxValue, 0, meterBar_width);
    std::cout << label << " [";
    for (int i = 0; i < meterBar_width; i++) std::cout << (i < filledCells ? '#' : '-');
    std::cout << "] " << value << "/" << maxValue;
}

void renderDashboard(int playerFloor, int playerRoom, int energy, int time, int score,
                     const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                     int emergencyTripsLeft) {
    std::cout << "\n--------------------------------------------------------------\n";
    std::cout << " Location: F" << playerFloor << "-R" << playerRoom
              << " (" << getRoomName(playerFloor, playerRoom) << ")"
              << "    Score: " << score << "/" << score_max << "\n";
    std::cout << " ";
    printBar("Energy", energy, MAX_ENERGY);
    std::cout << "\n ";
    printBar("Time  ", time, MAX_TIME);
    std::cout << "\n Inventory (" << inventoryCount << "/" << MAX_INVENTORY_CAPACITY << "): ";
    if (inventoryCount <= 0) {
        std::cout << "empty";
    }
    for (int i = 0; i < inventoryCount && i < MAX_INVENTORY_CAPACITY; i++) {
        if (i > 0) std::cout << ", ";
        const char* itemName = (inventory[i] == ENT_CABINET_TRAIN_KEY)
                               ? "Train Key" : getEntityName(inventory[i]);
        std::cout << itemName << " " << inventory[i];
    }
    std::cout << "\n";
    if (emergencyTripsLeft > 0) {
        std::cout << " Emergency Lift 2 trips left: " << emergencyTripsLeft << "\n";
    }
    std::cout << "--------------------------------------------------------------\n";
}

void renderRoomDetails(int floor, int room,
                       const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                       int entityCount) {
    if (!isValidRoom(floor, room)) return;
    std::cout << " In this room: ";
    if (entityCount <= 0) {
        std::cout << "nothing";
    }
    for (int itemIdx = 0; itemIdx < entityCount && itemIdx < MAX_ENTITIES_PER_ROOM; itemIdx++) {
        char itemSymbol = roomEntities[floor - 1][room - 1][itemIdx];
        if (itemIdx > 0) std::cout << ", ";
        std::cout << "[" << itemSymbol << "] " << getEntityName(itemSymbol);
    }
    std::cout << "\n";
}

// Lists every room that can be entered from here in one action.
void renderExits(int floor, int room,
                 const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    std::cout << " Exits: ";
    int exitsShown = 0;
    for (int targetFloor = 1; targetFloor <= NUM_FLOORS; targetFloor++) {
        for (int targetRoom = 1; targetRoom <= ROOMS_PER_FLOOR; targetRoom++) {
            char connType = CONN_NONE;
            if (!isDirectlyConnected(floor, room, targetFloor, targetRoom, horizontalConn, connType)) continue;
            if (exitsShown > 0) std::cout << ", ";
            std::cout << "F" << targetFloor << "-R" << targetRoom << " (";
            switch (connType) {
                case CONN_DOOR:        std::cout << "door"; break;
                case CONN_WINDOW:      std::cout << "window"; break;
                case CONN_LOCKED_DOOR: std::cout << "locked door"; break;
                case conn_stairs:      std::cout << "stairs"; break;
                case conn_liftOne:       std::cout << "Lift 1"; break;
                case conn_liftTwo:       std::cout << "Lift 2"; break;
                default:               std::cout << "passage"; break;
            }
            std::cout << ")";
            exitsShown++;
        }
    }
    if (exitsShown == 0) std::cout << "none";
    std::cout << "\n";
}

// Prints the original blueprint from building.txt and marks the player's
// room with [P]. Items are shown where they were at the start of the game.
void renderAsciiBuilding(int playerFloor, int playerRoom) {
    std::ifstream file(buildingFile_path);
    if (!file.is_open()) {
        std::cout << "The blueprint file " << buildingFile_path << " could not be opened.\n";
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
        std::cout << line << "\n";
    }
    std::cout << "[P] = you. Items are drawn at their starting positions.\n";
}

// Draws the building from the live arrays, so collected items disappear.
void renderLiveBuilding(int playerFloor, int playerRoom,
                        const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                        const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                        const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    const char* floorDivider = "      +-----------+-----------+-----------+-----------+";
    std::cout << "\n";
    for (int floor = NUM_FLOORS; floor >= 1; floor--) {
        std::cout << floorDivider << "\n";

        // Label row: room names, the player marker and the connectors.
        std::cout << "  F" << floor << "  |";
        for (int room = 1; room <= ROOMS_PER_FLOOR; room++) {
            bool playerHere = (floor == playerFloor && room == playerRoom);
            std::cout << " F" << floor << "-R" << room << ' '
                      << (playerHere ? "[P]" : "   ") << ' ';
            if (room < ROOMS_PER_FLOOR) {
                char connector = horizontalConn[floor - 1][room - 1];
                std::cout << (connector == CONN_NONE ? '|' : connector);
            } else {
                std::cout << '|';
            }
        }
        if (floor == 2 || floor == 4 || floor == 5) std::cout << " <-- Lift 2";
        std::cout << "\n";

        // Item row: the symbols that are still in each room.
        std::cout << "      |";
        for (int room = 1; room <= ROOMS_PER_FLOOR; room++) {
            int itemCount = clampInt(entityCounts[floor - 1][room - 1], 0, MAX_ENTITIES_PER_ROOM);
            int charsPrinted = 1;
            std::cout << ' ';
            for (int itemIdx = 0; itemIdx < itemCount; itemIdx++) {
                std::cout << roomEntities[floor - 1][room - 1][itemIdx] << ' ';
                charsPrinted += 2;
            }
            for (int padColumn = charsPrinted; padColumn < 11; padColumn++) std::cout << ' ';
            std::cout << '|';
        }
        std::cout << "\n";
    }
    std::cout << floorDivider << "\n";
    std::cout << " [P] you   D door   W window   L locked door   # wall   1 Lift 1 shaft\n";
    std::cout << " Stairs: F1-R1<->F2-R1, F2-R1<->F3-R1, F4-R1<->F5-R1\n";
    std::cout << " Lift 1: F1-R2/R3 <-> F2-R2/R3      Lift 2: F2-R4, F4-R4, F5-R4\n";
}

void renderObjectivesChecklist(const bool objectives[NUM_OBJECTIVES]) {
    std::cout << "\n Objectives\n";
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        if (i == OBJ_MISSION_FAILED) continue;
        std::cout << "  " << (objectives[i] ? "[X] " : "[ ] ") << getObjectiveName(i);
        if (getObjectivePoints(i) > 0) std::cout << " (+" << getObjectivePoints(i) << ")";
        std::cout << "\n";
    }
}
