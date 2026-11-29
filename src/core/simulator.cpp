#include "simulator.h"
#include "physics.h"
#include "switches.h"
#include "logger.h"
#include "level.h"
#include "viewer_iface.h"
#include "util.h"
#include <iostream>

using namespace std;

// Modular simulation loop using primitive variables

// ===========================================================================
//  OUR CODE STARTS HERE

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

static int findEntityIndex(const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                           int floor, int room, int entityCount, char symbol) {
    if (!isValidRoom(floor, room)) return -1;
    for (int itemIdx = 0; itemIdx < entityCount && itemIdx < MAX_ENTITIES_PER_ROOM; itemIdx++) {
        if (roomEntities[floor - 1][room - 1][itemIdx] == symbol) return itemIdx;
    }
    return -1;
}

// Removes one copy of a symbol from a room and closes the gap.
static bool removeEntityFromRoom(char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                                 int floor, int room, int& entityCount, char symbol) {
    int foundIdx = findEntityIndex(roomEntities, floor, room, entityCount, symbol);
    if (foundIdx < 0) return false;
    for (int itemIdx = foundIdx; itemIdx < entityCount - 1; itemIdx++) {
        roomEntities[floor - 1][room - 1][itemIdx] = roomEntities[floor - 1][room - 1][itemIdx + 1];
    }
    entityCount--;
    roomEntities[floor - 1][room - 1][entityCount] = ENT_NONE;
    return true;
}

// Lift 2 runs normally once the fuse is installed and the Lift Pass is held.
static void refreshLift2Status(bool objectives[NUM_OBJECTIVES],
                               const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount) {
    objectives[OBJ_LIFT2_ACTIVE] = objectives[OBJ_FUSE_INSTALLED] &&
                                   hasItem(inventory, inventoryCount, ENT_LIFT_PASS);
}

// Tells the player whether Lift 2 now runs normally, or what it still needs.
static void printLift2Status(const bool objectives[NUM_OBJECTIVES], const char* stillNeedsMessage) {
    if (objectives[OBJ_LIFT2_ACTIVE]) cout << "Lift 2 is now in normal operation.\n";
    else cout << stillNeedsMessage;
}

// Turns what the player typed after "collect"/"use" into an item symbol.
// Accepts the map symbol itself (e.g. <) or a plain name (e.g. key).
static char symbolFromArgument(const char* argument) {
    static const int itemAlias_count = 17;
    static const char* const itemAlias_names[itemAlias_count] = {
        "key", "master key", "masterkey", "pack", "energy", "toolkit", "fuse",
        "pass", "lift pass", "liftpass", "medkit", "kit", "card",
        "train key", "trainkey", "carrier", "token"
    };
    static const char itemAlias_symbols[itemAlias_count] = {
        ENT_MASTER_KEY, ENT_MASTER_KEY, ENT_MASTER_KEY, ENT_ENERGY_PACK, ENT_ENERGY_PACK,
        ENT_EMERGENCY_TOOLKIT, ENT_FUSE, ENT_LIFT_PASS, ENT_LIFT_PASS, ENT_LIFT_PASS,
        ENT_MEDICAL_KIT, ENT_MEDICAL_KIT, ENT_EMERGENCY_CARD,
        ENT_CABINET_TRAIN_KEY, ENT_CABINET_TRAIN_KEY, ENT_CAT_CARRIER, ENT_OBSERVATION_TOKEN
    };
    if (argument == nullptr) return ENT_NONE;
    if (stringLength(argument) == 1) return argument[0];
    for (int aliasIdx = 0; aliasIdx < itemAlias_count; aliasIdx++) {
        if (stringEquals(argument, itemAlias_names[aliasIdx])) return itemAlias_symbols[aliasIdx];
    }
    return ENT_NONE;
}

// Splits "move F2-R1" into the verb "move" (lower case) and the rest.
static void splitCommand(const char* line, char* verb, int verbSize, char* argument, int argumentSize) {
    int charIndex = 0;
    int verbLength = 0;
    while (line[charIndex] != '\0' && line[charIndex] != ' ' && line[charIndex] != '\t') {
        if (verbLength < verbSize - 1) {
            verb[verbLength] = line[charIndex];
            verbLength++;
        }
        charIndex++;
    }
    verb[verbLength] = '\0';
    toLowerCase(verb);
    copyString(argument, line + charIndex, argumentSize);
    trimWhitespace(argument);
}

// Recognises a floor on its own, such as "F1" or "f3".
static bool parseFloorOnly(const char* text, int& outFloor) {
    if (text == nullptr || stringLength(text) != 2) return false;
    if (text[0] != 'F' && text[0] != 'f') return false;
    if (text[1] < '1' || text[1] > '0' + NUM_FLOORS) return false;
    outFloor = text[1] - '0';
    return true;
}

static void printFloorHint(int floor) {
    cout << "F" << floor << " is a floor. Pick one of its rooms:";
    for (int room = 1; room <= ROOMS_PER_FLOOR; room++) {
        cout << " F" << floor << "-R" << room;
    }
    cout << ".\n";
}

