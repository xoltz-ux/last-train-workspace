#include "level.h"
#include "physics.h"
#include "util.h"
#include <fstream>
#include <iostream>

using namespace std;

// Modular implementation using primitive arrays for map parsing and verification

// ===========================================================================
//  OUR CODE STARTS HERE

static bool isDigitChar(char c) {
    return c >= '0' && c <= '9';
}

// ---------------------------------------------------------------------------
// Lookup tables
// ---------------------------------------------------------------------------

const char* getEntityName(char entitySymbol) {
    switch (entitySymbol) {
        case ENT_MASTER_KEY:        return "Master Key";
        case ENT_ENERGY_PACK:       return "Energy Pack";
        case ENT_EMERGENCY_TOOLKIT: return "Emergency Toolkit";
        case ENT_CLUE_4:            return "Clue Digit 4";
        case ENT_FUSE:              return "Fuse";
        case ENT_CAT:               return "Cat";
        case ENT_CONTROL_PANEL:     return "Control Panel";
        case ENT_LIFT_PASS:         return "Lift Pass";
        case ENT_PASSENGER:         return "Injured Passenger";
        case ENT_MEDICAL_KIT:       return "Medical Kit";
        case ENT_EMERGENCY_CARD:    return "Emergency Access Card";
        case ENT_CLUE_2:            return "Clue Digit 2";
        case ENT_CLUE_7:            return "Clue Digit 7";
        case ENT_CABINET_TRAIN_KEY: return "Cabinet / Train Key";
        case ENT_CAT_CARRIER:       return "Cat Carrier";
        case ENT_OBSERVATION_TOKEN: return "Observation Token";
        default:                    return "Unknown";
    }
}

bool isEntitySymbol(char symbol) {
    return !stringEquals(getEntityName(symbol), "Unknown");
}

const char* getRoomName(int floor, int room) {
    static const char* const roomName_table[NUM_FLOORS][ROOMS_PER_FLOOR] = {
        { "Entrance Lobby",   "Reception",             "Waiting Area",         "Utility Room" },
        { "Lounge",           "Archive",               "Lab",                  "Meeting Room" },
        { "Stairwell Annex",  "Security Vestibule",    "Animal Room",          "Control Room" },
        { "First Aid Station","Medical Room",          "Maintenance Corridor", "Office" },
        { "Security Room",    "Train Boarding Platform","Storage Room",        "Observation Deck" }
    };
    if (!isValidRoom(floor, room)) return "Unknown Room";
    return roomName_table[floor - 1][room - 1];
}

const char* getObjectiveName(int objectiveIndex) {
    switch (objectiveIndex) {
        case OBJ_MASTER_KEY:        return "Master Key collected";
        case OBJ_CLUE_4:            return "Clue digit 4 found";
        case OBJ_CLUE_2:            return "Clue digit 2 found";
        case OBJ_CLUE_7:            return "Clue digit 7 found";
        case OBJ_CABINET_UNLOCKED:  return "Cabinet unlocked";
        case OBJ_TRAIN_KEY:         return "Train Key acquired";
        case OBJ_FUSE_COLLECTED:    return "Fuse collected";
        case OBJ_FUSE_INSTALLED:    return "Fuse installed at Control Panel";
        case OBJ_LIFT_PASS:         return "Lift Pass collected";
        case OBJ_LIFT2_ACTIVE:      return "Lift 2 in normal operation";
        case OBJ_PASSENGER_RESCUED: return "Passenger rescued";
        case OBJ_CAT_CARRIER:       return "Cat Carrier collected";
        case OBJ_CAT_SECURED:       return "Cat secured";
        case OBJ_TRAIN_PREPARED:    return "Train prepared";
        case OBJ_MISSION_WON:       return "Full mission victory";
        case OBJ_MISSION_FAILED:    return "Mission failed";
        default:                    return "Unknown objective";
    }
}

