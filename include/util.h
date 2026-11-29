#ifndef UTIL_H
#define UTIL_H

#include "config.h"   // added by us
#include <istream>    // added by us

// Helper utilities for clamping, string comparisons, and screen control
int clampInt(int val, int minVal, int maxVal);
void trimWhitespace(char* str);
bool stringEquals(const char* a, const char* b);
void printHeader(const char* title);
void clearScreen();

// ===========================================================================
//  ADDED BY US: everything below this line is not in the skeleton.
//  The declarations above it are the skeleton's originals.
// ===========================================================================
// Extra C-string helpers (hand-written, no <cstring> / std::string)
int stringLength(const char* str);
void copyString(char* dest, const char* src, int destSize);
void appendString(char* dest, const char* src, int destSize);
void appendInt(char* dest, int value, int destSize);
void toLowerCase(char* str);
bool parseInt(const char* text, int& outValue);

// Room helpers: rooms are numbered floor 1..5, room 1..4
bool isValidRoom(int floor, int room);
bool parseRoomLabel(const char* text, int& outFloor, int& outRoom);

// Reads one line (from a file or the keyboard) safely into a fixed buffer
bool readLine(std::istream& in, char* buffer, int bufferSize);

#endif // UTIL_H