static void printHelp() {
    cout << "\n Commands\n"
              << "  move <room>      go to a connected room, e.g. move F2-R1 (or just type F2-R1)\n"
              << "  inspect          search the room (finds clue digits)\n"
              << "  collect <item>   pick up an item by symbol or name, e.g. collect <  or  collect key\n"
              << "  use <item>       use an item here, e.g. use fuse, use medkit, use carrier, use trainkey\n"
              << "  unlock <code>    enter the cabinet code\n"
              << "  look / exits     show the room and its exits (free)\n"
              << "  map / blueprint  live map / original blueprint (free)\n"
              << "  status / objectives / inventory   show progress (free)\n"
              << "  save / load      write or read " << saveFile_path << "\n"
              << "  quit             pause: save the game and leave\n"
              << "  help             show this list\n";
}

// ---------------------------------------------------------------------------
// Command handlers
// ---------------------------------------------------------------------------

bool handleMoveCommand(int targetFloor, int targetRoom,
                       int& currentFloor, int& currentRoom,
                       int& energy, int& time,
                       const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                       const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                       int& emergencyTripsLeft, bool lift2Operational) {
    if (!isValidRoom(targetFloor, targetRoom)) {
        cout << "That room does not exist. Rooms run from F1-R1 to F5-R4.\n";
        return false;
    }
    if (targetFloor == currentFloor && targetRoom == currentRoom) {
        cout << "You are already in F" << currentFloor << "-R" << currentRoom << ".\n";
        return false;
    }

    char connType = CONN_NONE;
    if (!isDirectlyConnected(currentFloor, currentRoom, targetFloor, targetRoom,
                             horizontalConn, connType)) {
        cout << "There is no direct passage from F" << currentFloor << "-R" << currentRoom
                  << " to F" << targetFloor << "-R" << targetRoom << ". Type 'look' to see the exits.\n";
        return false;
    }

    bool passageOpen = canTraverse(targetFloor, targetRoom, connType, inventory, inventoryCount,
                               emergencyTripsLeft, lift2Operational);
    if (connType == conn_liftTwo) {
        passageOpen = passageOpen && canUseLift2(currentFloor, targetFloor, lift2Operational, emergencyTripsLeft);
    }
    if (!passageOpen) {
        if (connType == CONN_LOCKED_DOOR) {
            cout << "The door is locked. You need the Master Key.\n";
        } else if (connType == conn_liftTwo) {
            cout << "Lift 2 is out of service. Install the Fuse and carry the Lift Pass, "
                      << "or use the Emergency Access Card.\n";
        } else {
            cout << "You cannot go that way.\n";
        }
        return false;
    }

    int deltaEnergy = COST_MOVE_ORDINARY_ENERGY;
    int deltaTime = COST_MOVE_ORDINARY_TIME;
    const char* moveDescription = "walk through the door";
    if (connType == CONN_WINDOW) {
        deltaEnergy = COST_MOVE_WINDOW_ENERGY;
        deltaTime = COST_MOVE_WINDOW_TIME;
        moveDescription = "climb through the window";
    } else if (connType == conn_liftOne || connType == conn_liftTwo) {
        deltaEnergy = COST_MOVE_LIFT_ENERGY;
        deltaTime = COST_MOVE_LIFT_TIME;
        if (connType == conn_liftOne) moveDescription = "ride Lift 1";
        else moveDescription = "ride Lift 2";
    } else if (connType == conn_stairs) {
        moveDescription = "take the stairs";
    } else if (connType == CONN_LOCKED_DOOR) {
        moveDescription = "unlock the door with the Master Key and walk through";
    }

    if (connType == conn_liftTwo && !lift2Operational) {
        emergencyTripsLeft--;
        cout << "Emergency Access Card used. Emergency trips left: "
                  << emergencyTripsLeft << ".\n";
    }

    applyResourceDelta(energy, time, deltaEnergy, deltaTime);
    currentFloor = targetFloor;
    currentRoom = targetRoom;
    cout << "You " << moveDescription << " to F" << currentFloor << "-R" << currentRoom
              << " (" << getRoomName(currentFloor, currentRoom) << ").\n";
    return true;
}

