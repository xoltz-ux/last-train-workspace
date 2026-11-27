#ifndef GUI_ANIM_H
#define GUI_ANIM_H

// Animations of the graphical version.
// The game rules change the state instantly; these functions only move the
// *picture* of the player (and doors, lifts, pop-ups) smoothly to catch up.
// All animation state lives in parallel arrays inside gui_anim.cpp.

// Pop-up text colours
const int popup_white  = 0;
const int popup_green  = 1;
const int popup_yellow = 2;
const int popup_red    = 3;
const int popup_blue   = 4;

// Rows of the player sprite sheet
const int anim_idle  = 0;
const int anim_walk  = 1;
const int anim_hurt  = 2;
const int anim_death = 3;
const int anim_climb = 4;   // stairs (seen from behind)
const int anim_jump  = 5;   // window hop

// Puts the player in the middle of a room with nothing moving.
void resetAnimations(int playerFloor, int playerRoom);

// Builds the path (walk, door, window hop, stairs or lift ride) between two
// rooms. connType is the connection type returned by isDirectlyConnected.
void startMoveAnimation(int fromFloor, int fromRoom, int toFloor, int toRoom, char connType);

// Advances every animation by dt seconds. Call once per frame.
void updateAnimations(float dt);

bool isMoveAnimating();
float getAnimClock();                 // seconds since the program started

// Player picture
float getPlayerDrawX();
float getPlayerDrawY();
bool isPlayerHidden();                // inside a closed lift
int getPlayerFacing();                // +1 right, -1 left
int getPlayerAnimRow();
int getPlayerAnimFrame();
void playHurtAnimation();
void playDeathAnimation();
float getShakeOffset();               // sideways shake after a rejected command

// Doors between rooms on one floor (0 = closed, 1 = fully open)
float getDoorOpenAmount(int floor, int leftRoom);

// Lift doors (lift 1 or 2) and the Lift 2 car
float getLiftDoorOpen(int lift, int floor);
float getLiftTwoCarY();
void setLiftTwoCarFloor(int floor);

// Rescued passenger walking behind the player
void enableFollower(bool enabled);
bool getFollowerPosition(float& x, float& y, int& facing, bool& walking, bool& hidden);

// Pop-up texts ("+25 Energy") that float up and fade
void addPopup(const char* text, float x, float y, int colorId);
int getPopupCount();
const char* getPopupText(int index);
float getPopupX(int index);
float getPopupY(int index);
float getPopupAlpha(int index);
int getPopupColor(int index);

// Item icons that fly from the room into the inventory
void addFlyingIcon(int iconId, float fromX, float fromY, float toX, float toY);
int getFlyingCount();
int getFlyingIcon(int index);
float getFlyingX(int index);
float getFlyingY(int index);

#endif // GUI_ANIM_H
