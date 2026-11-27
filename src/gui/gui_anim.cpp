#include "gui_anim.h"
#include "gui_layout.h"
#include "gui_assets.h"
#include "util.h"
#include <cmath>

using namespace std;

// ---------------------------------------------------------------------------
// Movement path: a short list of segments the player picture goes through.
// ---------------------------------------------------------------------------
const int seg_walk  = 0;   // walk in a straight line
const int seg_climb = 1;   // walk diagonally up or down the stairs
const int seg_hop   = 2;   // jump through a window (arc)
const int seg_wait  = 3;   // stand still (lift doors opening, etc.)
const int seg_ride  = 4;   // move inside a lift

const int act_none      = 0;
const int act_doorOpen  = 1;   // A = floor, B = room on the left of the door
const int act_liftOpen  = 2;   // A = lift (1 or 2), B = floor
const int act_liftClose = 3;   // A = lift, B = floor
const int act_sound     = 4;   // A = sound id

const int seg_max = 12;
static int seg_type[seg_max];
static float seg_x0[seg_max], seg_y0[seg_max], seg_x1[seg_max], seg_y1[seg_max];
static float seg_duration[seg_max];
static bool seg_hidden[seg_max];
static int seg_action[seg_max], seg_actionA[seg_max], seg_actionB[seg_max], seg_sound[seg_max];
static bool seg_movesCar[seg_max];               // Lift 2 car follows this segment
static float seg_carY0[seg_max], seg_carY1[seg_max];
static int segCount = 0;
static int segIndex = 0;
static float segTime = 0.f;
static bool segStarted = false;

const float walk_speed = 240.f;     // pixels per second

// Player picture
static float playerX = 0.f, playerY = 0.f;
static bool playerHidden = false;
static int playerFacing = 1;
static bool playerWalking = false;
static int playerSegType = -1;      // type of the segment being played (-1 = standing)
static float segProgress = 0.f;     // 0..1 through the current segment
static float animClock = 0.f;
static float walkClock = 0.f;
static float stepTimer = 0.f;
static int stepSoundToggle = 0;
static float hurtTimer = 0.f;
static bool playerDead = false;
static float deathClock = 0.f;
static float shakeTimer = 0.f;

// Doors and lifts
static float door_open[NUM_FLOORS][ROOMS_PER_FLOOR - 1];
static float door_closeTimer[NUM_FLOORS][ROOMS_PER_FLOOR - 1];
static float lift_doorOpen[3][NUM_FLOORS];       // index 1 = Lift 1, 2 = Lift 2
static float lift_doorTarget[3][NUM_FLOORS];
static float lift_closeTimer[3][NUM_FLOORS];
static float liftTwoCarY = 0.f;

// Rescued passenger follows the player along this trail of past positions
const int trail_size = 64;
const int trail_gap = 14;
static float trail_x[trail_size], trail_y[trail_size];
static bool trail_hidden[trail_size];
static int trailHead = 0;
static bool followerOn = false;
static bool followerWalking = false;

// Pop-ups
const int popup_max = 12;
static char popup_text[popup_max][48];
static float popup_x[popup_max], popup_y[popup_max], popup_age[popup_max];
static int popup_color[popup_max];
static int popupCount = 0;
const float popup_life = 1.6f;

// Flying icons
const int fly_max = 8;
static int fly_icon[fly_max];
static float fly_x0[fly_max], fly_y0[fly_max], fly_x1[fly_max], fly_y1[fly_max], fly_age[fly_max];
static int flyCount = 0;
const float fly_duration = 0.6f;

static float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

static void addSegment(int type, float x1, float y1, float duration, bool hidden) {
    if (segCount >= seg_max) return;
    float x0 = playerX;
    float y0 = playerY;
    if (segCount > 0) {                      // start where the last segment ends
        x0 = seg_x1[segCount - 1];
        y0 = seg_y1[segCount - 1];
    }
    seg_type[segCount] = type;
    seg_x0[segCount] = x0;
    seg_y0[segCount] = y0;
    seg_x1[segCount] = x1;
    seg_y1[segCount] = y1;
    if (duration <= 0.f) {                   // walking: time from the distance
        float distance = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
        duration = distance / walk_speed;
        if (type == seg_climb) duration = duration * 1.6f;
        if (duration < 0.05f) duration = 0.05f;
    }
    seg_duration[segCount] = duration;
    seg_hidden[segCount] = hidden;
    seg_action[segCount] = act_none;
    seg_actionA[segCount] = 0;
    seg_actionB[segCount] = 0;
    seg_sound[segCount] = -1;
    seg_movesCar[segCount] = false;
    seg_carY0[segCount] = 0.f;
    seg_carY1[segCount] = 0.f;
    segCount++;
}