bool handleInspectCommand(int currentFloor, int currentRoom,
                          int& energy, int& time,
                          const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int entityCount,
                          bool objectives[NUM_OBJECTIVES], int& score) {
    if (!isValidRoom(currentFloor, currentRoom)) return false;
    if (entityCount < 0 || entityCount > MAX_ENTITIES_PER_ROOM) return false;

    applyResourceDelta(energy, time, COST_INSPECT_ENERGY, COST_INSPECT_TIME);
    cout << "You search F" << currentFloor << "-R" << currentRoom
              << " (" << getRoomName(currentFloor, currentRoom) << ").\n";
    if (entityCount == 0) {
        cout << "  Nothing of interest here.\n";
    }

    for (int itemIdx = 0; itemIdx < entityCount; itemIdx++) {
        char itemSymbol = roomEntities[currentFloor - 1][currentRoom - 1][itemIdx];
        cout << "  [" << itemSymbol << "] " << getEntityName(itemSymbol);

        int clueObjectiveIdx = -1;
        if (itemSymbol == ENT_CLUE_4) clueObjectiveIdx = OBJ_CLUE_4;
        else if (itemSymbol == ENT_CLUE_2) clueObjectiveIdx = OBJ_CLUE_2;
        else if (itemSymbol == ENT_CLUE_7) clueObjectiveIdx = OBJ_CLUE_7;

        if (clueObjectiveIdx >= 0 && !objectives[clueObjectiveIdx]) {
            objectives[clueObjectiveIdx] = true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
            cout << "  <-- clue digit noted! (+" << SCORE_CLUE_FOUND << " points)";
        } else if (clueObjectiveIdx >= 0) {
            cout << "  (already noted)";
        } else if (itemSymbol == ENT_CABINET_TRAIN_KEY) {
            if (objectives[OBJ_CABINET_UNLOCKED]) cout << "  (cabinet open: the Train Key is inside)";
            else cout << "  (locked: needs a 3-digit code)";
        }
        cout << "\n";
    }
    return true;
}

bool handleCollectCommand(char itemSymbol, int currentFloor, int currentRoom,
                          int& energy, int& time, int& score,
                          char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int& entityCount,
                          char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                          bool objectives[NUM_OBJECTIVES]) {
    if (!isValidRoom(currentFloor, currentRoom)) return false;
    if (findEntityIndex(roomEntities, currentFloor, currentRoom, entityCount, itemSymbol) < 0) {
        cout << "There is no such item in this room.\n";
        return false;
    }

    // Things that are in the room but cannot be carried away.
    switch (itemSymbol) {
        case ENT_CLUE_4:
        case ENT_CLUE_2:
        case ENT_CLUE_7:
            cout << "Clue digits are not picked up. Use 'inspect' to note them.\n";
            return false;
        case ENT_CAT:
            cout << "The cat will not come by hand. Use the Cat Carrier here ('use carrier').\n";
            return false;
        case ENT_PASSENGER:
            cout << "The passenger is injured. Use the Medical Kit here ('use medkit').\n";
            return false;
        case ENT_CONTROL_PANEL:
            cout << "The Control Panel is fixed to the wall. Use the Fuse here ('use fuse').\n";
            return false;
        case ENT_CABINET_TRAIN_KEY:
            if (!objectives[OBJ_CABINET_UNLOCKED]) {
                cout << "The cabinet is locked. Enter the code with 'unlock <code>'.\n";
                return false;
            }
            break;
        default:
            break;
    }

    // Consumables take effect immediately and never enter the inventory.
    // Each case only sets its bonus; the shared steps below are written once.
    int bonusEnergy = 0;
    int bonusTime = 0;
    switch (itemSymbol) {
        case ENT_ENERGY_PACK:       bonusEnergy = BONUS_ENERGY_PACK;       break;
        case ENT_EMERGENCY_TOOLKIT: bonusEnergy = BONUS_EMERGENCY_TOOLKIT; break;
        case ENT_OBSERVATION_TOKEN: bonusTime = BONUS_OBSERVATION_TOKEN;   break;
        default:                    break;
    }
    if (bonusEnergy > 0 || bonusTime > 0) {
        removeEntityFromRoom(roomEntities, currentFloor, currentRoom, entityCount, itemSymbol);
        applyResourceDelta(energy, time, bonusEnergy, bonusTime);
        cout << getEntityName(itemSymbol) << " used: +";
        if (bonusEnergy > 0) cout << bonusEnergy << " Energy.\n";
        else cout << bonusTime << " Time.\n";
        return true;
    }

    // Everything else goes into the inventory.
    if (inventoryCount >= MAX_INVENTORY_CAPACITY) {
        cout << "Your inventory is full.\n";
        return false;
    }
    if (!addItem(inventory, inventoryCount, itemSymbol)) return false;
    removeEntityFromRoom(roomEntities, currentFloor, currentRoom, entityCount, itemSymbol);
    applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);

    switch (itemSymbol) {
        case ENT_MASTER_KEY:
            objectives[OBJ_MASTER_KEY] = true;
            applyScoreDelta(score, SCORE_KEY_COLLECT);
            cout << "You take the Master Key. (+" << SCORE_KEY_COLLECT << " points)\n";
            break;
        case ENT_LIFT_PASS:
            objectives[OBJ_LIFT_PASS] = true;
            applyScoreDelta(score, SCORE_LIFT_PASS);
            cout << "You take the Lift Pass. (+" << SCORE_LIFT_PASS << " points)\n";
            break;
        case ENT_CABINET_TRAIN_KEY:
            objectives[OBJ_TRAIN_KEY] = true;
            applyScoreDelta(score, SCORE_TRAIN_KEY);
            cout << "You take the Train Key from the cabinet. (+" << SCORE_TRAIN_KEY << " points)\n";
            break;
        case ENT_FUSE:
            objectives[OBJ_FUSE_COLLECTED] = true;
            cout << "You take the Fuse. Install it at the Control Panel in F3-R4.\n";
            break;
        case ENT_CAT_CARRIER:
            objectives[OBJ_CAT_CARRIER] = true;
            cout << "You take the Cat Carrier. The cat is waiting in F3-R3.\n";
            break;
        case ENT_EMERGENCY_CARD:
            cout << "You take the Emergency Access Card: " << emergencyCard_trips
                      << " emergency trips on Lift 2.\n";
            break;
        default:
            cout << "You take the " << getEntityName(itemSymbol) << ".\n";
            break;
    }
    refreshLift2Status(objectives, inventory, inventoryCount);
    if (itemSymbol == ENT_LIFT_PASS) {
        printLift2Status(objectives, "Lift 2 still needs the Fuse installed at the Control Panel.\n");
    }
    return true;
}

