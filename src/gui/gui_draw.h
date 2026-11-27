#ifndef GUI_DRAW_H
#define GUI_DRAW_H

#include <SFML/Graphics.hpp>
#include "state.h"

// Drawing of every screen of the graphical version.

// ----- positions shared with the input and animation code -----

// Where the index-th item of a room is drawn (centre of its icon, in pixels).
void getRoomItemPosition(int floor, int room, int itemIndex, float& x, float& y);

// Which item of the given room is under the mouse (-1 if none).
int findItemAt(float mouseX, float mouseY, int floor, int room,
               const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
               const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]);

// Which room is under the mouse (false if the mouse is outside the building).
bool findRoomAt(float mouseX, float mouseY, int& floor, int& room);

// Which floor of the Lift 2 shaft is under the mouse (false if not over the shaft).
bool findLiftTwoFloorAt(float mouseX, float mouseY, int& floor);

// Inventory slots in the panel.
void getInventorySlotPosition(int slot, float& x, float& y);   // centre of the slot
int findInventorySlotAt(float mouseX, float mouseY);           // -1 if none

// Icon number (icon_ constants) for a map symbol.
int iconForEntity(char symbol);

// ----- small drawing helpers -----
void drawText(sf::RenderWindow& window, int fontId, const char* text, unsigned int size,
              float x, float y, sf::Color color, float outline);
float textWidth(int fontId, const char* text, unsigned int size);
void drawRect(sf::RenderWindow& window, float x, float y, float w, float h,
              sf::Color fill, sf::Color outlineColor, float outline);
void drawIcon(sf::RenderWindow& window, int iconId, float centerX, float centerY, float scale,
              sf::Color tint);

// ----- screens and layers -----
void drawTitleScreen(sf::RenderWindow& window, int hoveredOption, const char* message);

// Sky, rooms, doors, stairs, lifts and items. highlightRoom is true while
// choosing a starting room (hoverFloor / hoverRoom are then outlined).
void drawBuilding(sf::RenderWindow& window, int playerFloor, int playerRoom, int time,
                  const bool objectives[NUM_OBJECTIVES],
                  const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                  const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                  const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                  bool choosingStart, int hoverFloor, int hoverRoom, int hoverItem);

// Player, rescued passenger, pop-ups and flying icons.
void drawCharacters(sf::RenderWindow& window, bool choosingStart);
void drawEffects(sf::RenderWindow& window);

// Information panel: meters, inventory, objectives, message log, command box.
void drawPanel(sf::RenderWindow& window, int playerFloor, int playerRoom,
               int energy, int time, int score,
               const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
               const bool objectives[NUM_OBJECTIVES], int emergencyTripsLeft,
               bool commandOpen, const char* commandText, int hoverSlot, bool choosingStart);

void drawTooltip(sf::RenderWindow& window, const char* text, float x, float y);
void drawMenuBox(sf::RenderWindow& window, const char* title, const char* const* options,
                 int optionCount, int hoveredOption, const char* footer);
void drawHelpScreen(sf::RenderWindow& window);
void drawEndScreen(sf::RenderWindow& window, bool won, int score, int energy, int time,
                   const bool objectives[NUM_OBJECTIVES], float endClock, bool summaryWritten);

// Positions of the menu options drawn by drawMenuBox / drawTitleScreen
int findMenuOptionAt(float mouseX, float mouseY, int optionCount, bool titleScreen);

#endif // GUI_DRAW_H
