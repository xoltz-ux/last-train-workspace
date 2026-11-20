#include "util.h"

// Primitive helper utilities, clamping, and screen control

#include <iostream>


static bool isSpaceChar(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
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
    int start = 0;
    while (isSpaceChar(str[start])) start++;
    int end = stringLength(str);
    while (end > start && isSpaceChar(str[end - 1])) end--;
    int writePos = 0;
    for (int readPos = start; readPos < end; readPos++) {
        str[writePos] = str[readPos];
        writePos++;
    }
    str[writePos] = '\0';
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
    int i = 0;
    if (src != nullptr) {
        while (src[i] != '\0' && i < destSize - 1) {
            dest[i] = src[i];
            i++;
        }
    }
    dest[i] = '\0';
}

// Adds src to the end of dest, never writing past destSize characters.
void appendString(char* dest, const char* src, int destSize) {
    if (dest == nullptr || src == nullptr || destSize <= 0) return;
    int pos = stringLength(dest);
    int i = 0;
    while (src[i] != '\0' && pos < destSize - 1) {
        dest[pos] = src[i];
        pos++;
        i++;
    }
    dest[pos] = '\0';
}

// Adds a whole number, written in decimal, to the end of dest.
void appendInt(char* dest, int value, int destSize) {
    char digits[12];
    int count = 0;
    bool negative = value < 0;
    int remaining = negative ? -value : value;
    if (remaining == 0) {
        digits[count] = '0';
        count++;
    }
    while (remaining > 0 && count < 11) {
        digits[count] = static_cast<char>('0' + remaining % 10);
        count++;
        remaining /= 10;
    }
    char text[13];
    int pos = 0;
    if (negative) {
        text[pos] = '-';
        pos++;
    }
    for (int i = count - 1; i >= 0; i--) {
        text[pos] = digits[i];
        pos++;
    }
    text[pos] = '\0';
    appendString(dest, text, destSize);
}

void toLowerCase(char* str) {
    if (str == nullptr) return;
    for (int i = 0; str[i] != '\0'; i++) {
        if (str[i] >= 'A' && str[i] <= 'Z') {
            str[i] = static_cast<char>(str[i] - 'A' + 'a');
        }
    }
}

// Converts text such as "42" or "-7" to a number. Rejects anything else.
bool parseInt(const char* text, int& outValue) {
    if (text == nullptr || text[0] == '\0') return false;
    int i = 0;
    bool negative = false;
    if (text[0] == '-' || text[0] == '+') {
        negative = (text[0] == '-');
        i = 1;
    }
    if (text[i] == '\0') return false;
    int value = 0;
    int digitCount = 0;
    while (text[i] != '\0') {
        if (text[i] < '0' || text[i] > '9') return false;
        if (digitCount >= 9) return false; // would overflow an int
        value = value * 10 + (text[i] - '0');
        digitCount++;
        i++;
    }
    outValue = negative ? -value : value;
    return true;
}

bool isValidRoom(int floor, int room) {
    return floor >= 1 && floor <= NUM_FLOORS && room >= 1 && room <= ROOMS_PER_FLOOR;
}

// Accepts "F2-R1", "f2-r1", "F2R1", "2-1" or "2 1".
bool parseRoomLabel(const char* text, int& outFloor, int& outRoom) {
    if (text == nullptr) return false;
    int numbers[2] = { 0, 0 };
    int found = 0;
    for (int i = 0; text[i] != '\0'; i++) {
        char c = text[i];
        if (c >= '0' && c <= '9') {
            if (found >= 2) return false;
            numbers[found] = c - '0';
            found++;
        } else if (c != 'F' && c != 'f' && c != 'R' && c != 'r' &&
                   c != '-' && c != ' ' && c != '\t') {
            return false;
        }
    }
    if (found != 2 || !isValidRoom(numbers[0], numbers[1])) return false;
    outFloor = numbers[0];
    outRoom = numbers[1];
    return true;
}

// Reads one line. Returns false only when there is nothing left to read.
// Over-long lines are cut to fit and the rest of that line is thrown away.
bool readLine(std::istream& in, char* buffer, int bufferSize) {
    if (buffer == nullptr || bufferSize <= 1) return false;
    buffer[0] = '\0';
    in.getline(buffer, bufferSize);
    if (in.fail()) {
        if (in.eof()) return false;
        in.clear();
        char extra;
        while (in.get(extra) && extra != '\n') {
            // discard the part of the line that did not fit
        }
    }
    int length = stringLength(buffer);
    if (length > 0 && buffer[length - 1] == '\r') {
        buffer[length - 1] = '\0'; // Windows line ending
    }
    return true;
}

void printHeader(const char* title) {
    std::cout << "\n==============================================================\n";
    std::cout << " " << (title != nullptr ? title : "") << "\n";
    std::cout << "==============================================================\n";
}

void clearScreen() {
    std::cout << "\033[2J\033[H";
}