bool handleUseCommand(char itemSymbol, int currentFloor, int currentRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES]) {
    if (!isValidRoom(currentFloor, currentRoom)) return false;
    if (!hasItem(inventory, inventoryCount, itemSymbol)) {
        cout << "You are not carrying that item.\n";
        return false;
    }

    switch (itemSymbol) {
        case ENT_MEDICAL_KIT:
            if (currentFloor != passenger_floor || currentRoom != passenger_room) {
                cout << "There is nobody to treat here. The passenger is in F"
                          << passenger_floor << "-R" << passenger_room << ".\n";
                return false;
            }
            if (objectives[OBJ_PASSENGER_RESCUED]) {
                cout << "The passenger has already been rescued.\n";
                return false;
            }
            removeItem(inventory, inventoryCount, ENT_MEDICAL_KIT);
            objectives[OBJ_PASSENGER_RESCUED] = true;
            applyScoreDelta(score, SCORE_RESCUE_PASSENGER);
            cout << "You treat the passenger, who can now walk with you. (+"
                      << SCORE_RESCUE_PASSENGER << " points)\n";
            break;

        case ENT_CAT_CARRIER:
            if (currentFloor != cat_floor || currentRoom != cat_room) {
                cout << "There is no cat here. The cat is in F" << cat_floor << "-R" << cat_room << ".\n";
                return false;
            }
            if (objectives[OBJ_CAT_SECURED]) {
                cout << "The cat is already safe in the carrier.\n";
                return false;
            }
            objectives[OBJ_CAT_SECURED] = true;
            applyScoreDelta(score, SCORE_SECURE_CAT);
            cout << "The cat climbs into the carrier. (+" << SCORE_SECURE_CAT << " points)\n";
            break;

        case ENT_FUSE:
            if (currentFloor != controlPanel_floor || currentRoom != controlPanel_room) {
                cout << "The Fuse fits the Control Panel in F" << controlPanel_floor << "-R" << controlPanel_room << ".\n";
                return false;
            }
            if (!installFuseControlPanel(inventory, inventoryCount, objectives, score)) {
                cout << "The Control Panel already has a fuse.\n";
                return false;
            }
            cout << "You insert the Fuse into the Control Panel. (+" << SCORE_INSTALL_FUSE << " points)\n";
            break;

        case ENT_CABINET_TRAIN_KEY:
            if (currentFloor != trainPlatform_floor || currentRoom != trainPlatform_room) {
                cout << "The Train Key is used at the Train Boarding Platform (F"
                          << trainPlatform_floor << "-R" << trainPlatform_room << ").\n";
                return false;
            }
            if (objectives[OBJ_TRAIN_PREPARED]) {
                cout << "The train is already prepared.\n";
                return false;
            }
            objectives[OBJ_TRAIN_PREPARED] = true;
            applyScoreDelta(score, SCORE_PREPARE_TRAIN);
            cout << "You start the train with the Train Key. (+" << SCORE_PREPARE_TRAIN << " points)\n";
            if (!objectives[OBJ_PASSENGER_RESCUED] || !objectives[OBJ_CAT_SECURED]) {
                cout << "The train will not leave until the passenger and the cat are both safe.\n";
            }
            break;

        case ENT_MASTER_KEY:
            cout << "The Master Key works by itself when you move through the locked door.\n";
            return false;

        case ENT_LIFT_PASS:
        case ENT_EMERGENCY_CARD:
            cout << "That works by itself when you ride Lift 2.\n";
            return false;

        default:
            cout << "That item cannot be used like this.\n";
            return false;
    }

    applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
    refreshLift2Status(objectives, inventory, inventoryCount);
    if (itemSymbol == ENT_FUSE) {
        printLift2Status(objectives, "Lift 2 has power. You still need the Lift Pass to ride it.\n");
    }
    return true;
}

