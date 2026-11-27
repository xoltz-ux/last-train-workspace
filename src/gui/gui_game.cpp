#include "gui_game.h"
#include "gui_anim.h"
#include "gui_assets.h"
#include "gui_draw.h"
#include "gui_layout.h"
#include "simulator.h"
#include "physics.h"
#include "level.h"
#include "util.h"
#include <iostream>
#include <sstream>

using namespace std;

// ---------------------------------------------------------------------------
// Message log: a ring of the most recent lines
// ---------------------------------------------------------------------------
const int log_max = 60;
const int log_lineLen = 64;
const int log_wrapAt = 44;          // characters that fit in one panel line
static char log_lines[log_max][log_lineLen];
static int logCount = 0;            // lines stored (up to log_max)
static int logNext = 0;             // where the next line goes

void clearMessageLog() {
    logCount = 0;
    logNext = 0;
}

static void storeLogLine(const char* text) {
    copyString(log_lines[logNext], text, log_lineLen);
    logNext = (logNext + 1) % log_max;
    if (logCount < log_max) logCount++;
}

// Adds a message, breaking it into several lines at spaces if it is long.
void addLogMessage(const char* text) {
    if (text == nullptr) return;
    char line[log_lineLen];
    int length = 0;
    int lastSpace = -1;
    int i = 0;
    while (text[i] == ' ') i++;                     // drop indentation
    for (; text[i] != '\0'; i++) {
        line[length] = text[i];
        if (text[i] == ' ') lastSpace = length;
        length++;
        if (length >= log_wrapAt) {
            if (lastSpace > 0) {                     // break at the last space
                line[lastSpace] = '\0';
                storeLogLine(line);
                int carried = 0;
                for (int k = lastSpace + 1; k < length; k++) {
                    line[carried] = line[k];
                    carried++;
                }
                length = carried;
            } else {                                 // one very long word
                line[length] = '\0';
                storeLogLine(line);
                length = 0;
            }
            lastSpace = -1;
        }
    }
    line[length] = '\0';
    if (length > 0) storeLogLine(line);
}

int getLogCount() {
    return logCount;
}

// index 0 = oldest stored line, getLogCount() - 1 = newest
const char* getLogLine(int index) {
    int oldest = (logNext - logCount + log_max) % log_max;
    return log_lines[(oldest + index) % log_max];
}

// ---------------------------------------------------------------------------
// Capturing what the game logic prints
// ---------------------------------------------------------------------------
static stringstream* captureStream = nullptr;
static streambuf* originalCoutBuffer = nullptr;

void beginCapture() {
    if (captureStream != nullptr) return;
    captureStream = new stringstream();
    originalCoutBuffer = cout.rdbuf(captureStream->rdbuf());
}

static bool isDecorationLine(const char* line) {
    // header bars made of '=' or '-' and empty lines are not shown in the log
    bool onlyDecoration = true;
    for (int i = 0; line[i] != '\0'; i++) {
        if (line[i] != '=' && line[i] != '-' && line[i] != ' ') onlyDecoration = false;
    }
    return onlyDecoration;
}

void endCapture() {
    if (captureStream == nullptr) return;
    cout.rdbuf(originalCoutBuffer);
    char line[MAX_LINE_LEN];
    while (readLine(*captureStream, line, MAX_LINE_LEN)) {
        if (!isDecorationLine(line)) addLogMessage(line);
    }
    delete captureStream;
    captureStream = nullptr;
}

// ---------------------------------------------------------------------------
// Typed commands
// ---------------------------------------------------------------------------
static void firstWord(const char* line, char* word, int wordSize) {
    int i = 0;
    while (line[i] == ' ') i++;
    int length = 0;
    while (line[i] != '\0' && line[i] != ' ' && length < wordSize - 1) {
        word[length] = line[i];
        length++;
        i++;
    }
    word[length] = '\0';
    toLowerCase(word);
}

int classifyTypedCommand(const char* line) {
    char word[MAX_NAME_LEN];
    firstWord(line, word, MAX_NAME_LEN);
    if (stringEquals(word, "help") || stringEquals(word, "h") || stringEquals(word, "?")) return typed_help;
    if (stringEquals(word, "quit") || stringEquals(word, "exit") || stringEquals(word, "pause") ||
        stringEquals(word, "q") || stringEquals(word, "load") || stringEquals(word, "resume")) {
        return typed_menu;
    }
    if (stringEquals(word, "map") || stringEquals(word, "blueprint") || stringEquals(word, "look") ||
        stringEquals(word, "l") || stringEquals(word, "exits") || stringEquals(word, "status") ||
        stringEquals(word, "inventory") || stringEquals(word, "inv") || stringEquals(word, "objectives") ||
        stringEquals(word, "obj") || stringEquals(word, "clear")) {
        return typed_onScreen;
    }
    return typed_game;
}