// Gives the most recently added segment an action that runs when it starts.
static void setLastAction(int action, int a, int b, int sound) {
    if (segCount == 0) return;
    seg_action[segCount - 1] = action;
    seg_actionA[segCount - 1] = a;
    seg_actionB[segCount - 1] = b;
    seg_sound[segCount - 1] = sound;
}

static void setLastCarMove(float fromY, float toY) {
    if (segCount == 0) return;
    seg_movesCar[segCount - 1] = true;
    seg_carY0[segCount - 1] = fromY;
    seg_carY1[segCount - 1] = toY;
}

static void runSegmentAction(int index) {
    int a = seg_actionA[index];
    int b = seg_actionB[index];
    switch (seg_action[index]) {
        case act_doorOpen:
            if (a >= 1 && a <= NUM_FLOORS && b >= 1 && b < ROOMS_PER_FLOOR) {
                door_closeTimer[a - 1][b - 1] = 1.2f;
            }
            break;
        case act_liftOpen:
            if (a >= 1 && a <= 2 && b >= 1 && b <= NUM_FLOORS) {
                lift_doorTarget[a][b - 1] = 1.f;
                lift_closeTimer[a][b - 1] = 1.4f;
            }
            break;
        case act_liftClose:
            if (a >= 1 && a <= 2 && b >= 1 && b <= NUM_FLOORS) {
                lift_doorTarget[a][b - 1] = 0.f;
                lift_closeTimer[a][b - 1] = 0.f;
            }
            break;
        default:
            break;
    }
    if (seg_sound[index] >= 0) playSound(seg_sound[index]);
}

void resetAnimations(int playerFloor, int playerRoom) {
    segCount = 0;
    segIndex = 0;
    segTime = 0.f;
    segStarted = false;
    playerX = (float)roomCenterX(playerRoom);
    playerY = (float)floorWalkY(playerFloor);
    playerHidden = false;
    playerFacing = 1;
    playerWalking = false;
    hurtTimer = 0.f;
    playerDead = false;
    deathClock = 0.f;
    shakeTimer = 0.f;
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR - 1; r++) {
            door_open[f][r] = 0.f;
            door_closeTimer[f][r] = 0.f;
        }
        for (int lift = 0; lift < 3; lift++) {
            lift_doorOpen[lift][f] = 0.f;
            lift_doorTarget[lift][f] = 0.f;
            lift_closeTimer[lift][f] = 0.f;
        }
    }
    if (liftTwoCarY == 0.f) liftTwoCarY = (float)floorWalkY(2);
    popupCount = 0;
    flyCount = 0;
    followerOn = false;
    for (int i = 0; i < trail_size; i++) {
        trail_x[i] = playerX - 40.f;
        trail_y[i] = playerY;
        trail_hidden[i] = false;
    }
}