bool handleUnlockCabinetCommand(const char* code, int currentFloor, int currentRoom,
                                bool objectives[NUM_OBJECTIVES], int& score,
                                char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                                int& entityCount) {
    if (!isValidRoom(currentFloor, currentRoom) || code == nullptr) return false;
    if (objectives[OBJ_CABINET_UNLOCKED]) {
        cout << "The cabinet is already open.\n";
        return false;
    }
    if (findEntityIndex(roomEntities, currentFloor, currentRoom, entityCount,
                        ENT_CABINET_TRAIN_KEY) < 0) {
        cout << "There is no cabinet in this room. It is in F"
                  << cabinet_floor << "-R" << cabinet_room << ".\n";
        return false;
    }
    if (!objectives[OBJ_CLUE_4] || !objectives[OBJ_CLUE_2] || !objectives[OBJ_CLUE_7]) {
        cout << "You have not found all three clue digits yet.\n";
        return false;
    }
    if (!verifyCabinetCode(code, objectives)) {
        cout << "Wrong code. The cabinet stays locked.\n";
        return false;
    }
    objectives[OBJ_CABINET_UNLOCKED] = true;
    applyScoreDelta(score, SCORE_CABINET_UNLOCK);
    cout << "The cabinet opens. (+" << SCORE_CABINET_UNLOCK
              << " points) The Train Key is inside: collect it with 'collect ^'.\n";
    return true;
}

// True when the game is over (won, failed, or a resource has run out).
bool checkEndConditions(int energy, int time, const bool objectives[NUM_OBJECTIVES]) {
    if (objectives[OBJ_MISSION_WON] || objectives[OBJ_MISSION_FAILED]) return true;
    return energy <= 0 || time <= 0;
}

// ---------------------------------------------------------------------------
// Simulation lifecycle
// ---------------------------------------------------------------------------

// Victory: train prepared, passenger and cat safe, player on the platform.
// Victory is checked first, so the winning action counts even if it used
// the last point of Energy or Time.
static void evaluateMission(int floor, int room, int energy, int time, int& score,
                            bool objectives[NUM_OBJECTIVES]) {
    if (objectives[OBJ_MISSION_WON] || objectives[OBJ_MISSION_FAILED]) return;
    bool onPlatform = (floor == trainPlatform_floor && room == trainPlatform_room);
    if (onPlatform && objectives[OBJ_TRAIN_PREPARED] &&
        objectives[OBJ_PASSENGER_RESCUED] && objectives[OBJ_CAT_SECURED]) {
        objectives[OBJ_MISSION_WON] = true;
        applyScoreDelta(score, SCORE_MISSION_VICTORY);
    } else if (energy <= 0 || time <= 0) {
        objectives[OBJ_MISSION_FAILED] = true;
    }
}

static void showTurn(int floor, int room, int energy, int time, int score,
                     const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                     int emergencyTripsLeft,
                     const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                     const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                     const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    renderDashboard(floor, room, energy, time, score, inventory, inventoryCount, emergencyTripsLeft);
    renderRoomDetails(floor, room, roomEntities, entityCounts[floor - 1][room - 1]);
    renderExits(floor, room, horizontalConn);
}

// Asks for a starting room until a valid, playable one is given.
static bool chooseStartingRoom(int& playerFloor, int& playerRoom,
                               const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    char line[MAX_LINE_LEN];
    while (true) {
        cout << "\nChoose your starting room (for example F1-R1): " << flush;
        if (!readLine(cin, line, MAX_LINE_LEN)) return false;
        trimWhitespace(line);
        int chosenFloor = 0;
        int chosenRoom = 0;
        if (!parseRoomLabel(line, chosenFloor, chosenRoom)) {
            if (parseFloorOnly(line, chosenFloor)) printFloorHint(chosenFloor);
            else cout << "That is not a room. Rooms run from F1-R1 to F5-R4.\n";
            continue;
        }
        if (!validateStartingRoom(chosenFloor, chosenRoom, horizontalConn)) {
            cout << "F" << chosenFloor << "-R" << chosenRoom << " cannot be a starting room: "
                      << "the rest of the building cannot be reached from it.\n";
            continue;
        }
        playerFloor = chosenFloor;
        playerRoom = chosenRoom;
        return true;
    }
}

// Start menu: new game or resume. Returns false when the player leaves.
static bool runStartMenu(int& playerFloor, int& playerRoom,
                         int& energy, int& time, int& score,
                         char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                         bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                         const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                         char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                         int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    char line[MAX_LINE_LEN];
    while (true) {
        cout << "\n  1  new     start a new game\n"
                  << "  2  resume  continue from " << saveFile_path << "\n"
                  << "  3  quit    leave\n"
                  << "Your choice (number or word): " << flush;
        if (!readLine(cin, line, MAX_LINE_LEN)) return false;
        trimWhitespace(line);
        toLowerCase(line);

        if (stringEquals(line, "quit") || stringEquals(line, "exit") || stringEquals(line, "3")) {
            return false;
        }
        if (stringEquals(line, "resume") || stringEquals(line, "load") || stringEquals(line, "2")) {
            if (isSavedGameFinished(saveFile_path)) {
                cout << "That saved game has already finished. Choose 'new' to play again.\n";
                continue;
            }
            if (!loadGameStateFromFile(saveFile_path, playerFloor, playerRoom, energy, time, score,
                                       inventory, inventoryCount, objectives, emergencyTripsLeft,
                                       roomEntities, entityCounts)) {
                cout << "No usable save file was found at " << saveFile_path << ".\n";
                continue;
            }
            cout << "Saved game loaded.\n";
            return true;
        }
        if (stringEquals(line, "new") || stringEquals(line, "1")) {
            if (isValidRoom(playerFloor, playerRoom)) {
                // The state file fixed the starting room: it must still be playable.
                if (validateStartingRoom(playerFloor, playerRoom, horizontalConn)) return true;
                cout << "The starting room in the state file is not playable.\n";
            }
            return chooseStartingRoom(playerFloor, playerRoom, horizontalConn);
        }
        cout << "Please type 1, 2 or 3 (or new, resume, quit).\n";
    }
}

