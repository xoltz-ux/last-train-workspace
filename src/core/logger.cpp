#include "logger.h"
#include "level.h"
#include "util.h"
#include <fstream>
#include <iostream>

using namespace std;

// File persistence for savegame.txt and game_summary.txt using primitive variables

// ===========================================================================
//  OUR CODE STARTS HERE

static const char* const saveFile_header = "LAST_TRAIN_SAVE";
static const int saveFile_version = 1;

// ---------------------------------------------------------------------------
// savegame.txt
// ---------------------------------------------------------------------------
// Format (one record per line, always in this order):
//   LAST_TRAIN_SAVE 1
//   PLAYER <floor> <room>
//   ENERGY <n>
//   TIME <n>
//   SCORE <n>
//   EMERGENCY_TRIPS <n>
//   INVENTORY <count> <symbol> <symbol> ...
//   OBJECTIVES <16 values, each 0 or 1>
//   ROOM <floor> <room> <count> <symbol> ...      (20 lines)

bool saveGameStateToFile(const char* filename,
                         int playerFloor, int playerRoom,
                         int energy, int time, int score,
                         const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                         const bool objectives[NUM_OBJECTIVES], int emergencyTripsLeft,
                         const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                         const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    if (filename == nullptr) return false;
    if (!isValidRoom(playerFloor, playerRoom)) return false;
    if (inventoryCount < 0 || inventoryCount > MAX_INVENTORY_CAPACITY) return false;

    ofstream file(filename);
    if (!file.is_open()) return false;

    file << saveFile_header << ' ' << saveFile_version << '\n';
    file << "PLAYER " << playerFloor << ' ' << playerRoom << '\n';
    file << "ENERGY " << energy << '\n';
    file << "TIME " << time << '\n';
    file << "SCORE " << score << '\n';
    file << "EMERGENCY_TRIPS " << emergencyTripsLeft << '\n';

    file << "INVENTORY " << inventoryCount;
    for (int i = 0; i < inventoryCount; i++) file << ' ' << inventory[i];
    file << '\n';

    file << "OBJECTIVES";
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        if (objectives[i]) file << " 1";
        else file << " 0";
    }
    file << '\n';

    for (int floorIdx = 0; floorIdx < NUM_FLOORS; floorIdx++) {
        for (int roomIdx = 0; roomIdx < ROOMS_PER_FLOOR; roomIdx++) {
            int itemCount = clampInt(entityCounts[floorIdx][roomIdx], 0, MAX_ENTITIES_PER_ROOM);
            file << "ROOM " << (floorIdx + 1) << ' ' << (roomIdx + 1) << ' ' << itemCount;
            for (int itemIdx = 0; itemIdx < itemCount; itemIdx++) file << ' ' << roomEntities[floorIdx][roomIdx][itemIdx];
            file << '\n';
        }
    }
    return file.good();
}

// Reads the next word and checks that it is the expected record name.
static bool expectWord(ifstream& file, const char* expected) {
    char foundWord[MAX_NAME_LEN];
    file.width(MAX_NAME_LEN);
    file >> foundWord;
    return !file.fail() && stringEquals(foundWord, expected);
}

static bool readIntInRange(ifstream& file, int minValue, int maxValue, int& outValue) {
    int readValue = 0;
    file >> readValue;
    if (file.fail() || readValue < minValue || readValue > maxValue) return false;
    outValue = readValue;
    return true;
}

