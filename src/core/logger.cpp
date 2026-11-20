#include "logger.h"
#include "level.h"
#include "util.h"
#include <fstream>
#include <iostream>

// File persistence for savegame.txt and game_summary.txt using primitive variables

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

    std::ofstream file(filename);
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
    for (int i = 0; i < NUM_OBJECTIVES; i++) file << ' ' << (objectives[i] ? 1 : 0);
    file << '\n';

    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            int count = clampInt(entityCounts[f][r], 0, MAX_ENTITIES_PER_ROOM);
            file << "ROOM " << (f + 1) << ' ' << (r + 1) << ' ' << count;
            for (int e = 0; e < count; e++) file << ' ' << roomEntities[f][r][e];
            file << '\n';
        }
    }
    return file.good();
}

// Reads the next word and checks that it is the expected record name.
static bool expectWord(std::ifstream& file, const char* expected) {
    char word[MAX_NAME_LEN];
    file.width(MAX_NAME_LEN);
    file >> word;
    return !file.fail() && stringEquals(word, expected);
}

static bool readIntInRange(std::ifstream& file, int minValue, int maxValue, int& outValue) {
    int value = 0;
    file >> value;
    if (file.fail() || value < minValue || value > maxValue) return false;
    outValue = value;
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
    std::ifstream file(filename);
    if (!file.is_open()) return false;

    int version = 0;
    int newFloor = 0, newRoom = 0, newEnergy = 0, newTime = 0, newScore = 0, newTrips = 0;
    int newInventoryCount = 0;
    char newInventory[MAX_INVENTORY_CAPACITY];
    bool newObjectives[NUM_OBJECTIVES];
    char newEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM];
    int newCounts[NUM_FLOORS][ROOMS_PER_FLOOR];

    if (!expectWord(file, saveFile_header)) return false;
    if (!readIntInRange(file, saveFile_version, saveFile_version, version)) return false;

    if (!expectWord(file, "PLAYER")) return false;
    if (!readIntInRange(file, 1, NUM_FLOORS, newFloor)) return false;
    if (!readIntInRange(file, 1, ROOMS_PER_FLOOR, newRoom)) return false;

    if (!expectWord(file, "ENERGY") || !readIntInRange(file, 0, MAX_ENERGY, newEnergy)) return false;
    if (!expectWord(file, "TIME") || !readIntInRange(file, 0, MAX_TIME, newTime)) return false;
    if (!expectWord(file, "SCORE") || !readIntInRange(file, 0, score_max, newScore)) return false;
    if (!expectWord(file, "EMERGENCY_TRIPS") ||
        !readIntInRange(file, 0, emergencyCard_trips, newTrips)) return false;

    if (!expectWord(file, "INVENTORY")) return false;
    if (!readIntInRange(file, 0, MAX_INVENTORY_CAPACITY, newInventoryCount)) return false;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) newInventory[i] = ENT_NONE;
    for (int i = 0; i < newInventoryCount; i++) {
        char symbol = ENT_NONE;
        file >> symbol;
        if (file.fail() || !isEntitySymbol(symbol)) return false;
        newInventory[i] = symbol;
    }

    if (!expectWord(file, "OBJECTIVES")) return false;
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        int flag = 0;
        if (!readIntInRange(file, 0, 1, flag)) return false;
        newObjectives[i] = (flag == 1);
    }

    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            int fileFloor = 0, fileRoom = 0, count = 0;
            if (!expectWord(file, "ROOM")) return false;
            if (!readIntInRange(file, f + 1, f + 1, fileFloor)) return false;
            if (!readIntInRange(file, r + 1, r + 1, fileRoom)) return false;
            if (!readIntInRange(file, 0, MAX_ENTITIES_PER_ROOM, count)) return false;
            newCounts[f][r] = count;
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) newEntities[f][r][e] = ENT_NONE;
            for (int e = 0; e < count; e++) {
                char symbol = ENT_NONE;
                file >> symbol;
                if (file.fail() || !isEntitySymbol(symbol)) return false;
                newEntities[f][r][e] = symbol;
            }
        }
    }

    // The file is valid: commit it to the real game state.
    playerFloor = newFloor;
    playerRoom = newRoom;
    energy = newEnergy;
    time = newTime;
    score = newScore;
    emergencyTripsLeft = newTrips;
    inventoryCount = newInventoryCount;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) inventory[i] = newInventory[i];
    for (int i = 0; i < NUM_OBJECTIVES; i++) objectives[i] = newObjectives[i];
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            entityCounts[f][r] = newCounts[f][r];
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) {
                roomEntities[f][r][e] = newEntities[f][r][e];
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
    std::ofstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Error: could not write " << filename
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
    int completed = 0;
    int total = 0;
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        if (i == OBJ_MISSION_FAILED) continue;
        total++;
        if (objectives[i]) completed++;
        file << (objectives[i] ? "[X] " : "[ ] ") << getObjectiveName(i);
        if (getObjectivePoints(i) > 0) file << " (+" << getObjectivePoints(i) << ")";
        file << "\n";
    }
    file << "Objectives completed: " << completed << " / " << total << "\n";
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
        int newCapacity = (capacity == 0) ? 16 : capacity * 2;
        char** bigger = new char*[newCapacity];
        for (int i = 0; i < count; i++) bigger[i] = entries[i];
        for (int i = count; i < newCapacity; i++) bigger[i] = nullptr;
        delete[] entries;
        entries = bigger;
        capacity = newCapacity;
    }

    int length = stringLength(text);
    entries[count] = new char[length + 1];
    copyString(entries[count], text, length + 1);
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
    std::ofstream file(filename, std::ios::app);
    if (!file.is_open()) return false;

    file << "\nSESSION AUDIT (commands entered this session: " << count << ")\n";
    file << "-----------------------------------------------\n";
    file << "No. | Command | Result | Room | Energy Time Score\n";
    for (int i = 0; i < count; i++) {
        if (entries != nullptr && entries[i] != nullptr) file << entries[i] << "\n";
    }
    return file.good();
}