// Builds one audit line: "12 | move F2-R1 | OK | F2-R1 | E=90 T=95 S=10"
// Adds a label and a number to an audit line, e.g. " E=" and 97 -> " E=97".
static void appendLabelAndInt(char* auditLine, const char* label, int value) {
    appendString(auditLine, label, auditLine_maxLen);
    appendInt(auditLine, value, auditLine_maxLen);
}

void recordAudit(char**& auditLog, int& auditCount, int& auditCapacity,
                        const char* commandText, int result,
                        int floor, int room, int energy, int time, int score) {
    char auditLine[auditLine_maxLen];
    auditLine[0] = '\0';
    appendInt(auditLine, auditCount + 1, auditLine_maxLen);
    appendString(auditLine, " | ", auditLine_maxLen);
    appendString(auditLine, commandText, auditLine_maxLen - 60); // leave room for the rest
    if (result == cmdResult_ok) appendString(auditLine, " | OK", auditLine_maxLen);
    else if (result == cmdResult_rejected) appendString(auditLine, " | REJECTED", auditLine_maxLen);
    else appendString(auditLine, " | INFO", auditLine_maxLen);
    appendLabelAndInt(auditLine, " | F", floor);
    appendLabelAndInt(auditLine, "-R", room);
    appendLabelAndInt(auditLine, " | E=", energy);
    appendLabelAndInt(auditLine, " T=", time);
    appendLabelAndInt(auditLine, " S=", score);
    appendAuditEntry(auditLog, auditCount, auditCapacity, auditLine);
}