// ---------------------------------------------------------------------------
// Running a command and reacting to what changed
// ---------------------------------------------------------------------------
static int countInInventory(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount, char symbol) {
    int found = 0;
    for (int i = 0; i < inventoryCount; i++) {
        if (inventory[i] == symbol) found++;
    }
    return found;
}

static void popupAtPlayer(int floor, int room, const char* text, int colorId, int line) {
    addPopup(text, (float)roomCenterX(room), (float)(floorWalkY(floor) - 112 - line * 18), colorId);
}

static void announceObjective(int objective, int floor, int room) {
    switch (objective) {
        case OBJ_CLUE_4:
        case OBJ_CLUE_2:
        case OBJ_CLUE_7:
            playSound(snd_page);
            popupAtPlayer(floor, room, "Clue found!", popup_blue, 1);
            break;
        case OBJ_CABINET_UNLOCKED:
            playSound(snd_unlock);
            popupAtPlayer(floor, room, "Cabinet unlocked!", popup_yellow, 1);
            break;
        case OBJ_FUSE_INSTALLED:
            playSound(snd_panel);
            popupAtPlayer(floor, room, "Power restored", popup_green, 1);
            break;
        case OBJ_LIFT2_ACTIVE:
            playSound(snd_ding);
            addPopup("Lift 2 running", (float)liftTwoCenterX(), (float)floorTopY(4), popup_blue);
            break;
        case OBJ_PASSENGER_RESCUED:
            playSound(snd_heart);
            popupAtPlayer(floor, room, "Passenger rescued!", popup_green, 1);
            enableFollower(true);
            break;
        case OBJ_CAT_SECURED:
            playSound(snd_bell);
            popupAtPlayer(floor, room, "Cat secured!", popup_green, 1);
            break;
        case OBJ_TRAIN_PREPARED:
            playSound(snd_whistle);
            popupAtPlayer(floor, room, "Train ready!", popup_yellow, 1);
            break;
        default:
            break;
    }
}