// Everything is read into temporary variables first. The real game state is
// only overwritten after the whole file has been checked, so a damaged save
// can never leave the game half-loaded.
bool loadGameStateFromFile(const char* filename,
                           int& playerFloor, int& playerRoom,
                           int& energy, int& time, int& score,
                           char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                           bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                           char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                           int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    if (filename == nullptr) return false;
    ifstream file(filename);
    if (!file.is_open()) return false;

    int fileVersion = 0;
    int newFloor = 0, newRoom = 0, newEnergy = 0, newTime = 0, newScore = 0, newTripsLeft = 0;
    int newInventoryCount = 0;
    char newInventory[MAX_INVENTORY_CAPACITY];
    bool newObjectives[NUM_OBJECTIVES];
    char newEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM];
    int newCounts[NUM_FLOORS][ROOMS_PER_FLOOR];

    if (!expectWord(file, saveFile_header)) return false;
    if (!readIntInRange(file, saveFile_version, saveFile_version, fileVersion)) return false;

    if (!expectWord(file, "PLAYER")) return false;
    if (!readIntInRange(file, 1, NUM_FLOORS, newFloor)) return false;
    if (!readIntInRange(file, 1, ROOMS_PER_FLOOR, newRoom)) return false;

    if (!expectWord(file, "ENERGY") || !readIntInRange(file, 0, MAX_ENERGY, newEnergy)) return false;
    if (!expectWord(file, "TIME") || !readIntInRange(file, 0, MAX_TIME, newTime)) return false;
    if (!expectWord(file, "SCORE") || !readIntInRange(file, 0, score_max, newScore)) return false;
    if (!expectWord(file, "EMERGENCY_TRIPS") ||
        !readIntInRange(file, 0, emergencyCard_trips, newTripsLeft)) return false;

    if (!expectWord(file, "INVENTORY")) return false;
    if (!readIntInRange(file, 0, MAX_INVENTORY_CAPACITY, newInventoryCount)) return false;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) newInventory[i] = ENT_NONE;
    for (int i = 0; i < newInventoryCount; i++) {
        char itemSymbol = ENT_NONE;
        file >> itemSymbol;
        if (file.fail() || !isEntitySymbol(itemSymbol)) return false;
        newInventory[i] = itemSymbol;
    }

    if (!expectWord(file, "OBJECTIVES")) return false;
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        int objectiveFlag = 0;
        if (!readIntInRange(file, 0, 1, objectiveFlag)) return false;
        newObjectives[i] = (objectiveFlag == 1);
    }

    for (int floorIdx = 0; floorIdx < NUM_FLOORS; floorIdx++) {
        for (int roomIdx = 0; roomIdx < ROOMS_PER_FLOOR; roomIdx++) {
            int savedFloor = 0, savedRoom = 0, itemCount = 0;
            if (!expectWord(file, "ROOM")) return false;
            if (!readIntInRange(file, floorIdx + 1, floorIdx + 1, savedFloor)) return false;
            if (!readIntInRange(file, roomIdx + 1, roomIdx + 1, savedRoom)) return false;
            if (!readIntInRange(file, 0, MAX_ENTITIES_PER_ROOM, itemCount)) return false;
            newCounts[floorIdx][roomIdx] = itemCount;
            for (int itemIdx = 0; itemIdx < MAX_ENTITIES_PER_ROOM; itemIdx++) newEntities[floorIdx][roomIdx][itemIdx] = ENT_NONE;
            for (int itemIdx = 0; itemIdx < itemCount; itemIdx++) {
                char itemSymbol = ENT_NONE;
                file >> itemSymbol;
                if (file.fail() || !isEntitySymbol(itemSymbol)) return false;
                newEntities[floorIdx][roomIdx][itemIdx] = itemSymbol;
            }
        }
    }

    // The file is valid: commit it to the real game state.
    playerFloor = newFloor;
    playerRoom = newRoom;
    energy = newEnergy;
    time = newTime;
    score = newScore;
    emergencyTripsLeft = newTripsLeft;
    inventoryCount = newInventoryCount;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) inventory[i] = newInventory[i];
    for (int i = 0; i < NUM_OBJECTIVES; i++) objectives[i] = newObjectives[i];
    for (int floorIdx = 0; floorIdx < NUM_FLOORS; floorIdx++) {
        for (int roomIdx = 0; roomIdx < ROOMS_PER_FLOOR; roomIdx++) {
            entityCounts[floorIdx][roomIdx] = newCounts[floorIdx][roomIdx];
            for (int itemIdx = 0; itemIdx < MAX_ENTITIES_PER_ROOM; itemIdx++) {
                roomEntities[floorIdx][roomIdx][itemIdx] = newEntities[floorIdx][roomIdx][itemIdx];
            }
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// game_summary.txt
// ---------------------------------------------------------------------------

void writeGameSummaryReport(const char* filename,
                            int score, int remainingEnergy, int remainingTime,
                            const bool objectives[NUM_OBJECTIVES], bool victory) {
    if (filename == nullptr) return;
    ofstream file(filename);
    if (!file.is_open()) {
        cerr << "Error: could not write " << filename
                  << " (does the out/ folder exist?).\n";
        return;
    }

    file << "THE LAST TRAIN - FINAL SESSION REPORT\n";
    file << "=====================================\n";
    if (victory) {
        file << "Result: VICTORY\n";
    } else if (remainingEnergy <= 0 && remainingTime <= 0) {
        file << "Result: DEFEAT (Energy and Time ran out)\n";
    } else if (remainingEnergy <= 0) {
        file << "Result: DEFEAT (Energy ran out)\n";
    } else {
        file << "Result: DEFEAT (Time ran out)\n";
    }
    file << "Final Score: " << score << " / " << score_max << "\n";
    file << "Remaining Energy: " << remainingEnergy << " / " << MAX_ENERGY << "\n";
    file << "Remaining Time: " << remainingTime << " / " << MAX_TIME << "\n";

    file << "\nOBJECTIVE CHECKLIST\n";
    file << "-------------------\n";
    int objectivesDone = 0;
    int objectivesListed = 0;
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        if (i == OBJ_MISSION_FAILED) continue;
        objectivesListed++;
        if (objectives[i]) objectivesDone++;
        if (objectives[i]) file << "[X] ";
        else file << "[ ] ";
        file << getObjectiveName(i);
        if (getObjectivePoints(i) > 0) file << " (+" << getObjectivePoints(i) << ")";
        file << "\n";
    }
    file << "Objectives completed: " << objectivesDone << " / " << objectivesListed << "\n";
}

// ---------------------------------------------------------------------------
// Session audit (dynamic memory)
// ---------------------------------------------------------------------------

// Stores a copy of text at the end of the list. The pointer array doubles in
// size whenever it is full: a bigger array is allocated, the old pointers are
// copied across, and the old array is released.
bool appendAuditEntry(char**& entries, int& count, int& capacity, const char* text) {
    if (text == nullptr || count < 0 || capacity < 0) return false;

    if (count >= capacity) {
        int newCapacity = capacity * 2;   // double the space each time it fills up
        if (capacity == 0) newCapacity = 16;
        char** largerArray = new char*[newCapacity];
        for (int i = 0; i < count; i++) largerArray[i] = entries[i];
        for (int i = count; i < newCapacity; i++) largerArray[i] = nullptr;
        delete[] entries;
        entries = largerArray;
        capacity = newCapacity;
    }

    int textLength = stringLength(text);
    entries[count] = new char[textLength + 1];
    copyString(entries[count], text, textLength + 1);
    count++;
    return true;
}

// Releases every line, then the pointer array itself.
void freeAuditLog(char**& entries, int& count, int& capacity) {
    if (entries != nullptr) {
        for (int i = 0; i < count; i++) {
            delete[] entries[i];
            entries[i] = nullptr;
        }
        delete[] entries;
    }
    entries = nullptr;
    count = 0;
    capacity = 0;
}

// Adds the audit lines to the end of the summary report.
bool appendSessionAudit(const char* filename, const char* const* entries, int count) {
    if (filename == nullptr) return false;
    ofstream file(filename, ios::app);
    if (!file.is_open()) return false;

    file << "\nSESSION AUDIT (commands entered this session: " << count << ")\n";
    file << "-----------------------------------------------\n";
    file << "No. | Command | Result | Room | Energy Time Score\n";
    for (int i = 0; i < count; i++) {
        if (entries != nullptr && entries[i] != nullptr) file << entries[i] << "\n";
    }
    return file.good();
}

// True when the save file holds a game that has already ended. It is read
// into local variables only, so the game in progress is never changed.
bool isSavedGameFinished(const char* filename) {
    int savedFloor = 0, savedRoom = 0, savedEnergy = 0, savedTime = 0, savedScore = 0;
    int savedCount = 0, savedTrips = 0;
    char savedInventory[MAX_INVENTORY_CAPACITY];
    bool savedObjectives[NUM_OBJECTIVES];
    char savedEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM];
    int savedCounts[NUM_FLOORS][ROOMS_PER_FLOOR];
    if (!loadGameStateFromFile(filename, savedFloor, savedRoom, savedEnergy, savedTime, savedScore,
                               savedInventory, savedCount, savedObjectives, savedTrips,
                               savedEntities, savedCounts)) {
        return false;
    }
    return savedEnergy <= 0 || savedTime <= 0 ||
           savedObjectives[OBJ_MISSION_WON] || savedObjectives[OBJ_MISSION_FAILED];
}
