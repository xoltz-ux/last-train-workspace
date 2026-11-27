#ifndef GUI_LAYOUT_H
#define GUI_LAYOUT_H

#include "state.h"

// Screen layout of the graphical version (all values in pixels).
// The building is drawn on the left, the information panel on the right.

const int window_width  = 1280;
const int window_height = 720;

const int stairs_left   = 24;    // staircase column, left of room 1
const int stairs_width  = 72;
const int rooms_left    = 96;    // left edge of room 1
const int room_width    = 180;
const int liftTwo_left  = rooms_left + ROOMS_PER_FLOOR * room_width;   // Lift 2 shaft, right of room 4
const int liftTwo_width = 72;
const int building_right = liftTwo_left + liftTwo_width;

const int roof_top      = 56;    // top edge of the top floor
const int floor_height  = 128;
const int slab_height   = 10;    // thickness of each floor slab
const int wall_width    = 8;     // thickness of the walls between rooms

const int panel_left    = 908;   // information panel on the right
const int panel_width   = window_width - panel_left - 12;

// Rows of the panel (y of the centre of each meter)
const int panel_energyRowY = 88;
const int panel_timeRowY   = 114;

const int art_scale     = 2;     // furniture, lifts and items are drawn at 2x
const int player_scale  = 3;     // the passenger (soldier sprite) is drawn at 3x
const int knight_scale  = 2;     // the player (knight sprite) is drawn at 2x
const int door_height   = 100;   // height of doorways between rooms

// Left edge of a room (room 1..4).
inline int roomLeftX(int room) { return rooms_left + (room - 1) * room_width; }

// Middle of a room, where the player stands.
inline int roomCenterX(int room) { return roomLeftX(room) + room_width / 2; }

// Top edge of a floor (floor 1 is at the bottom of the building).
inline int floorTopY(int floor) { return roof_top + (NUM_FLOORS - floor) * floor_height; }

// Height at which feet stand on a floor (top of that floor's slab).
inline int floorWalkY(int floor) { return floorTopY(floor) + floor_height - slab_height; }

// The wall between room and room + 1 (x of its centre).
inline int partitionX(int room) { return roomLeftX(room + 1); }

// Lift 1 sits in the wall between rooms 2 and 3; Lift 2 in its own shaft.
inline int liftOneCenterX() { return partitionX(2); }
inline int liftTwoCenterX() { return liftTwo_left + liftTwo_width / 2; }

#endif // GUI_LAYOUT_H