int runGuiCommand(const char* command,
                  int& playerFloor, int& playerRoom,
                  int& energy, int& time, int& score,
                  char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                  bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                  const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                  char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                  int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                  char**& auditLog, int& auditCount, int& auditCapacity) {
    // 1. Remember the state before the command
    int oldFloor = playerFloor;
    int oldRoom = playerRoom;
    int oldEnergy = energy;
    int oldTime = time;
    int oldScore = score;
    int oldTrips = emergencyTripsLeft;
    char oldInventory[MAX_INVENTORY_CAPACITY];
    int oldInventoryCount = inventoryCount;
    for (int i = 0; i < inventoryCount; i++) oldInventory[i] = inventory[i];
    bool oldObjectives[NUM_OBJECTIVES];
    for (int i = 0; i < NUM_OBJECTIVES; i++) oldObjectives[i] = objectives[i];
    char oldRoomItems[MAX_ENTITIES_PER_ROOM];
    int oldRoomItemCount = entityCounts[oldFloor - 1][oldRoom - 1];
    for (int i = 0; i < oldRoomItemCount; i++) oldRoomItems[i] = roomEntities[oldFloor - 1][oldRoom - 1][i];

    // 2. Run it through the normal game logic (its printed text goes to the log)
    char echo[MAX_LINE_LEN];
    copyString(echo, "> ", MAX_LINE_LEN);
    appendString(echo, command, MAX_LINE_LEN);
    addLogMessage(echo);
    beginCapture();
    int result = processCommand(command, playerFloor, playerRoom, energy, time, score,
                                inventory, inventoryCount, objectives, emergencyTripsLeft,
                                horizontalConn, roomEntities, entityCounts);
    endCapture();
    if (result != cmdResult_quit) {
        recordAudit(auditLog, auditCount, auditCapacity, command, result,
                    playerFloor, playerRoom, energy, time, score);
    }

    // 3. React to what changed
    if (result == cmdResult_rejected) {
        playHurtAnimation();
        playSound(snd_reject);
        return result;
    }

    if (playerFloor != oldFloor || playerRoom != oldRoom) {
        char connType = CONN_NONE;
        if (isDirectlyConnected(oldFloor, oldRoom, playerFloor, playerRoom, horizontalConn, connType)) {
            startMoveAnimation(oldFloor, oldRoom, playerFloor, playerRoom, connType);
        } else {
            resetAnimations(playerFloor, playerRoom);
        }
    }

    // new items in the inventory fly in from where they lay in the room
    for (int slot = 0; slot < inventoryCount; slot++) {
        char symbol = inventory[slot];
        if (countInInventory(inventory, slot + 1, symbol) <= countInInventory(oldInventory, oldInventoryCount, symbol)) {
            continue;   // this copy was already carried before
        }
        float fromX = (float)roomCenterX(oldRoom);
        float fromY = (float)(floorWalkY(oldFloor) - 20);
        for (int i = 0; i < oldRoomItemCount; i++) {
            if (oldRoomItems[i] == symbol) {
                getRoomItemPosition(oldFloor, oldRoom, i, fromX, fromY);
                break;
            }
        }
        float toX = 0.f;
        float toY = 0.f;
        getInventorySlotPosition(slot, toX, toY);
        addFlyingIcon(iconForEntity(symbol), fromX, fromY, toX, toY);
        if (symbol == ENT_MASTER_KEY || symbol == ENT_CABINET_TRAIN_KEY) playSound(snd_keys);
        else playSound(snd_pickup);
        popupAtPlayer(playerFloor, playerRoom, getEntityName(symbol), popup_white, 0);
    }

    // energy or time gained (Energy Pack, Toolkit, Observation Token)
    char text[48];
    if (energy > oldEnergy) {
        copyString(text, "+", 48);
        appendInt(text, energy - oldEnergy, 48);
        appendString(text, " Energy", 48);
        popupAtPlayer(playerFloor, playerRoom, text, popup_green, 0);
        playSound(snd_powerup);
    }
    if (time > oldTime) {
        copyString(text, "+", 48);
        appendInt(text, time - oldTime, 48);
        appendString(text, " Time", 48);
        popupAtPlayer(playerFloor, playerRoom, text, popup_blue, 0);
        playSound(snd_powerup);
    }

    for (int objective = 0; objective < NUM_OBJECTIVES; objective++) {
        if (objectives[objective] && !oldObjectives[objective]) {
            announceObjective(objective, playerFloor, playerRoom);
        }
    }

    if (score > oldScore) {
        copyString(text, "+", 48);
        appendInt(text, score - oldScore, 48);
        appendString(text, " points", 48);
        popupAtPlayer(playerFloor, playerRoom, text, popup_yellow, 2);
    }
    if (emergencyTripsLeft < oldTrips) {
        addPopup("Emergency trip used", (float)liftTwoCenterX() - 60.f,
                 (float)(floorWalkY(playerFloor) - 110), popup_blue);
    }

    // small "-2" marks next to the meters in the panel
    if (energy < oldEnergy) {
        copyString(text, "", 48);
        appendInt(text, energy - oldEnergy, 48);
        addPopup(text, (float)(panel_left + 262), (float)(panel_energyRowY - 18), popup_red);
    }
    if (time < oldTime) {
        copyString(text, "", 48);
        appendInt(text, time - oldTime, 48);
        addPopup(text, (float)(panel_left + 262), (float)(panel_timeRowY - 18), popup_red);
        if (time <= 20) playSound(snd_tick);
    }

    char word[MAX_NAME_LEN];
    firstWord(command, word, MAX_NAME_LEN);
    if (stringEquals(word, "save")) {
        playSound(snd_save);
        popupAtPlayer(playerFloor, playerRoom, "Game saved", popup_white, 0);
    }
    return result;
}

// ---------------------------------------------------------------------------
// Keyboard shortcuts
// ---------------------------------------------------------------------------
static void makeMoveCommand(int floor, int room, char* command, int commandSize) {
    copyString(command, "move F", commandSize);
    appendInt(command, floor, commandSize);
    appendString(command, "-R", commandSize);
    appendInt(command, room, commandSize);
}

bool buildMoveCommand(int direction, int playerFloor, int playerRoom,
                      const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                      char* command, int commandSize) {
    if (direction == dir_left || direction == dir_right) {
        int targetRoom = playerRoom - 1;
        if (direction == dir_right) targetRoom = playerRoom + 1;
        if (!isValidRoom(playerFloor, targetRoom)) {
            addLogMessage("There is no room further that way. Use Up / Down for stairs and lifts.");
            return false;
        }
        makeMoveCommand(playerFloor, targetRoom, command, commandSize);
        return true;
    }
    int step = 1;
    if (direction == dir_down) step = -1;
    // nearest floor first (Lift 2 skips floor 3, so look further than one floor);
    // on each floor try the same room number first, then the others
    char connType = CONN_NONE;
    for (int targetFloor = playerFloor + step; targetFloor >= 1 && targetFloor <= NUM_FLOORS; targetFloor += step) {
        if (isDirectlyConnected(playerFloor, playerRoom, targetFloor, playerRoom, horizontalConn, connType)) {
            makeMoveCommand(targetFloor, playerRoom, command, commandSize);
            return true;
        }
        for (int room = 1; room <= ROOMS_PER_FLOOR; room++) {
            if (isDirectlyConnected(playerFloor, playerRoom, targetFloor, room, horizontalConn, connType)) {
                makeMoveCommand(targetFloor, room, command, commandSize);
                return true;
            }
        }
    }
    if (direction == dir_up) addLogMessage("No stairs or lift go up from this room.");
    else addLogMessage("No stairs or lift go down from this room.");
    return false;
}