void startMoveAnimation(int fromFloor, int fromRoom, int toFloor, int toRoom, char connType) {
    segCount = 0;
    segIndex = 0;
    segTime = 0.f;
    segStarted = false;
    playerX = (float)roomCenterX(fromRoom);
    playerY = (float)floorWalkY(fromFloor);
    float startY = playerY;
    float endX = (float)roomCenterX(toRoom);
    float endY = (float)floorWalkY(toFloor);
    float direction = 1.f;
    if (endX < playerX) direction = -1.f;
    int leftRoom = fromRoom;
    if (toRoom < fromRoom) leftRoom = toRoom;
    float doorX = (float)partitionX(leftRoom);

    if (connType == CONN_DOOR || connType == CONN_LOCKED_DOOR) {
        int doorSound = snd_door;
        if (connType == CONN_LOCKED_DOOR) doorSound = snd_unlock;
        addSegment(seg_walk, doorX - direction * 24.f, startY, 0.f, false);
        setLastAction(act_doorOpen, fromFloor, leftRoom, doorSound);
        addSegment(seg_walk, endX, endY, 0.f, false);
    } else if (connType == CONN_WINDOW) {
        addSegment(seg_walk, doorX - direction * 30.f, startY, 0.f, false);
        addSegment(seg_hop, doorX + direction * 30.f, startY, 0.55f, false);
        setLastAction(act_none, 0, 0, snd_window);
        addSegment(seg_walk, endX, endY, 0.f, false);
    } else if (connType == conn_stairs) {
        float rightFoot = (float)(stairs_left + stairs_width - 12);
        float leftFoot = (float)(stairs_left + 14);
        if (toFloor > fromFloor) {          // bottom of the flight is on the right
            addSegment(seg_walk, rightFoot, startY, 0.f, false);
            addSegment(seg_climb, leftFoot, endY, 0.f, false);
        } else {
            addSegment(seg_walk, leftFoot, startY, 0.f, false);
            addSegment(seg_climb, rightFoot, endY, 0.f, false);
        }
        addSegment(seg_walk, endX, endY, 0.f, false);
    } else if (connType == conn_liftOne || connType == conn_liftTwo) {
        int lift = 1;
        float liftX = (float)liftOneCenterX();
        if (connType == conn_liftTwo) {
            lift = 2;
            liftX = (float)liftTwoCenterX();
        }
        int floorsTravelled = toFloor - fromFloor;
        if (floorsTravelled < 0) floorsTravelled = -floorsTravelled;
        addSegment(seg_walk, liftX, startY, 0.f, false);
        if (lift == 2 && fabsf(liftTwoCarY - startY) > 1.f) {
            // call the Lift 2 car to this floor first
            float callFloors = fabsf(liftTwoCarY - startY) / (float)floor_height;
            addSegment(seg_wait, liftX, startY, 0.45f * callFloors + 0.1f, false);
            setLastAction(act_none, 0, 0, snd_lift);
            setLastCarMove(liftTwoCarY, startY);
        }
        addSegment(seg_wait, liftX, startY, 0.35f, false);
        setLastAction(act_liftOpen, lift, fromFloor, snd_ding);
        addSegment(seg_wait, liftX, startY, 0.35f, true);
        setLastAction(act_liftClose, lift, fromFloor, snd_lift);
        addSegment(seg_ride, liftX, endY, 0.55f * (float)floorsTravelled, true);
        if (lift == 2) setLastCarMove(startY, endY);
        addSegment(seg_wait, liftX, endY, 0.35f, true);
        setLastAction(act_liftOpen, lift, toFloor, snd_ding);
        addSegment(seg_walk, endX, endY, 0.f, false);
    } else {
        playerX = endX;                      // unknown connection: jump there
        playerY = endY;
    }
}

static void pushTrail() {
    int last = (trailHead + trail_size - 1) % trail_size;
    float dx = playerX - trail_x[last];
    float dy = playerY - trail_y[last];
    if (dx * dx + dy * dy < 4.f) return;     // only record real movement
    trail_x[trailHead] = playerX;
    trail_y[trailHead] = playerY;
    trail_hidden[trailHead] = playerHidden;
    trailHead = (trailHead + 1) % trail_size;
}