int getObjectivePoints(int objectiveIndex) {
    switch (objectiveIndex) {
        case OBJ_MASTER_KEY:        return SCORE_KEY_COLLECT;
        case OBJ_CLUE_4:            return SCORE_CLUE_FOUND;
        case OBJ_CLUE_2:            return SCORE_CLUE_FOUND;
        case OBJ_CLUE_7:            return SCORE_CLUE_FOUND;
        case OBJ_CABINET_UNLOCKED:  return SCORE_CABINET_UNLOCK;
        case OBJ_TRAIN_KEY:         return SCORE_TRAIN_KEY;
        case OBJ_FUSE_INSTALLED:    return SCORE_INSTALL_FUSE;
        case OBJ_LIFT_PASS:         return SCORE_LIFT_PASS;
        case OBJ_PASSENGER_RESCUED: return SCORE_RESCUE_PASSENGER;
        case OBJ_CAT_SECURED:       return SCORE_SECURE_CAT;
        case OBJ_TRAIN_PREPARED:    return SCORE_PREPARE_TRAIN;
        case OBJ_MISSION_WON:       return SCORE_MISSION_VICTORY;
        default:                    return 0;
    }
}

// ---------------------------------------------------------------------------
// ASCII map parsing
// ---------------------------------------------------------------------------
// A floor is drawn as two lines:
//   | F3-R1     L F3-R2     W F3-R3     D F3-R4     |    <- label row
//   |           |   4     * |      ~    |  ;    (   |    <- entity row
// Step 1: a line holding exactly four labels F<f>-R1..R4 is a label row.
// Step 2: the text between two labels is the connector (D, W, L, # or L1).
// Step 3: on the next line, every symbol is placed in the room whose
//         column range it falls into.
// The legend below the drawing never has four labels on one line, so it is
// skipped automatically.

// Finds the four room labels on a line. Stores the column of each 'F'.
static bool findRoomLabels(const char* line, int labelColumns[ROOMS_PER_FLOOR], int& floorOnLine) {
    int lineLength = stringLength(line);
    int labelsFound = 0;
    floorOnLine = 0;
    for (int column = 0; column + 4 < lineLength; column++) {
        bool looksLikeLabel = line[column] == 'F' && isDigitChar(line[column + 1]) &&
                       line[column + 2] == '-' && line[column + 3] == 'R' &&
                       isDigitChar(line[column + 4]);
        if (!looksLikeLabel) continue;

        int labelFloor = line[column + 1] - '0';
        int labelRoom = line[column + 4] - '0';
        if (labelsFound >= ROOMS_PER_FLOOR) return false;   // too many labels
        if (labelRoom != labelsFound + 1) return false;          // must be R1, R2, R3, R4 in order
        if (labelsFound == 0) {
            floorOnLine = labelFloor;
        } else if (labelFloor != floorOnLine) {
            return false;                             // labels from different floors
        }
        labelColumns[labelsFound] = column;
        labelsFound++;
        column += 4;
    }
    return labelsFound == ROOMS_PER_FLOOR && floorOnLine >= 1 && floorOnLine <= NUM_FLOORS;
}

// Reads the connector drawn between two labels. Returns '\0' if unrecognised.
static char readConnector(const char* line, int startColumn, int endColumn) {
    char connectorText[2] = { '\0', '\0' };
    int charsFound = 0;
    for (int column = startColumn; column < endColumn; column++) {
        if (line[column] == ' ' || line[column] == '\t') continue;
        if (charsFound >= 2) return '\0';
        connectorText[charsFound] = line[column];
        charsFound++;
    }
    if (charsFound == 0) return CONN_SOLID_WALL;
    if (charsFound == 1) {
        if (connectorText[0] == CONN_DOOR) return CONN_DOOR;
        if (connectorText[0] == CONN_WINDOW) return CONN_WINDOW;
        if (connectorText[0] == CONN_LOCKED_DOOR) return CONN_LOCKED_DOOR;
        if (connectorText[0] == CONN_SOLID_WALL || connectorText[0] == '|') return CONN_SOLID_WALL;
        return '\0';
    }
    if (connectorText[0] == 'L' && connectorText[1] == '1') return conn_liftOne; // "L1" is the lift, not a locked door
    return '\0';
}