// Carries out ONE typed command and returns cmdResult_ok, cmdResult_rejected,
// cmdResult_info or cmdResult_quit. Both the console loop and the graphical
// front end call this, so the game rules exist in exactly one place.
int processCommand(const char* commandLine,
                   int& playerFloor, int& playerRoom,
                   int& energy, int& time, int& score,
                   char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                   bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                   const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                   char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    if (commandLine == nullptr) return cmdResult_rejected;
    char line[MAX_LINE_LEN];
    char verb[MAX_NAME_LEN];
    char argument[MAX_LINE_LEN];
    copyString(line, commandLine, MAX_LINE_LEN);
    trimWhitespace(line);
    if (line[0] == '\0') return cmdResult_info;
    splitCommand(line, verb, MAX_NAME_LEN, argument, MAX_LINE_LEN);

    // A room typed on its own ("F2-R1") is treated as "move F2-R1".
    int typedFloor = 0;
    int typedRoom = 0;
    if (parseRoomLabel(line, typedFloor, typedRoom)) {
        copyString(verb, "move", MAX_NAME_LEN);
        copyString(argument, line, MAX_LINE_LEN);
    }

    int result = cmdResult_info;
    int& currentRoomItemCount = entityCounts[playerFloor - 1][playerRoom - 1];

    if (stringEquals(verb, "move") || stringEquals(verb, "go") || stringEquals(verb, "m")) {
        int targetFloor = 0;
        int targetRoom = 0;
        if (!parseRoomLabel(argument, targetFloor, targetRoom)) {
            if (parseFloorOnly(argument, targetFloor)) printFloorHint(targetFloor);
            else cout << "Move where? Give a room such as F2-R1.\n";
            renderExits(playerFloor, playerRoom, horizontalConn);
            result = cmdResult_rejected;
        } else {
            bool playerMoved = handleMoveCommand(targetFloor, targetRoom, playerFloor, playerRoom,
                                           energy, time, horizontalConn, inventory, inventoryCount,
                                           emergencyTripsLeft, objectives[OBJ_LIFT2_ACTIVE]);
            if (playerMoved) result = cmdResult_ok;
            else result = cmdResult_rejected;
        }
    } else if (stringEquals(verb, "inspect") || stringEquals(verb, "search") ||
               stringEquals(verb, "i")) {
        bool actionDone = handleInspectCommand(playerFloor, playerRoom, energy, time,
                                         roomEntities, currentRoomItemCount, objectives, score);
        if (actionDone) result = cmdResult_ok;
        else result = cmdResult_rejected;
    } else if (stringEquals(verb, "collect") || stringEquals(verb, "take") ||
               stringEquals(verb, "pick") || stringEquals(verb, "c")) {
        toLowerCase(argument);
        char itemSymbol = symbolFromArgument(argument);
        if (itemSymbol == ENT_NONE || !isEntitySymbol(itemSymbol)) {
            cout << "Collect what? Give an item symbol or name, e.g. collect key.\n";
            result = cmdResult_rejected;
        } else {
            bool actionDone = handleCollectCommand(itemSymbol, playerFloor, playerRoom, energy, time, score,
                                             roomEntities, currentRoomItemCount, inventory, inventoryCount,
                                             objectives);
            if (actionDone && itemSymbol == ENT_EMERGENCY_CARD) emergencyTripsLeft = emergencyCard_trips;
            if (actionDone) result = cmdResult_ok;
            else result = cmdResult_rejected;
        }
    } else if (stringEquals(verb, "use") || stringEquals(verb, "u")) {
        toLowerCase(argument);
        char itemSymbol = symbolFromArgument(argument);
        if (itemSymbol == ENT_NONE || !isEntitySymbol(itemSymbol)) {
            cout << "Use what? Give an item symbol or name, e.g. use fuse.\n";
            result = cmdResult_rejected;
        } else {
            bool actionDone = handleUseCommand(itemSymbol, playerFloor, playerRoom, energy, time, score,
                                         inventory, inventoryCount, objectives);
            // The rescued passenger and the secured cat leave their rooms.
            if (actionDone && itemSymbol == ENT_MEDICAL_KIT) {
                removeEntityFromRoom(roomEntities, playerFloor, playerRoom, currentRoomItemCount, ENT_PASSENGER);
            }
            if (actionDone && itemSymbol == ENT_CAT_CARRIER) {
                removeEntityFromRoom(roomEntities, playerFloor, playerRoom, currentRoomItemCount, ENT_CAT);
            }
            if (actionDone) result = cmdResult_ok;
            else result = cmdResult_rejected;
        }
    } else if (stringEquals(verb, "unlock")) {
        bool actionDone = handleUnlockCabinetCommand(argument, playerFloor, playerRoom, objectives,
                                               score, roomEntities, currentRoomItemCount);
        if (actionDone) applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
        if (actionDone) result = cmdResult_ok;
        else result = cmdResult_rejected;
    } else if (stringEquals(verb, "look") || stringEquals(verb, "l") || stringEquals(verb, "exits")) {
        showTurn(playerFloor, playerRoom, energy, time, score, inventory, inventoryCount,
                 emergencyTripsLeft, horizontalConn, roomEntities, entityCounts);
    } else if (stringEquals(verb, "map")) {
        renderLiveBuilding(playerFloor, playerRoom, horizontalConn, roomEntities, entityCounts);
    } else if (stringEquals(verb, "blueprint")) {
        renderAsciiBuilding(playerFloor, playerRoom);
    } else if (stringEquals(verb, "status") || stringEquals(verb, "inventory") ||
               stringEquals(verb, "inv")) {
        renderDashboard(playerFloor, playerRoom, energy, time, score, inventory, inventoryCount,
                        emergencyTripsLeft);
    } else if (stringEquals(verb, "objectives") || stringEquals(verb, "obj")) {
        renderObjectivesChecklist(objectives);
    } else if (stringEquals(verb, "clear")) {
        clearScreen();
    } else if (stringEquals(verb, "help") || stringEquals(verb, "h") || stringEquals(verb, "?")) {
        printHelp();
    } else if (stringEquals(verb, "save")) {
        if (saveGameStateToFile(saveFile_path, playerFloor, playerRoom, energy, time, score,
                                inventory, inventoryCount, objectives, emergencyTripsLeft,
                                roomEntities, entityCounts)) {
            cout << "Game saved to " << saveFile_path << ".\n";
        } else {
            cout << "Could not write " << saveFile_path << " (does the out/ folder exist?).\n";
            result = cmdResult_rejected;
        }
    } else if (stringEquals(verb, "load") || stringEquals(verb, "resume")) {
        if (isSavedGameFinished(saveFile_path)) {
            cout << "That saved game has already finished. Nothing was changed.\n";
            result = cmdResult_rejected;
        } else if (loadGameStateFromFile(saveFile_path, playerFloor, playerRoom, energy, time, score,
                                  inventory, inventoryCount, objectives, emergencyTripsLeft,
                                  roomEntities, entityCounts)) {
            cout << "Saved game loaded.\n";
            showTurn(playerFloor, playerRoom, energy, time, score, inventory, inventoryCount,
                     emergencyTripsLeft, horizontalConn, roomEntities, entityCounts);
        } else {
            cout << "No usable save file was found. Nothing was changed.\n";
            result = cmdResult_rejected;
        }
    } else if (stringEquals(verb, "quit") || stringEquals(verb, "exit") ||
               stringEquals(verb, "pause") || stringEquals(verb, "q")) {
        result = cmdResult_quit;
    } else if (stringEquals(verb, "door") || stringEquals(verb, "window") || stringEquals(verb, "lift") ||
               stringEquals(verb, "stairs") || stringEquals(verb, "elevator")) {
        cout << "Doors, windows, stairs and lifts are used by moving to the room on the other side.\n"
                  << "Type move and the room, for example: move F2-R1\n";
        renderExits(playerFloor, playerRoom, horizontalConn);
        result = cmdResult_rejected;
    } else {
        int typedFloorNumber = 0;
        if (parseFloorOnly(verb, typedFloorNumber)) {
            printFloorHint(typedFloorNumber);
        } else {
            cout << "Unknown command '" << verb << "'. To move, type move and a room (for example "
                      << "move F2-R1). Type help for all commands.\n";
        }
        renderExits(playerFloor, playerRoom, horizontalConn);
        result = cmdResult_rejected;
    }

    if (result == cmdResult_ok) {
        evaluateMission(playerFloor, playerRoom, energy, time, score, objectives);
    }
    return result;
}