void updateAnimations(float dt) {
    if (dt > 0.1f) dt = 0.1f;                // after a pause, do not jump ahead
    animClock += dt;

    // --- movement along the path ---
    playerWalking = false;
    playerSegType = -1;
    if (segIndex < segCount) {
        if (!segStarted) {
            runSegmentAction(segIndex);
            segStarted = true;
        }
        segTime += dt;
        float t = segTime / seg_duration[segIndex];
        if (t > 1.f) t = 1.f;
        int type = seg_type[segIndex];
        float x0 = seg_x0[segIndex];
        float x1 = seg_x1[segIndex];
        playerX = lerp(x0, x1, t);
        playerY = lerp(seg_y0[segIndex], seg_y1[segIndex], t);
        if (type == seg_hop) playerY -= sinf(t * 3.14159f) * 30.f;
        if (seg_movesCar[segIndex]) liftTwoCarY = lerp(seg_carY0[segIndex], seg_carY1[segIndex], t);
        if (x1 > x0 + 0.5f) playerFacing = 1;
        if (x1 < x0 - 0.5f) playerFacing = -1;
        playerHidden = seg_hidden[segIndex];
        playerWalking = (type == seg_walk || type == seg_climb);
        playerSegType = type;
        segProgress = t;
        if (t >= 1.f) {
            segIndex++;
            segTime = 0.f;
            segStarted = false;
            if (segIndex >= segCount) playerHidden = false;
        }
    }

    // --- footsteps and walk cycle ---
    if (playerWalking) {
        walkClock += dt;
        stepTimer -= dt;
        if (stepTimer <= 0.f) {
            stepTimer = 0.27f;
            stepSoundToggle = 1 - stepSoundToggle;
            if (stepSoundToggle == 0) playSound(snd_step1);
            else playSound(snd_step2);
        }
    } else {
        stepTimer = 0.f;
    }
    if (hurtTimer > 0.f) hurtTimer -= dt;
    if (playerDead) deathClock += dt;
    if (shakeTimer > 0.f) shakeTimer -= dt;

    // --- doors open while their timer runs, then swing shut ---
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR - 1; r++) {
            float target = 0.f;
            if (door_closeTimer[f][r] > 0.f) {
                door_closeTimer[f][r] -= dt;
                target = 1.f;
            }
            if (door_open[f][r] < target) door_open[f][r] = fminf(target, door_open[f][r] + dt * 5.f);
            if (door_open[f][r] > target) door_open[f][r] = fmaxf(target, door_open[f][r] - dt * 3.f);
        }
        for (int lift = 1; lift <= 2; lift++) {
            if (lift_closeTimer[lift][f] > 0.f) {
                lift_closeTimer[lift][f] -= dt;
                if (lift_closeTimer[lift][f] <= 0.f) lift_doorTarget[lift][f] = 0.f;
            }
            float target = lift_doorTarget[lift][f];
            float& open = lift_doorOpen[lift][f];
            if (open < target) open = fminf(target, open + dt * 3.5f);
            if (open > target) open = fmaxf(target, open - dt * 3.5f);
        }
    }

    // --- follower trail ---
    pushTrail();
    followerWalking = playerWalking;

    // --- pop-ups and flying icons (remove finished ones by moving the last one in) ---
    for (int i = 0; i < popupCount; i++) {
        popup_age[i] += dt;
        if (popup_age[i] >= popup_life) {
            popupCount--;
            copyString(popup_text[i], popup_text[popupCount], 48);
            popup_x[i] = popup_x[popupCount];
            popup_y[i] = popup_y[popupCount];
            popup_age[i] = popup_age[popupCount];
            popup_color[i] = popup_color[popupCount];
            i--;
        }
    }
    for (int i = 0; i < flyCount; i++) {
        fly_age[i] += dt;
        if (fly_age[i] >= fly_duration) {
            flyCount--;
            fly_icon[i] = fly_icon[flyCount];
            fly_x0[i] = fly_x0[flyCount];
            fly_y0[i] = fly_y0[flyCount];
            fly_x1[i] = fly_x1[flyCount];
            fly_y1[i] = fly_y1[flyCount];
            fly_age[i] = fly_age[flyCount];
            i--;
        }
    }
}

bool isMoveAnimating() {
    return segIndex < segCount;
}

float getAnimClock() {
    return animClock;
}

float getPlayerDrawX() {
    return playerX;
}

float getPlayerDrawY() {
    return playerY;
}

bool isPlayerHidden() {
    return playerHidden;
}

int getPlayerFacing() {
    return playerFacing;
}

int getPlayerAnimRow() {
    if (playerDead) return anim_death;
    if (hurtTimer > 0.f) return anim_hurt;
    if (playerSegType == seg_climb) return anim_climb;
    if (playerSegType == seg_hop) return anim_jump;
    if (playerWalking) return anim_walk;
    return anim_idle;
}