// Places the symbols of an entity row into the rooms of one floor.
static bool readEntityRow(const char* line, const int labelColumns[ROOMS_PER_FLOOR],
                          int rightWallColumn, int floorIndex,
                          char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    int lineLength = stringLength(line);
    int leftWallColumn = labelColumns[0] - 2;
    for (int column = leftWallColumn + 1; column < rightWallColumn && column < lineLength; column++) {
        if (column < 0) continue;
        char itemSymbol = line[column];
        if (itemSymbol == ' ' || itemSymbol == '\t' || itemSymbol == '|') continue;

        if (!isEntitySymbol(itemSymbol)) {
            cerr << "Map error: unknown symbol '" << itemSymbol << "' on floor "
                      << (floorIndex + 1) << ".\n";
            return false;
        }
        // The room separator sits two columns before each label.
        int roomIndex = 0;
        for (int labelIdx = 1; labelIdx < ROOMS_PER_FLOOR; labelIdx++) {
            if (column > labelColumns[labelIdx] - 2) roomIndex = labelIdx;
        }
        int copiesToAdd = 1;
        if (itemSymbol == ENT_ENERGY_PACK) copiesToAdd = energyPack_count;
        for (int copyIdx = 0; copyIdx < copiesToAdd; copyIdx++) {
            int itemsInRoom = entityCounts[floorIndex][roomIndex];
            if (itemsInRoom >= MAX_ENTITIES_PER_ROOM) {
                cerr << "Map error: too many items in one room on floor "
                          << (floorIndex + 1) << ".\n";
                return false;
            }
            roomEntities[floorIndex][roomIndex][itemsInRoom] = itemSymbol;
            entityCounts[floorIndex][roomIndex] = itemsInRoom + 1;
        }
    }
    return true;
}