// Ends a session: saves the state and, if the game is over, writes the
// summary report with the session audit.
void finishSession(bool gameOver,
                   int playerFloor, int playerRoom, int energy, int time, int score,
                   const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                   const bool objectives[NUM_OBJECTIVES], int emergencyTripsLeft,
                   const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                   const char* const* auditLog, int auditCount) {
    // The final state is always saved, whether the game was paused or finished.
    bool stateSaved = saveGameStateToFile(saveFile_path, playerFloor, playerRoom, energy, time, score,
                                     inventory, inventoryCount, objectives, emergencyTripsLeft,
                                     roomEntities, entityCounts);

    if (gameOver) {
        bool playerWon = objectives[OBJ_MISSION_WON];
        if (playerWon) {
            printHeader("VICTORY - the last train leaves with everyone on board!");
            cout << " Full mission bonus: +" << SCORE_MISSION_VICTORY << " points\n";
        } else {
            printHeader("MISSION FAILED");
            if (energy <= 0) cout << " You ran out of Energy.\n";
            else cout << " You ran out of Time.\n";
        }
        renderDashboard(playerFloor, playerRoom, energy, time, score, inventory, inventoryCount,
                        emergencyTripsLeft);
        renderObjectivesChecklist(objectives);
        writeGameSummaryReport(summaryFile_path, score, energy, time, objectives, playerWon);
        if (appendSessionAudit(summaryFile_path, auditLog, auditCount)) {
            cout << "\nSummary written to " << summaryFile_path << ".\n";
        }
    } else if (stateSaved) {
        cout << "\nGame paused and saved to " << saveFile_path
                  << ". Choose 'resume' next time to continue.\n";
    } else {
        cout << "\nThe game could not be saved (does the out/ folder exist?).\n";
    }
}

void runSimulation(int& playerFloor, int& playerRoom,
                   int& energy, int& time, int& score,
                   char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                   bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                   char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                   char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    if (!runStartMenu(playerFloor, playerRoom, energy, time, score, inventory, inventoryCount,
                      objectives, emergencyTripsLeft, horizontalConn, roomEntities, entityCounts)) {
        cout << "\nGoodbye.\n";
        return;
    }

    // Dynamically allocated session audit (released before this function ends).
    char** auditLog = nullptr;
    int auditCount = 0;
    int auditCapacity = 0;

    printHeader("THE LAST TRAIN - rescue the passenger and the cat, then board the train");
    printHelp();
    renderLiveBuilding(playerFloor, playerRoom, horizontalConn, roomEntities, entityCounts);
    showTurn(playerFloor, playerRoom, energy, time, score, inventory, inventoryCount,
             emergencyTripsLeft, horizontalConn, roomEntities, entityCounts);

    char inputLine[MAX_LINE_LEN];
    bool gameOver = false;
    bool paused = false;

    while (!gameOver && !paused) {
        cout << "\n> " << flush;
        if (!readLine(cin, inputLine, MAX_LINE_LEN)) {
            cout << "\n(End of input.)\n";
            paused = true;
            break;
        }
        trimWhitespace(inputLine);
        if (inputLine[0] == '\0') continue;

        int result = processCommand(inputLine, playerFloor, playerRoom, energy, time, score,
                                    inventory, inventoryCount, objectives, emergencyTripsLeft,
                                    horizontalConn, roomEntities, entityCounts);
        if (result == cmdResult_quit) {
            paused = true;
            break;
        }
        recordAudit(auditLog, auditCount, auditCapacity, inputLine, result,
                    playerFloor, playerRoom, energy, time, score);

        if (checkEndConditions(energy, time, objectives)) {
            gameOver = true;
        } else if (result == cmdResult_ok) {
            // After every successful action: the updated map, then the dashboard
            renderLiveBuilding(playerFloor, playerRoom, horizontalConn, roomEntities, entityCounts);
            showTurn(playerFloor, playerRoom, energy, time, score, inventory, inventoryCount,
                     emergencyTripsLeft, horizontalConn, roomEntities, entityCounts);
        }
    }

    finishSession(gameOver, playerFloor, playerRoom, energy, time, score, inventory, inventoryCount,
                  objectives, emergencyTripsLeft, roomEntities, entityCounts, auditLog, auditCount);
    freeAuditLog(auditLog, auditCount, auditCapacity);
}
