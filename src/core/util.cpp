#include "util.h"
#include <iostream>

using namespace std;

// Primitive helper utilities, clamping, and screen control

// ===========================================================================
//  OUR CODE STARTS HERE

static bool isSpaceChar(char character) {
    return character == ' ' || character == '\t' || character == '\r' || character == '\n';
}

int clampInt(int val, int minVal, int maxVal) {
    if (val < minVal) return minVal;
    if (val > maxVal) return maxVal;
    return val;
}

int stringLength(const char* str) {
    if (str == nullptr) return 0;
    int length = 0;
    while (str[length] != '\0') length++;
    return length;
}

// Removes leading and trailing whitespace in place.
void trimWhitespace(char* str) {
    if (str == nullptr) return;
    int firstKept = 0;
    while (isSpaceChar(str[firstKept])) firstKept++;
    int afterLastKept = stringLength(str);
    while (afterLastKept > firstKept && isSpaceChar(str[afterLastKept - 1])) afterLastKept--;
    int writeIndex = 0;
    for (int readIndex = firstKept; readIndex < afterLastKept; readIndex++) {
        str[writeIndex] = str[readIndex];
        writeIndex++;
    }
    str[writeIndex] = '\0';
}

bool stringEquals(const char* a, const char* b) {
    if (a == nullptr || b == nullptr) return false;
    int i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) return false;
        i++;
    }
    return a[i] == b[i];
}

// Copies src into dest, never writing past destSize characters.
void copyString(char* dest, const char* src, int destSize) {
    if (dest == nullptr || destSize <= 0) return;
    int charIndex = 0;
    if (src != nullptr) {
        while (src[charIndex] != '\0' && charIndex < destSize - 1) {
            dest[charIndex] = src[charIndex];
            charIndex++;
        }
    }
    dest[charIndex] = '\0';
}

// Adds src to the end of dest, never writing past destSize characters.
void appendString(char* dest, const char* src, int destSize) {
    if (dest == nullptr || src == nullptr || destSize <= 0) return;
    int writeIndex = stringLength(dest);
    int readIndex = 0;
    while (src[readIndex] != '\0' && writeIndex < destSize - 1) {
        dest[writeIndex] = src[readIndex];
        writeIndex++;
        readIndex++;
    }
    dest[writeIndex] = '\0';
}

// Adds a whole number, written in decimal, to the end of dest.
// The digits are written from the END of numberText backwards
// (the last digit first), so they never need to be reversed.
void appendInt(char* dest, int value, int destSize) {
    char numberText[13];          // up to 10 digits, a minus sign and '\0'
    int pos = 12;
    numberText[pos] = '\0';
    bool isNegative = value < 0;
    if (isNegative) value = -value;
    do {                          // do-while, so the value 0 still writes "0"
        pos--;
        numberText[pos] = (char)('0' + value % 10);
        value = value / 10;
    } while (value > 0);
    if (isNegative) {
        pos--;
        numberText[pos] = '-';
    }
    appendString(dest, &numberText[pos], destSize);   // text starts at pos
}

void toLowerCase(char* str) {
    if (str == nullptr) return;
    for (int charIndex = 0; str[charIndex] != '\0'; charIndex++) {
        if (str[charIndex] >= 'A' && str[charIndex] <= 'Z') {
            str[charIndex] = (char)(str[charIndex] - 'A' + 'a');
        }
    }
}

// Converts text such as "42" or "-7" to a number. Rejects anything else.
bool parseInt(const char* text, int& outValue) {
    if (text == nullptr || text[0] == '\0') return false;
    int charIndex = 0;
    bool isNegative = false;
    if (text[0] == '-' || text[0] == '+') {
        isNegative = (text[0] == '-');
        charIndex = 1;
    }
    if (text[charIndex] == '\0') return false;
    int parsedValue = 0;
    int digitCount = 0;
    while (text[charIndex] != '\0') {
        if (text[charIndex] < '0' || text[charIndex] > '9') return false;
        if (digitCount >= 9) return false; // would overflow an int
        parsedValue = parsedValue * 10 + (text[charIndex] - '0');
        digitCount++;
        charIndex++;
    }
    if (isNegative) outValue = -parsedValue;
    else outValue = parsedValue;
    return true;
}

bool isValidRoom(int floor, int room) {
    return floor >= 1 && floor <= NUM_FLOORS && room >= 1 && room <= ROOMS_PER_FLOOR;
}

// Accepts "F2-R1", "f2-r1", "F2R1", "2-1" or "2 1".
bool parseRoomLabel(const char* text, int& outFloor, int& outRoom) {
    if (text == nullptr) return false;
    int digitsRead[2] = { 0, 0 };
    int digitCount = 0;
    for (int charIndex = 0; text[charIndex] != '\0'; charIndex++) {
        char character = text[charIndex];
        if (character >= '0' && character <= '9') {
            if (digitCount >= 2) return false;
            digitsRead[digitCount] = character - '0';
            digitCount++;
        } else if (character == 'F' || character == 'f') {
            if (digitCount != 0) return false;      // F comes before the floor digit
        } else if (character == 'R' || character == 'r') {
            if (digitCount != 1) return false;      // R comes before the room digit
        } else if (character != '-' && character != ' ' && character != '\t') {
            return false;
        }
    }
    if (digitCount != 2 || !isValidRoom(digitsRead[0], digitsRead[1])) return false;
    outFloor = digitsRead[0];
    outRoom = digitsRead[1];
    return true;
}

// Reads one line. Returns false only when there is nothing left to read.
// Over-long lines are cut to fit and the rest of that line is thrown away.
bool readLine(istream& in, char* buffer, int bufferSize) {
    if (buffer == nullptr || bufferSize <= 1) return false;
    buffer[0] = '\0';
    in.getline(buffer, bufferSize);
    if (in.fail()) {
        if (in.eof()) return false;
        in.clear();
        char discardedChar;
        while (in.get(discardedChar) && discardedChar != '\n') {
            // discard the part of the line that did not fit
        }
    }
    int lineLength = stringLength(buffer);
    if (lineLength > 0 && buffer[lineLength - 1] == '\r') {
        buffer[lineLength - 1] = '\0'; // Windows line ending
    }
    return true;
}

void printHeader(const char* title) {
    cout << "\n==============================================================\n";
    cout << " ";
    if (title != nullptr) cout << title;
    cout << "\n";
    cout << "==============================================================\n";
}

void clearScreen() {
    cout << "\033[2J\033[H";
}
