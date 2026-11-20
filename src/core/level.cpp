#include "level.h"
#include "physics.h"
#include "util.h"
#include <fstream>
#include <iostream>

// Modular implementation using primitive arrays for map parsing and verification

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
static bool findRoomLabels(const char* line, int labelCol[ROOMS_PER_FLOOR], int& floorOnLine) {
    int length = stringLength(line);
    int found = 0;
    floorOnLine = 0;
    for (int pos = 0; pos + 4 < length; pos++) {
        bool isLabel = line[pos] == 'F' && isDigitChar(line[pos + 1]) &&
                       line[pos + 2] == '-' && line[pos + 3] == 'R' &&
                       isDigitChar(line[pos + 4]);
        if (!isLabel) continue;

        int floor = line[pos + 1] - '0';
        int room = line[pos + 4] - '0';
        if (found >= ROOMS_PER_FLOOR) return false;   // too many labels
        if (room != found + 1) return false;          // must be R1, R2, R3, R4 in order
        if (found == 0) {
            floorOnLine = floor;
        } else if (floor != floorOnLine) {
            return false;                             // labels from different floors
        }
        labelCol[found] = pos;
        found++;
        pos += 4;
    }
    return found == ROOMS_PER_FLOOR && floorOnLine >= 1 && floorOnLine <= NUM_FLOORS;
}

// Reads the connector drawn between two labels. Returns '\0' if unrecognised.
static char readConnector(const char* line, int fromCol, int toCol) {
    char token[2] = { '\0', '\0' };
    int count = 0;
    for (int col = fromCol; col < toCol; col++) {
        if (line[col] == ' ' || line[col] == '\t') continue;
        if (count >= 2) return '\0';
        token[count] = line[col];
        count++;
    }
    if (count == 0) return CONN_SOLID_WALL;
    if (count == 1) {
        if (token[0] == CONN_DOOR) return CONN_DOOR;
        if (token[0] == CONN_WINDOW) return CONN_WINDOW;
        if (token[0] == CONN_LOCKED_DOOR) return CONN_LOCKED_DOOR;
        if (token[0] == CONN_SOLID_WALL || token[0] == '|') return CONN_SOLID_WALL;
        return '\0';
    }
    if (token[0] == 'L' && token[1] == '1') return conn_liftOne; // "L1" is the lift, not a locked door
    return '\0';
}

// Places the symbols of an entity row into the rooms of one floor.
static bool readEntityRow(const char* line, const int labelCol[ROOMS_PER_FLOOR],
                          int rightBorder, int floorIndex,
                          char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    int length = stringLength(line);
    int leftBorder = labelCol[0] - 2;
    for (int col = leftBorder + 1; col < rightBorder && col < length; col++) {
        if (col < 0) continue;
        char symbol = line[col];
        if (symbol == ' ' || symbol == '\t' || symbol == '|') continue;

        if (!isEntitySymbol(symbol)) {
            std::cerr << "Map error: unknown symbol '" << symbol << "' on floor "
                      << (floorIndex + 1) << ".\n";
            return false;
        }
        // The room separator sits two columns before each label.
        int roomIndex = 0;
        for (int r = 1; r < ROOMS_PER_FLOOR; r++) {
            if (col > labelCol[r] - 2) roomIndex = r;
        }
        int copies = (symbol == ENT_ENERGY_PACK) ? energyPack_count : 1;
        for (int c = 0; c < copies; c++) {
            int count = entityCounts[floorIndex][roomIndex];
            if (count >= MAX_ENTITIES_PER_ROOM) {
                std::cerr << "Map error: too many items in one room on floor "
                          << (floorIndex + 1) << ".\n";
                return false;
            }
            roomEntities[floorIndex][roomIndex][count] = symbol;
            entityCounts[floorIndex][roomIndex] = count + 1;
        }
    }
    return true;
}