bool loadBuildingMap(const char* filename,
                     char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                     char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                     int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    for (int floorIdx = 0; floorIdx < NUM_FLOORS; floorIdx++) {
        for (int roomIdx = 0; roomIdx < ROOMS_PER_FLOOR; roomIdx++) {
            entityCounts[floorIdx][roomIdx] = 0;
            for (int itemIdx = 0; itemIdx < MAX_ENTITIES_PER_ROOM; itemIdx++) roomEntities[floorIdx][roomIdx][itemIdx] = ENT_NONE;
            if (roomIdx < ROOMS_PER_FLOOR - 1) horizontalConn[floorIdx][roomIdx] = CONN_NONE;
        }
    }
    if (filename == nullptr) return false;
    ifstream file(filename);
    if (!file.is_open()) return false;

    bool floorSeen[NUM_FLOORS] = { false };
    int floorsParsed = 0;
    char line[MAX_LINE_LEN];

    while (readLine(file, line, MAX_LINE_LEN)) {
        int labelColumns[ROOMS_PER_FLOOR];
        int floorNumber = 0;
        if (!findRoomLabels(line, labelColumns, floorNumber)) continue;

        int floorIndex = floorNumber - 1;
        if (floorSeen[floorIndex]) {
            cerr << "Map error: floor " << floorNumber << " appears twice.\n";
            return false;
        }
        floorSeen[floorIndex] = true;
        floorsParsed++;

        for (int roomIdx = 0; roomIdx < ROOMS_PER_FLOOR - 1; roomIdx++) {
            char connector = readConnector(line, labelColumns[roomIdx] + 5, labelColumns[roomIdx + 1]);
            if (connector == '\0') {
                cerr << "Map error: bad connector between rooms " << (roomIdx + 1)
                          << " and " << (roomIdx + 2) << " on floor " << floorNumber << ".\n";
                return false;
            }
            horizontalConn[floorIndex][roomIdx] = connector;
        }

        // The right wall of the building is the first '|' after the last label.
        int lineLength = stringLength(line);
        int rightWallColumn = lineLength;
        for (int column = labelColumns[ROOMS_PER_FLOOR - 1] + 5; column < lineLength; column++) {
            if (line[column] == '|') {
                rightWallColumn = column;
                break;
            }
        }

        if (!readLine(file, line, MAX_LINE_LEN)) {
            cerr << "Map error: floor " << floorNumber << " has no item row.\n";
            return false;
        }
        if (!readEntityRow(line, labelColumns, rightWallColumn, floorIndex, roomEntities, entityCounts)) {
            return false;
        }
    }

    if (floorsParsed != NUM_FLOORS) {
        cerr << "Map error: expected " << NUM_FLOORS << " floors, found "
                  << floorsParsed << ".\n";
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Initial state parsing ("KEY: VALUE" lines)
// ---------------------------------------------------------------------------

// Splits "KEY: VALUE" in place. key and value point inside the line buffer.
static bool splitKeyValue(char* line, char*& key, char*& value) {
    int colonIndex = -1;
    for (int charIndex = 0; line[charIndex] != '\0'; charIndex++) {
        if (line[charIndex] == ':') {
            colonIndex = charIndex;
            break;
        }
    }
    if (colonIndex < 0) return false;
    line[colonIndex] = '\0';
    key = line;
    value = line + colonIndex + 1;
    trimWhitespace(key);
    trimWhitespace(value);
    return true;
}

// Items that can sit in the bag (consumables, clues and fixed things cannot).
static bool isCarriableItem(char symbol) {
    const char* carriable = "<*(%$@^";
    for (int i = 0; carriable[i] != '\0'; i++) {
        if (carriable[i] == symbol) return true;
    }
    return false;
}

static bool parseYesNo(const char* value, bool& outFlag) {
    if (stringEquals(value, "yes") || stringEquals(value, "true") || stringEquals(value, "1")) {
        outFlag = true;
        return true;
    }
    if (stringEquals(value, "no") || stringEquals(value, "false") || stringEquals(value, "0")) {
        outFlag = false;
        return true;
    }
    return false;
}

bool loadInitialState(const char* filename,
                      int& playerFloor, int& playerRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft) {
    // Defaults, used for any key the file leaves out.
    playerFloor = 0;   // 0 means "the player selects the starting room"
    playerRoom = 0;
    energy = INITIAL_ENERGY;
    time = INITIAL_TIME;
    score = INITIAL_SCORE;
    inventoryCount = 0;
    emergencyTripsLeft = 0;
    for (int charIndex = 0; charIndex < MAX_INVENTORY_CAPACITY; charIndex++) inventory[charIndex] = ENT_NONE;
    for (int charIndex = 0; charIndex < NUM_OBJECTIVES; charIndex++) objectives[charIndex] = false;

    if (filename == nullptr) return false;
    ifstream file(filename);
    if (!file.is_open()) return false;

    char line[MAX_LINE_LEN];
    while (readLine(file, line, MAX_LINE_LEN)) {
        char* key = nullptr;
        char* value = nullptr;
        if (!splitKeyValue(line, key, value)) continue; // blank or free-text line
        toLowerCase(value);

        bool lineIsValid = true;
        bool yesNoValue = false;
        int numberValue = 0;
        if (stringEquals(key, "INITIAL_ENERGY")) {
            lineIsValid = parseInt(value, numberValue) && numberValue > 0;
            if (lineIsValid) energy = clampInt(numberValue, 0, MAX_ENERGY);
        } else if (stringEquals(key, "INITIAL_TIME")) {
            lineIsValid = parseInt(value, numberValue) && numberValue > 0;
            if (lineIsValid) time = clampInt(numberValue, 0, MAX_TIME);
        } else if (stringEquals(key, "INITIAL_SCORE")) {
            lineIsValid = parseInt(value, numberValue) && numberValue >= 0 && numberValue <= score_max;
            if (lineIsValid) score = numberValue;
        } else if (stringEquals(key, "MAX_ENERGY")) {
            lineIsValid = parseInt(value, numberValue);
            if (lineIsValid && numberValue != MAX_ENERGY) {
                cerr << "Note: MAX_ENERGY in the state file differs from config.h ("
                          << MAX_ENERGY << " is used).\n";
            }
        } else if (stringEquals(key, "MAX_TIME")) {
            lineIsValid = parseInt(value, numberValue);
            if (lineIsValid && numberValue != MAX_TIME) {
                cerr << "Note: MAX_TIME in the state file differs from config.h ("
                          << MAX_TIME << " is used).\n";
            }
        } else if (stringEquals(key, "START_ROOM")) {
            if (!stringEquals(value, "player_selects")) {
                lineIsValid = parseRoomLabel(value, playerFloor, playerRoom);
            }
        } else if (stringEquals(key, "INITIAL_INVENTORY")) {
            if (!stringEquals(value, "none")) {
                for (int charIndex = 0; value[charIndex] != '\0' && lineIsValid; charIndex++) {
                    if (value[charIndex] == ' ' || value[charIndex] == ',') continue;
                    lineIsValid = isCarriableItem(value[charIndex]) &&
                         addItem(inventory, inventoryCount, value[charIndex]);
                }
            }
        } else if (stringEquals(key, "CLUES_COLLECTED")) {
            if (!stringEquals(value, "none")) {
                for (int charIndex = 0; value[charIndex] != '\0' && lineIsValid; charIndex++) {
                    if (value[charIndex] == ' ' || value[charIndex] == ',') continue;
                    if (value[charIndex] == ENT_CLUE_4) objectives[OBJ_CLUE_4] = true;
                    else if (value[charIndex] == ENT_CLUE_2) objectives[OBJ_CLUE_2] = true;
                    else if (value[charIndex] == ENT_CLUE_7) objectives[OBJ_CLUE_7] = true;
                    else lineIsValid = false;
                }
            }
        } else if (stringEquals(key, "PASSENGER_RESCUED")) {
            lineIsValid = parseYesNo(value, yesNoValue);
            if (lineIsValid) objectives[OBJ_PASSENGER_RESCUED] = yesNoValue;
        } else if (stringEquals(key, "CAT_RESCUED")) {
            lineIsValid = parseYesNo(value, yesNoValue);
            if (lineIsValid) objectives[OBJ_CAT_SECURED] = yesNoValue;
        } else if (stringEquals(key, "CABINET_UNLOCKED")) {
            lineIsValid = parseYesNo(value, yesNoValue);
            if (lineIsValid) objectives[OBJ_CABINET_UNLOCKED] = yesNoValue;
        } else if (stringEquals(key, "TRAIN_KEY_COLLECTED")) {
            lineIsValid = parseYesNo(value, yesNoValue);
            if (lineIsValid) objectives[OBJ_TRAIN_KEY] = yesNoValue;
        } else if (stringEquals(key, "FUSE_INSTALLED")) {
            lineIsValid = parseYesNo(value, yesNoValue);
            if (lineIsValid) objectives[OBJ_FUSE_INSTALLED] = yesNoValue;
        } else if (stringEquals(key, "LIFT_PASS_COLLECTED")) {
            lineIsValid = parseYesNo(value, yesNoValue);
            if (lineIsValid) objectives[OBJ_LIFT_PASS] = yesNoValue;
        } else if (stringEquals(key, "TRAIN_PREPARED")) {
            lineIsValid = parseYesNo(value, yesNoValue);
            if (lineIsValid) objectives[OBJ_TRAIN_PREPARED] = yesNoValue;
        }
        // GAME_STATUS, PLAYER_AT_TRAIN and unknown keys carry no state to load.

        if (!lineIsValid) {
            cerr << "State file error: bad value for " << key << ".\n";
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Reachability validation for the starting room
// ---------------------------------------------------------------------------
// A start is valid when every room of the building can eventually be reached.
// Locked passages open in stages:
//   - the locked door opens once the Master Key room has been reached;
//   - Lift 2 opens once the Emergency Card room has been reached, or once
//     both the Fuse room and the Control Panel room have been reached.
// The search repeats until no new room is added.
bool validateStartingRoom(int startFloor, int startRoom,
                          const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    if (!isValidRoom(startFloor, startRoom)) return false;

    bool isReachable[NUM_FLOORS][ROOMS_PER_FLOOR] = { { false } };
    isReachable[startFloor - 1][startRoom - 1] = true;
    bool keyRoomReached = false;
    bool liftTwoUnlocked = false;
    bool foundNewRoom = true;

    while (foundNewRoom) {
        foundNewRoom = false;
        keyRoomReached = isReachable[masterKey_floor - 1][masterKey_room - 1];
        liftTwoUnlocked = isReachable[accessCard_floor - 1][accessCard_room - 1] ||
                    (isReachable[fuse_floor - 1][fuse_room - 1] &&
                     isReachable[controlPanel_floor - 1][controlPanel_room - 1]);

        for (int fromFloor = 1; fromFloor <= NUM_FLOORS; fromFloor++) {
            for (int fromRoom = 1; fromRoom <= ROOMS_PER_FLOOR; fromRoom++) {
                if (!isReachable[fromFloor - 1][fromRoom - 1]) continue;
                for (int toFloor = 1; toFloor <= NUM_FLOORS; toFloor++) {
                    for (int toRoom = 1; toRoom <= ROOMS_PER_FLOOR; toRoom++) {
                        if (isReachable[toFloor - 1][toRoom - 1]) continue;
                        char connType = CONN_NONE;
                        if (!isDirectlyConnected(fromFloor, fromRoom, toFloor, toRoom, horizontalConn, connType)) {
                            continue;
                        }
                        if (connType == CONN_LOCKED_DOOR && !keyRoomReached) continue;
                        if (connType == conn_liftTwo && !liftTwoUnlocked) continue;
                        isReachable[toFloor - 1][toRoom - 1] = true;
                        foundNewRoom = true;
                    }
                }
            }
        }
    }

    for (int floorIdx = 0; floorIdx < NUM_FLOORS; floorIdx++) {
        for (int roomIdx = 0; roomIdx < ROOMS_PER_FLOOR; roomIdx++) {
            if (!isReachable[floorIdx][roomIdx]) return false;
        }
    }
    return true;
}

// Takes the first copy of a symbol off the map (used by syncStartStateWithMap).
static void removeFromMap(char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR], char symbol) {
    for (int floorIdx = 0; floorIdx < NUM_FLOORS; floorIdx++) {
        for (int roomIdx = 0; roomIdx < ROOMS_PER_FLOOR; roomIdx++) {
            int& itemCount = entityCounts[floorIdx][roomIdx];
            for (int itemIdx = 0; itemIdx < itemCount; itemIdx++) {
                if (roomEntities[floorIdx][roomIdx][itemIdx] != symbol) continue;
                for (int shiftIdx = itemIdx; shiftIdx < itemCount - 1; shiftIdx++) {
                    roomEntities[floorIdx][roomIdx][shiftIdx] = roomEntities[floorIdx][roomIdx][shiftIdx + 1];
                }
                itemCount--;
                roomEntities[floorIdx][roomIdx][itemCount] = ENT_NONE;
                return;
            }
        }
    }
}

// The brief's start state is empty, but initial-state.txt may be edited.
// This keeps the map, the bag and the objectives in agreement: an item that
// starts in the bag (or is already used up) is taken out of its room, and the
// matching objectives and Lift 2 status are set.
void syncStartStateWithMap(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                           bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                           char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                           int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    // A collected Lift Pass or Train Key from the flags goes into the bag.
    if (objectives[OBJ_LIFT_PASS] && !hasItem(inventory, inventoryCount, ENT_LIFT_PASS)) {
        addItem(inventory, inventoryCount, ENT_LIFT_PASS);
    }
    if (objectives[OBJ_TRAIN_KEY] && !hasItem(inventory, inventoryCount, ENT_CABINET_TRAIN_KEY)) {
        addItem(inventory, inventoryCount, ENT_CABINET_TRAIN_KEY);
    }
    // Everything in the bag is no longer in its room.
    for (int slotIdx = 0; slotIdx < inventoryCount; slotIdx++) {
        char itemSymbol = inventory[slotIdx];
        removeFromMap(roomEntities, entityCounts, itemSymbol);
        if (itemSymbol == ENT_MASTER_KEY) objectives[OBJ_MASTER_KEY] = true;
        if (itemSymbol == ENT_FUSE) objectives[OBJ_FUSE_COLLECTED] = true;
        if (itemSymbol == ENT_LIFT_PASS) objectives[OBJ_LIFT_PASS] = true;
        if (itemSymbol == ENT_CAT_CARRIER) objectives[OBJ_CAT_CARRIER] = true;
        if (itemSymbol == ENT_EMERGENCY_CARD) emergencyTripsLeft = emergencyCard_trips;
        if (itemSymbol == ENT_CABINET_TRAIN_KEY) {
            objectives[OBJ_TRAIN_KEY] = true;
            objectives[OBJ_CABINET_UNLOCKED] = true;
        }
    }
    // Things already done are gone from the map.
    if (objectives[OBJ_FUSE_INSTALLED]) {
        objectives[OBJ_FUSE_COLLECTED] = true;
        if (!hasItem(inventory, inventoryCount, ENT_FUSE)) removeFromMap(roomEntities, entityCounts, ENT_FUSE);
        else removeItem(inventory, inventoryCount, ENT_FUSE);
    }
    if (objectives[OBJ_PASSENGER_RESCUED]) {
        removeFromMap(roomEntities, entityCounts, ENT_PASSENGER);
        if (!hasItem(inventory, inventoryCount, ENT_MEDICAL_KIT)) removeFromMap(roomEntities, entityCounts, ENT_MEDICAL_KIT);
        else removeItem(inventory, inventoryCount, ENT_MEDICAL_KIT);
    }
    if (objectives[OBJ_CAT_SECURED]) removeFromMap(roomEntities, entityCounts, ENT_CAT);
    objectives[OBJ_LIFT2_ACTIVE] = objectives[OBJ_FUSE_INSTALLED] &&
                                   hasItem(inventory, inventoryCount, ENT_LIFT_PASS);
}