int getPlayerAnimFrame() {
    int row = getPlayerAnimRow();
    if (row == anim_death) {
        int frame = (int)(deathClock * 6.f);
        if (frame > 3) frame = 3;            // stay lying down
        return frame;
    }
    if (row == anim_hurt) {
        int frame = (int)((0.4f - hurtTimer) * 7.5f);
        if (frame > 2) frame = 2;
        return frame;
    }
    if (row == anim_climb) return ((int)(walkClock * 10.f)) % 6;
    if (row == anim_jump) {
        int frame = (int)(segProgress * 8.f);
        if (frame > 7) frame = 7;
        return frame;
    }
    if (row == anim_walk) return ((int)(walkClock * 12.f)) % 8;
    return ((int)(animClock * 8.f)) % 8;
}

void playHurtAnimation() {
    hurtTimer = 0.4f;
    shakeTimer = 0.35f;
}

void playDeathAnimation() {
    playerDead = true;
    deathClock = 0.f;
}

float getShakeOffset() {
    if (shakeTimer <= 0.f) return 0.f;
    return sinf(shakeTimer * 70.f) * 7.f * (shakeTimer / 0.35f);
}

float getDoorOpenAmount(int floor, int leftRoom) {
    if (floor < 1 || floor > NUM_FLOORS || leftRoom < 1 || leftRoom >= ROOMS_PER_FLOOR) return 0.f;
    return door_open[floor - 1][leftRoom - 1];
}

float getLiftDoorOpen(int lift, int floor) {
    if (lift < 1 || lift > 2 || floor < 1 || floor > NUM_FLOORS) return 0.f;
    return lift_doorOpen[lift][floor - 1];
}

float getLiftTwoCarY() {
    return liftTwoCarY;
}

void setLiftTwoCarFloor(int floor) {
    liftTwoCarY = (float)floorWalkY(floor);
}

void enableFollower(bool enabled) {
    if (enabled && !followerOn) {
        for (int i = 0; i < trail_size; i++) {
            trail_x[i] = playerX - 40.f * (float)playerFacing;
            trail_y[i] = playerY;
            trail_hidden[i] = false;
        }
    }
    followerOn = enabled;
}

bool getFollowerPosition(float& x, float& y, int& facing, bool& walking, bool& hidden) {
    if (!followerOn) return false;
    int index = (trailHead + trail_size - trail_gap) % trail_size;
    int before = (index + trail_size - 1) % trail_size;
    x = trail_x[index];
    y = trail_y[index];
    hidden = trail_hidden[index];
    facing = 1;
    if (trail_x[index] < trail_x[before]) facing = -1;
    walking = followerWalking;
    return true;
}

void addPopup(const char* text, float x, float y, int colorId) {
    if (text == nullptr) return;
    if (popupCount >= popup_max) return;
    copyString(popup_text[popupCount], text, 48);
    popup_x[popupCount] = x;
    popup_y[popupCount] = y;
    popup_age[popupCount] = 0.f;
    popup_color[popupCount] = colorId;
    popupCount++;
}

int getPopupCount() {
    return popupCount;
}

const char* getPopupText(int index) {
    return popup_text[index];
}

float getPopupX(int index) {
    return popup_x[index];
}

float getPopupY(int index) {
    return popup_y[index] - popup_age[index] * 26.f;
}

float getPopupAlpha(int index) {
    float remaining = 1.f - popup_age[index] / popup_life;
    if (remaining > 0.4f) return 1.f;
    return remaining / 0.4f;
}

int getPopupColor(int index) {
    return popup_color[index];
}

void addFlyingIcon(int iconId, float fromX, float fromY, float toX, float toY) {
    if (flyCount >= fly_max) return;
    fly_icon[flyCount] = iconId;
    fly_x0[flyCount] = fromX;
    fly_y0[flyCount] = fromY;
    fly_x1[flyCount] = toX;
    fly_y1[flyCount] = toY;
    fly_age[flyCount] = 0.f;
    flyCount++;
}

int getFlyingCount() {
    return flyCount;
}

int getFlyingIcon(int index) {
    return fly_icon[index];
}

float getFlyingX(int index) {
    return lerp(fly_x0[index], fly_x1[index], fly_age[index] / fly_duration);
}

float getFlyingY(int index) {
    float t = fly_age[index] / fly_duration;
    return lerp(fly_y0[index], fly_y1[index], t) - sinf(t * 3.14159f) * 60.f;   // arc upwards
}