bool loadBuildingMap(const char* filename,
                     char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                     char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                     int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            entityCounts[f][r] = 0;
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) roomEntities[f][r][e] = ENT_NONE;
            if (r < ROOMS_PER_FLOOR - 1) horizontalConn[f][r] = CONN_NONE;
        }
    }
    if (filename == nullptr) return false;
    std::ifstream file(filename);
    if (!file.is_open()) return false;

    bool floorSeen[NUM_FLOORS] = { false };
    int floorsParsed = 0;
    char line[MAX_LINE_LEN];

    while (readLine(file, line, MAX_LINE_LEN)) {
        int labelCol[ROOMS_PER_FLOOR];
        int floorNumber = 0;
        if (!findRoomLabels(line, labelCol, floorNumber)) continue;

        int floorIndex = floorNumber - 1;
        if (floorSeen[floorIndex]) {
            std::cerr << "Map error: floor " << floorNumber << " appears twice.\n";
            return false;
        }
        floorSeen[floorIndex] = true;
        floorsParsed++;

        for (int r = 0; r < ROOMS_PER_FLOOR - 1; r++) {
            char conn = readConnector(line, labelCol[r] + 5, labelCol[r + 1]);
            if (conn == '\0') {
                std::cerr << "Map error: bad connector between rooms " << (r + 1)
                          << " and " << (r + 2) << " on floor " << floorNumber << ".\n";
                return false;
            }
            horizontalConn[floorIndex][r] = conn;
        }

        // The right wall of the building is the first '|' after the last label.
        int length = stringLength(line);
        int rightBorder = length;
        for (int col = labelCol[ROOMS_PER_FLOOR - 1] + 5; col < length; col++) {
            if (line[col] == '|') {
                rightBorder = col;
                break;
            }
        }

        if (!readLine(file, line, MAX_LINE_LEN)) {
            std::cerr << "Map error: floor " << floorNumber << " has no item row.\n";
            return false;
        }
        if (!readEntityRow(line, labelCol, rightBorder, floorIndex, roomEntities, entityCounts)) {
            return false;
        }
    }

    if (floorsParsed != NUM_FLOORS) {
        std::cerr << "Map error: expected " << NUM_FLOORS << " floors, found "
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
    int colon = -1;
    for (int i = 0; line[i] != '\0'; i++) {
        if (line[i] == ':') {
            colon = i;
            break;
        }
    }
    if (colon < 0) return false;
    line[colon] = '\0';
    key = line;
    value = line + colon + 1;
    trimWhitespace(key);
    trimWhitespace(value);
    return true;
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
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) inventory[i] = ENT_NONE;
    for (int i = 0; i < NUM_OBJECTIVES; i++) objectives[i] = false;

    if (filename == nullptr) return false;
    std::ifstream file(filename);
    if (!file.is_open()) return false;

    char line[MAX_LINE_LEN];
    while (readLine(file, line, MAX_LINE_LEN)) {
        char* key = nullptr;
        char* value = nullptr;
        if (!splitKeyValue(line, key, value)) continue; // blank or free-text line
        toLowerCase(value);

        bool ok = true;
        bool flag = false;
        int number = 0;
        if (stringEquals(key, "INITIAL_ENERGY")) {
            ok = parseInt(value, number) && number > 0;
            if (ok) energy = clampInt(number, 0, MAX_ENERGY);
        } else if (stringEquals(key, "INITIAL_TIME")) {
            ok = parseInt(value, number) && number > 0;
            if (ok) time = clampInt(number, 0, MAX_TIME);
        } else if (stringEquals(key, "INITIAL_SCORE")) {
            ok = parseInt(value, number) && number >= 0;
            if (ok) score = number;
        } else if (stringEquals(key, "MAX_ENERGY")) {
            ok = parseInt(value, number);
            if (ok && number != MAX_ENERGY) {
                std::cerr << "Note: MAX_ENERGY in the state file differs from config.h ("
                          << MAX_ENERGY << " is used).\n";
            }
        } else if (stringEquals(key, "MAX_TIME")) {
            ok = parseInt(value, number);
            if (ok && number != MAX_TIME) {
                std::cerr << "Note: MAX_TIME in the state file differs from config.h ("
                          << MAX_TIME << " is used).\n";
            }
        } else if (stringEquals(key, "START_ROOM")) {
            if (!stringEquals(value, "player_selects")) {
                ok = parseRoomLabel(value, playerFloor, playerRoom);
            }
        } else if (stringEquals(key, "INITIAL_INVENTORY")) {
            if (!stringEquals(value, "none")) {
                for (int i = 0; value[i] != '\0' && ok; i++) {
                    if (value[i] == ' ' || value[i] == ',') continue;
                    ok = isEntitySymbol(value[i]) &&
                         addItem(inventory, inventoryCount, value[i]);
                }
            }
        } else if (stringEquals(key, "CLUES_COLLECTED")) {
            if (!stringEquals(value, "none")) {
                for (int i = 0; value[i] != '\0' && ok; i++) {
                    if (value[i] == ' ' || value[i] == ',') continue;
                    if (value[i] == ENT_CLUE_4) objectives[OBJ_CLUE_4] = true;
                    else if (value[i] == ENT_CLUE_2) objectives[OBJ_CLUE_2] = true;
                    else if (value[i] == ENT_CLUE_7) objectives[OBJ_CLUE_7] = true;
                    else ok = false;
                }
            }
        } else if (stringEquals(key, "PASSENGER_RESCUED")) {
            ok = parseYesNo(value, flag);
            if (ok) objectives[OBJ_PASSENGER_RESCUED] = flag;
        } else if (stringEquals(key, "CAT_RESCUED")) {
            ok = parseYesNo(value, flag);
            if (ok) objectives[OBJ_CAT_SECURED] = flag;
        } else if (stringEquals(key, "CABINET_UNLOCKED")) {
            ok = parseYesNo(value, flag);
            if (ok) objectives[OBJ_CABINET_UNLOCKED] = flag;
        } else if (stringEquals(key, "TRAIN_KEY_COLLECTED")) {
            ok = parseYesNo(value, flag);
            if (ok) objectives[OBJ_TRAIN_KEY] = flag;
        } else if (stringEquals(key, "FUSE_INSTALLED")) {
            ok = parseYesNo(value, flag);
            if (ok) objectives[OBJ_FUSE_INSTALLED] = flag;
        } else if (stringEquals(key, "LIFT_PASS_COLLECTED")) {
            ok = parseYesNo(value, flag);
            if (ok) objectives[OBJ_LIFT_PASS] = flag;
        } else if (stringEquals(key, "TRAIN_PREPARED")) {
            ok = parseYesNo(value, flag);
            if (ok) objectives[OBJ_TRAIN_PREPARED] = flag;
        }
        // GAME_STATUS, PLAYER_AT_TRAIN and unknown keys carry no state to load.

        if (!ok) {
            std::cerr << "State file error: bad value for " << key << ".\n";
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

    bool reachable[NUM_FLOORS][ROOMS_PER_FLOOR] = { { false } };
    reachable[startFloor - 1][startRoom - 1] = true;
    bool haveKey = false;
    bool haveLift2 = false;
    bool changed = true;

    while (changed) {
        changed = false;
        haveKey = reachable[masterKey_floor - 1][masterKey_room - 1];
        haveLift2 = reachable[accessCard_floor - 1][accessCard_room - 1] ||
                    (reachable[fuse_floor - 1][fuse_room - 1] &&
                     reachable[controlPanel_floor - 1][controlPanel_room - 1]);

        for (int fromF = 1; fromF <= NUM_FLOORS; fromF++) {
            for (int fromR = 1; fromR <= ROOMS_PER_FLOOR; fromR++) {
                if (!reachable[fromF - 1][fromR - 1]) continue;
                for (int toF = 1; toF <= NUM_FLOORS; toF++) {
                    for (int toR = 1; toR <= ROOMS_PER_FLOOR; toR++) {
                        if (reachable[toF - 1][toR - 1]) continue;
                        char connType = CONN_NONE;
                        if (!isDirectlyConnected(fromF, fromR, toF, toR, horizontalConn, connType)) {
                            continue;
                        }
                        if (connType == CONN_LOCKED_DOOR && !haveKey) continue;
                        if (connType == conn_liftTwo && !haveLift2) continue;
                        reachable[toF - 1][toR - 1] = true;
                        changed = true;
                    }
                }
            }
        }
    }

    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            if (!reachable[f][r]) return false;
        }
    }
    return true;
}