// Things in a room that cannot be picked up with "collect"
static bool isFixedThing(char symbol, const bool objectives[NUM_OBJECTIVES]) {
    switch (symbol) {
        case ENT_CLUE_4:
        case ENT_CLUE_2:
        case ENT_CLUE_7:
        case ENT_CAT:
        case ENT_PASSENGER:
        case ENT_CONTROL_PANEL:
            return true;
        case ENT_CABINET_TRAIN_KEY:
            return !objectives[OBJ_CABINET_UNLOCKED];
        default:
            return false;
    }
}

bool buildCollectCommand(int playerFloor, int playerRoom, const bool objectives[NUM_OBJECTIVES],
                         const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                         const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                         char* command, int commandSize) {
    int itemCount = entityCounts[playerFloor - 1][playerRoom - 1];
    for (int i = 0; i < itemCount; i++) {
        char symbol = roomEntities[playerFloor - 1][playerRoom - 1][i];
        if (!isFixedThing(symbol, objectives)) {
            copyString(command, "collect ", commandSize);
            char symbolText[2] = { symbol, '\0' };
            appendString(command, symbolText, commandSize);
            return true;
        }
    }
    addLogMessage("There is nothing here you can pick up.");
    return false;
}

static bool roomHas(const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                    const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR], int floor, int room, char symbol) {
    for (int i = 0; i < entityCounts[floor - 1][room - 1]; i++) {
        if (roomEntities[floor - 1][room - 1][i] == symbol) return true;
    }
    return false;
}

bool buildUseCommand(int playerFloor, int playerRoom, const bool objectives[NUM_OBJECTIVES],
                     const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                     const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                     const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                     char* command, int commandSize) {
    if (roomHas(roomEntities, entityCounts, playerFloor, playerRoom, ENT_PASSENGER) &&
        hasItem(inventory, inventoryCount, ENT_MEDICAL_KIT)) {
        copyString(command, "use %", commandSize);
        return true;
    }
    if (roomHas(roomEntities, entityCounts, playerFloor, playerRoom, ENT_CAT) &&
        hasItem(inventory, inventoryCount, ENT_CAT_CARRIER)) {
        copyString(command, "use @", commandSize);
        return true;
    }
    if (roomHas(roomEntities, entityCounts, playerFloor, playerRoom, ENT_CONTROL_PANEL) &&
        hasItem(inventory, inventoryCount, ENT_FUSE) && !objectives[OBJ_FUSE_INSTALLED]) {
        copyString(command, "use *", commandSize);
        return true;
    }
    if (playerFloor == trainPlatform_floor && playerRoom == trainPlatform_room &&
        hasItem(inventory, inventoryCount, ENT_CABINET_TRAIN_KEY)) {
        copyString(command, "use ^", commandSize);
        return true;
    }
    addLogMessage("Nothing to use here. Click an item in your bag to use it.");
    return false;
}

bool buildItemClickCommand(char itemSymbol, const bool objectives[NUM_OBJECTIVES],
                           char* command, int commandSize) {
    switch (itemSymbol) {
        case ENT_CLUE_4:
        case ENT_CLUE_2:
        case ENT_CLUE_7:
            copyString(command, "inspect", commandSize);
            return true;
        case ENT_CAT:
            copyString(command, "use @", commandSize);
            return true;
        case ENT_PASSENGER:
            copyString(command, "use %", commandSize);
            return true;
        case ENT_CONTROL_PANEL:
            copyString(command, "use *", commandSize);
            return true;
        case ENT_CABINET_TRAIN_KEY:
            if (!objectives[OBJ_CABINET_UNLOCKED]) return false;   // needs the code first
            copyString(command, "collect ^", commandSize);
            return true;
        default: {
            copyString(command, "collect ", commandSize);
            char symbolText[2] = { itemSymbol, '\0' };
            appendString(command, symbolText, commandSize);
            return true;
        }
    }
}
