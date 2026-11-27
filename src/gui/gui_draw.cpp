#include "gui_draw.h"
#include "gui_assets.h"
#include "gui_anim.h"
#include "gui_layout.h"
#include "gui_game.h"
#include "level.h"
#include "physics.h"
#include "util.h"
#include <cmath>
#include <cstdint>

using namespace std;

// ---------------------------------------------------------------------------
// Colours
// ---------------------------------------------------------------------------
static sf::Color rgba(int r, int g, int b, int a) {
    return sf::Color((uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a);
}
static const sf::Color colour_text   = sf::Color(236, 232, 220);
static const sf::Color colour_dim    = sf::Color(150, 150, 172);
static const sf::Color colour_yellow = sf::Color(250, 210, 90);
static const sf::Color colour_green  = sf::Color(120, 220, 120);
static const sf::Color colour_red    = sf::Color(240, 96, 84);
static const sf::Color colour_blue   = sf::Color(120, 180, 255);
static const sf::Color colour_wall   = sf::Color(58, 46, 52);
static const sf::Color colour_panel  = sf::Color(18, 20, 34, 236);
static const sf::Color colour_border = sf::Color(92, 98, 146);

static sf::Color popupColour(int colorId, float alpha) {
    sf::Color c = colour_text;
    if (colorId == popup_green) c = colour_green;
    if (colorId == popup_yellow) c = colour_yellow;
    if (colorId == popup_red) c = colour_red;
    if (colorId == popup_blue) c = colour_blue;
    c.a = (uint8_t)(255.f * alpha);
    return c;
}

// ---------------------------------------------------------------------------
// Furniture: rectangles inside tiles/interior.png (parallel arrays)
// ---------------------------------------------------------------------------
const int decor_window = 0, decor_plant = 1, decor_shelf = 2, decor_armchair = 3, decor_sofa = 4;
const int decor_table = 5, decor_desk = 6, decor_curtain = 7, decor_smallPlant = 8, decor_frame = 9;
const int decor_chair = 10, decor_frame2 = 11;
static const int decor_srcX[12] = { 103, 224, 160, 130,   0, 193, 144, 196, 242, 241, 128, 241 };
static const int decor_srcY[12] = {   9,  97, 128,   2, 130, 137,  44, 103, 114, 161,  97, 145 };
static const int decor_srcW[12] = {  18,  16,  32,  28,  47,  47,  32,  24,  10,  14,  16,  14 };
static const int decor_srcH[12] = {  18,  31,  45,  30,  30,  39,  36,  25,  14,  14,  31,  14 };

// What stands in each room: floor, room, furniture, x from the room's left
// edge, and how high above the floor its bottom is (0 = on the floor).
const int placed_count = 26;
static const int placed_floor[placed_count]  = { 1, 1, 1, 1, 1,  2, 2, 2, 2, 2,  3, 3, 3, 3,  4, 4, 4, 4, 4, 4,  5, 5, 5, 5, 5, 5 };
static const int placed_room[placed_count]   = { 1, 1, 2, 3, 4,  1, 1, 2, 3, 4,  1, 2, 2, 4,  1, 2, 2, 3, 4, 4,  1, 1, 3, 4, 4, 4 };
static const int placed_decor[placed_count]  = { decor_plant, decor_frame, decor_desk, decor_sofa, decor_shelf,
                                                 decor_armchair, decor_frame2, decor_shelf, decor_table, decor_chair,
                                                 decor_plant, decor_window, decor_chair, decor_desk,
                                                 decor_curtain, decor_frame, decor_chair, decor_shelf, decor_desk, decor_plant,
                                                 decor_desk, decor_frame2, decor_shelf, decor_window, decor_window, decor_armchair };
static const int placed_x[placed_count]      = { 140, 50, 64, 118, 108,  116, 36, 36, 116, 134,  140, 56, 132, 116,
                                                 118, 40, 140, 112, 30, 144,  110, 40, 104, 30, 104, 120 };
static const int placed_height[placed_count] = { 0, 56, 0, 0, 0,  0, 56, 0, 0, 0,  0, 50, 0, 0,
                                                 52, 56, 0, 0, 0, 0,  0, 56, 0, 50, 50, 0 };

// Where items lie in a room (x from the room's left edge)
static const int item_slotX[MAX_ENTITIES_PER_ROOM] = { 28, 62, 96, 130, 160 };

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
void drawText(sf::RenderWindow& window, int fontId, const char* text, unsigned int size,
              float x, float y, sf::Color color, float outline) {
    sf::Text label(guiFont(fontId), text, size);
    label.setFillColor(color);
    if (outline > 0.f) {
        label.setOutlineColor(rgba(0, 0, 0, color.a));
        label.setOutlineThickness(outline);
    }
    label.setPosition({ x, y });
    window.draw(label);
}

float textWidth(int fontId, const char* text, unsigned int size) {
    sf::Text label(guiFont(fontId), text, size);
    return label.getLocalBounds().size.x;
}

static void drawCenteredText(sf::RenderWindow& window, int fontId, const char* text, unsigned int size,
                             float centerX, float y, sf::Color color, float outline) {
    drawText(window, fontId, text, size, centerX - textWidth(fontId, text, size) / 2.f, y, color, outline);
}

void drawRect(sf::RenderWindow& window, float x, float y, float w, float h,
              sf::Color fill, sf::Color outlineColor, float outline) {
    sf::RectangleShape box({ w, h });
    box.setPosition({ x, y });
    box.setFillColor(fill);
    if (outline > 0.f) {
        box.setOutlineColor(outlineColor);
        box.setOutlineThickness(outline);
    }
    window.draw(box);
}

static void drawCircle(sf::RenderWindow& window, float centerX, float centerY, float radius, sf::Color fill) {
    sf::CircleShape circle(radius);
    circle.setPosition({ centerX - radius, centerY - radius });
    circle.setFillColor(fill);
    window.draw(circle);
}

// Draws part of a texture. scaleX may be negative to mirror the picture.
static void drawRegion(sf::RenderWindow& window, int textureId, int srcX, int srcY, int srcW, int srcH,
                       float x, float y, float scaleX, float scaleY, sf::Color tint) {
    sf::Sprite sprite(guiTexture(textureId));
    sprite.setTextureRect(sf::IntRect({ srcX, srcY }, { srcW, srcH }));
    sprite.setPosition({ x, y });
    sprite.setScale({ scaleX, scaleY });
    sprite.setColor(tint);
    window.draw(sprite);
}

// Repeats part of a texture over a rectangle, cutting the last tiles to fit.
static void drawTiled(sf::RenderWindow& window, int textureId, int srcX, int srcY, int srcW, int srcH,
                      int scale, int x, int y, int w, int h, sf::Color tint) {
    int tileW = srcW * scale;
    int tileH = srcH * scale;
    for (int ty = 0; ty < h; ty += tileH) {
        int partH = tileH;
        if (ty + partH > h) partH = h - ty;
        for (int tx = 0; tx < w; tx += tileW) {
            int partW = tileW;
            if (tx + partW > w) partW = w - tx;
            drawRegion(window, textureId, srcX, srcY, partW / scale, partH / scale,
                       (float)(x + tx), (float)(y + ty), (float)scale, (float)scale, tint);
        }
    }
}

void drawIcon(sf::RenderWindow& window, int iconId, float centerX, float centerY, float scale, sf::Color tint) {
    drawRegion(window, tex_icons, iconId * 32, 0, 32, 32,
               centerX - 16.f * scale, centerY - 16.f * scale, scale, scale, tint);
}

int iconForEntity(char symbol) {
    switch (symbol) {
        case ENT_MASTER_KEY:        return icon_masterKey;
        case ENT_ENERGY_PACK:       return icon_energyPack;
        case ENT_EMERGENCY_TOOLKIT: return icon_toolkit;
        case ENT_CLUE_4:
        case ENT_CLUE_2:
        case ENT_CLUE_7:            return icon_clueNote;
        case ENT_FUSE:              return icon_fuse;
        case ENT_CONTROL_PANEL:     return icon_controlPanel;
        case ENT_LIFT_PASS:         return icon_liftPass;
        case ENT_MEDICAL_KIT:       return icon_medicalKit;
        case ENT_EMERGENCY_CARD:    return icon_emergencyCard;
        case ENT_CABINET_TRAIN_KEY: return icon_trainKey;   // once carried it is the Train Key
        case ENT_CAT_CARRIER:       return icon_catCarrier;
        case ENT_OBSERVATION_TOKEN: return icon_token;
        case ENT_PASSENGER:         return icon_heart;
        default:                    return icon_star;
    }
}

// ---------------------------------------------------------------------------
// Positions
// ---------------------------------------------------------------------------
void getRoomItemPosition(int floor, int room, int itemIndex, float& x, float& y) {
    if (itemIndex < 0) itemIndex = 0;
    if (itemIndex >= MAX_ENTITIES_PER_ROOM) itemIndex = MAX_ENTITIES_PER_ROOM - 1;
    x = (float)(roomLeftX(room) + item_slotX[itemIndex]);
    y = (float)(floorWalkY(floor) - 18);
}

int findItemAt(float mouseX, float mouseY, int floor, int room,
               const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
               const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    if (!isValidRoom(floor, room)) return -1;
    int count = entityCounts[floor - 1][room - 1];
    for (int i = count - 1; i >= 0; i--) {          // last drawn is on top
        float x = 0.f;
        float y = 0.f;
        getRoomItemPosition(floor, room, i, x, y);
        float halfW = 17.f;
        float top = y - 20.f;
        char symbol = roomEntities[floor - 1][room - 1][i];
        if (symbol == ENT_CAT || symbol == ENT_PASSENGER) {
            halfW = 28.f;
            top = y - 36.f;
        }
        if (symbol == ENT_CONTROL_PANEL) top = y - 76.f;
        if (mouseX >= x - halfW && mouseX <= x + halfW && mouseY >= top && mouseY <= y + 20.f) return i;
    }
    return -1;
}

bool findRoomAt(float mouseX, float mouseY, int& floor, int& room) {
    for (int f = 1; f <= NUM_FLOORS; f++) {
        for (int r = 1; r <= ROOMS_PER_FLOOR; r++) {
            float left = (float)roomLeftX(r);
            float top = (float)floorTopY(f);
            if (mouseX >= left && mouseX < left + room_width && mouseY >= top && mouseY < top + floor_height) {
                floor = f;
                room = r;
                return true;
            }
        }
    }
    return false;
}

bool findLiftTwoFloorAt(float mouseX, float mouseY, int& floor) {
    if (mouseX < (float)liftTwo_left || mouseX >= (float)building_right) return false;
    for (int f = 1; f <= NUM_FLOORS; f++) {
        float top = (float)floorTopY(f);
        if (mouseY >= top && mouseY < top + floor_height) {
            floor = f;
            return true;
        }
    }
    return false;
}

// Inventory: 2 rows of 5 slots
const int slot_size = 56;
const int slot_gap = 12;
const int slots_top = 212;

void getInventorySlotPosition(int slot, float& x, float& y) {
    int column = slot % 5;
    int row = slot / 5;
    x = (float)(panel_left + 14 + column * (slot_size + slot_gap) + slot_size / 2);
    y = (float)(slots_top + row * (slot_size + 8) + slot_size / 2);
}

int findInventorySlotAt(float mouseX, float mouseY) {
    for (int slot = 0; slot < MAX_INVENTORY_CAPACITY; slot++) {
        float x = 0.f;
        float y = 0.f;
        getInventorySlotPosition(slot, x, y);
        if (fabsf(mouseX - x) <= slot_size / 2 && fabsf(mouseY - y) <= slot_size / 2) return slot;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// Building
// ---------------------------------------------------------------------------
static bool hasStairAccess(int floor, const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    char connType = CONN_NONE;
    bool up = floor < NUM_FLOORS && isDirectlyConnected(floor, 1, floor + 1, 1, horizontalConn, connType) &&
              connType == conn_stairs;
    bool down = floor > 1 && isDirectlyConnected(floor, 1, floor - 1, 1, horizontalConn, connType) &&
                connType == conn_stairs;
    return up || down;
}

static bool isLiftTwoStop(int floor, const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    for (int other = 1; other <= NUM_FLOORS; other++) {
        char connType = CONN_NONE;
        if (other != floor && isDirectlyConnected(floor, ROOMS_PER_FLOOR, other, ROOMS_PER_FLOOR, horizontalConn, connType) &&
            connType == conn_liftTwo) {
            return true;
        }
    }
    return false;
}

static int lowestLiftTwoStop(const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    for (int f = 1; f <= NUM_FLOORS; f++) {
        if (isLiftTwoStop(f, horizontalConn)) return f;
    }
    return NUM_FLOORS + 1;
}

static void drawRoomBackground(sf::RenderWindow& window, int floor, int room) {
    int x = roomLeftX(room);
    int y = floorTopY(floor);
    int h = floor_height - slab_height;
    if (floor % 2 == 1) drawTiled(window, tex_interior, 50, 5, 32, 28, art_scale, x, y, room_width, h, rgba(150, 140, 150, 255));
    else drawTiled(window, tex_interior, 2, 5, 40, 34, art_scale, x, y, room_width, h, rgba(130, 140, 160, 255));
    drawRect(window, (float)x, (float)(y + h - 6), (float)room_width, 6.f, rgba(70, 44, 30, 255), sf::Color::Black, 0.f);
    // ceiling lamp
    drawRect(window, (float)(roomCenterX(room) - 12), (float)y, 24.f, 5.f, rgba(60, 56, 60, 255), sf::Color::Black, 0.f);
    drawRect(window, (float)(roomCenterX(room) - 6), (float)(y + 5), 12.f, 3.f, rgba(255, 236, 170, 255), sf::Color::Black, 0.f);
}

static void drawFurniture(sf::RenderWindow& window, int floor, int room) {
    for (int i = 0; i < placed_count; i++) {
        if (placed_floor[i] != floor || placed_room[i] != room) continue;
        int decor = placed_decor[i];
        float w = (float)(decor_srcW[decor] * art_scale);
        float h = (float)(decor_srcH[decor] * art_scale);
        float x = (float)(roomLeftX(room) + placed_x[i]) - w / 2.f;
        float y = (float)(floorWalkY(floor) - placed_height[i]) - h;
        drawRegion(window, tex_interior, decor_srcX[decor], decor_srcY[decor], decor_srcW[decor], decor_srcH[decor],
                   x, y, (float)art_scale, (float)art_scale, rgba(190, 186, 196, 255));
    }
}

static void drawDoorway(sf::RenderWindow& window, float x, int floor, char connType, float openAmount) {
    float top = (float)floorTopY(floor);
    float walk = (float)floorWalkY(floor);
    float doorH = (float)door_height;
    drawRect(window, x - wall_width / 2.f, top, (float)wall_width, walk - doorH - top, colour_wall, sf::Color::Black, 0.f);
    drawRect(window, x - 7.f, walk - doorH - 4.f, 14.f, 4.f, rgba(90, 60, 40, 255), sf::Color::Black, 0.f);
    // the door panel narrows as it swings open
    float panelW = 12.f * (1.f - openAmount) + 2.f;
    sf::Color wood = rgba(132, 84, 46, 255);
    if (connType == CONN_LOCKED_DOOR) wood = rgba(140, 56, 50, 255);
    drawRect(window, x - 6.f, walk - doorH, panelW, doorH, wood, rgba(50, 30, 20, 255), 1.f);
    if (openAmount < 0.5f) drawRect(window, x + 2.f, walk - doorH / 2.f, 3.f, 3.f, colour_yellow, sf::Color::Black, 0.f);
    if (connType == CONN_LOCKED_DOOR) drawIcon(window, icon_padlock, x, walk - doorH / 2.f - 14.f, 0.7f, sf::Color::White);
}

static void drawWindowWall(sf::RenderWindow& window, float x, int floor) {
    float top = (float)floorTopY(floor);
    float walk = (float)floorWalkY(floor);
    drawRect(window, x - wall_width / 2.f, top, (float)wall_width, walk - top, colour_wall, sf::Color::Black, 0.f);
    drawRect(window, x - 7.f, walk - 84.f, 14.f, 44.f, rgba(150, 200, 235, 210), rgba(80, 56, 40, 255), 2.f);
    drawRect(window, x - 7.f, walk - 63.f, 14.f, 2.f, rgba(80, 56, 40, 255), sf::Color::Black, 0.f);
}

static void drawSolidWall(sf::RenderWindow& window, float x, int floor, float fromY) {
    float walk = (float)floorWalkY(floor);
    drawRect(window, x - wall_width / 2.f, fromY, (float)wall_width, walk - fromY, colour_wall, sf::Color::Black, 0.f);
}

static void drawLiftDoors(sf::RenderWindow& window, int lift, int floor, float centerX) {
    int frame = (int)(getLiftDoorOpen(lift, floor) * 6.f + 0.5f);
    if (frame > 6) frame = 6;
    float walk = (float)floorWalkY(floor);
    drawRegion(window, tex_elevator, frame * 32, 0, 32, 48, centerX - 32.f, walk - 96.f,
               (float)art_scale, (float)art_scale, sf::Color::White);
}

static void drawStairs(sf::RenderWindow& window, const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    for (int f = 1; f <= NUM_FLOORS; f++) {
        float top = (float)floorTopY(f);
        drawTiled(window, tex_interior, 50, 5, 32, 28, art_scale, stairs_left, (int)top, stairs_width,
                  floor_height - slab_height, rgba(90, 84, 96, 255));
    }
    sf::Color tread = rgba(150, 104, 62, 255);
    sf::Color riser = rgba(84, 56, 36, 255);
    for (int f = 1; f < NUM_FLOORS; f++) {
        char connType = CONN_NONE;
        if (!isDirectlyConnected(f, 1, f + 1, 1, horizontalConn, connType) || connType != conn_stairs) continue;
        float rightX = (float)(rooms_left - 4);
        float leftX = (float)(stairs_left + 26);
        float bottomY = (float)floorWalkY(f);
        float topY = (float)floorWalkY(f + 1);
        const int steps = 12;
        float stepW = (rightX - leftX) / steps;
        float stepH = (bottomY - topY) / steps;
        for (int s = 0; s < steps; s++) {
            float x = rightX - (s + 1) * stepW;
            float y = bottomY - (s + 1) * stepH;
            drawRect(window, x, y, stepW + 1.f, stepH, riser, sf::Color::Black, 0.f);
            drawRect(window, x, y, stepW + 1.f, 3.f, tread, sf::Color::Black, 0.f);
        }
        // landings at the bottom (right) and top (left) of the flight
        drawRect(window, rightX - 2.f, bottomY, (float)(rooms_left - rightX + 2.f), (float)slab_height, tread, sf::Color::Black, 0.f);
        drawRect(window, (float)stairs_left, topY, leftX - stairs_left, (float)slab_height, tread, sf::Color::Black, 0.f);
    }
    drawRect(window, (float)stairs_left, (float)roof_top, 6.f, (float)(NUM_FLOORS * floor_height), colour_wall, sf::Color::Black, 0.f);
}

static void drawLiftTwoShaft(sf::RenderWindow& window, const bool objectives[NUM_OBJECTIVES],
                             const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    int lowest = lowestLiftTwoStop(horizontalConn);
    if (lowest > NUM_FLOORS) return;
    float shaftTop = (float)roof_top;
    float shaftBottom = (float)floorWalkY(lowest);
    // walls of the floors below the lowest stop
    for (int f = 1; f < lowest; f++) {
        drawRect(window, (float)liftTwo_left, (float)floorTopY(f), (float)liftTwo_width, (float)floor_height,
                 rgba(44, 38, 46, 255), sf::Color::Black, 0.f);
    }
    drawRect(window, (float)liftTwo_left, shaftTop, (float)liftTwo_width, shaftBottom - shaftTop,
             rgba(16, 16, 26, 255), sf::Color::Black, 0.f);
    drawRect(window, (float)(liftTwo_left + 18), shaftTop, 2.f, shaftBottom - shaftTop, rgba(70, 70, 84, 255), sf::Color::Black, 0.f);
    drawRect(window, (float)(liftTwo_left + 52), shaftTop, 2.f, shaftBottom - shaftTop, rgba(70, 70, 84, 255), sf::Color::Black, 0.f);
    drawRect(window, (float)liftTwo_left, shaftBottom, (float)liftTwo_width, (float)slab_height, rgba(80, 80, 92, 255), sf::Color::Black, 0.f);

    // the car (seen between the floors where there are no doors)
    float carY = getLiftTwoCarY();
    float carX = (float)(liftTwoCenterX() - 32);
    drawRect(window, carX, carY - 100.f, 64.f, 100.f, rgba(74, 78, 96, 255), rgba(40, 40, 52, 255), 2.f);
    drawRect(window, carX + 8.f, carY - 88.f, 48.f, 60.f, rgba(210, 196, 140, 255), sf::Color::Black, 0.f);
    drawRect(window, (float)(liftTwoCenterX() - 1), shaftTop, 2.f, carY - 100.f - shaftTop, rgba(30, 30, 34, 255), sf::Color::Black, 0.f);

    for (int f = 1; f <= NUM_FLOORS; f++) {
        if (!isLiftTwoStop(f, horizontalConn)) continue;
        float walk = (float)floorWalkY(f);
        drawRect(window, (float)liftTwo_left, walk, (float)liftTwo_width, 3.f, rgba(110, 110, 122, 255), sf::Color::Black, 0.f);
        drawLiftDoors(window, 2, f, (float)liftTwoCenterX());
        // status lamp above the doors: green = running, red = emergency card only
        sf::Color lamp = colour_red;
        if (objectives[OBJ_LIFT2_ACTIVE]) lamp = colour_green;
        drawCircle(window, (float)liftTwoCenterX(), walk - 104.f, 4.f, lamp);
    }
    drawRect(window, (float)(building_right - 6), (float)roof_top, 6.f, (float)(NUM_FLOORS * floor_height), colour_wall, sf::Color::Black, 0.f);
}

static void drawRoomItems(sf::RenderWindow& window, int floor, int room, const bool objectives[NUM_OBJECTIVES],
                          const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR], int hoverItem) {
    float clock = getAnimClock();
    int count = entityCounts[floor - 1][room - 1];
    for (int i = 0; i < count; i++) {
        char symbol = roomEntities[floor - 1][room - 1][i];
        float x = 0.f;
        float y = 0.f;
        getRoomItemPosition(floor, room, i, x, y);
        float walk = (float)floorWalkY(floor);
        float bob = sinf(clock * 3.f + (float)i) * 2.f;
        if (i == hoverItem) drawCircle(window, x, y - 4.f, 24.f, rgba(255, 240, 160, 60));
        switch (symbol) {
            case ENT_CAT: {
                int frame = ((int)(clock * 4.f)) % 4;
                drawRegion(window, tex_cat, frame * 56, 0, 56, 52, x - 28.f, walk - 50.f, 1.f, 1.f, sf::Color::White);
                break;
            }
            case ENT_PASSENGER: {
                // the injured passenger lies on the floor and waves for help
                drawRegion(window, tex_player, 3 * 32, 3 * 30, 32, 30, x - 40.f, walk - 81.f,
                           (float)player_scale, (float)player_scale, sf::Color::White);
                float bubbleY = walk - 58.f + sinf(clock * 4.f) * 3.f;
                drawCircle(window, x + 6.f, bubbleY, 10.f, colour_yellow);
                drawCenteredText(window, font_text, "!", 16, x + 6.f, bubbleY - 11.f, rgba(40, 30, 20, 255), 0.f);
                break;
            }
            case ENT_CONTROL_PANEL: {
                drawIcon(window, icon_controlPanel, x, walk - 64.f, 1.5f, sf::Color::White);
                sf::Color lamp = colour_red;
                if (objectives[OBJ_FUSE_INSTALLED]) {
                    lamp = colour_green;
                    if (((int)(clock * 2.f)) % 2 == 0) lamp = rgba(60, 140, 60, 255);
                }
                drawCircle(window, x + 18.f, walk - 86.f, 4.f, lamp);
                break;
            }
            case ENT_CABINET_TRAIN_KEY: {
                drawIcon(window, icon_cabinet, x, walk - 22.f, 1.4f, sf::Color::White);
                if (objectives[OBJ_CABINET_UNLOCKED]) drawIcon(window, icon_trainKey, x, walk - 58.f + bob, 0.9f, sf::Color::White);
                else drawIcon(window, icon_padlock, x, walk - 24.f, 0.6f, sf::Color::White);
                break;
            }
            case ENT_CLUE_4:
            case ENT_CLUE_2:
            case ENT_CLUE_7: {
                int clueObjective = OBJ_CLUE_4;
                if (symbol == ENT_CLUE_2) clueObjective = OBJ_CLUE_2;
                if (symbol == ENT_CLUE_7) clueObjective = OBJ_CLUE_7;
                sf::Color tint = sf::Color::White;
                if (objectives[clueObjective]) tint = rgba(150, 150, 150, 255);
                drawIcon(window, icon_clueNote, x, y + bob, 1.f, tint);
                char digit[2] = { symbol, '\0' };
                drawCenteredText(window, font_title, digit, 16, x, y - 34.f + bob, colour_yellow, 2.f);
                break;
            }
            default:
                drawIcon(window, iconForEntity(symbol), x, y + bob, 1.f, sf::Color::White);
                break;
        }
    }
}

static void drawTrain(sf::RenderWindow& window, const bool objectives[NUM_OBJECTIVES]) {
    int floor = trainPlatform_floor;
    int room = trainPlatform_room;
    float walk = (float)floorWalkY(floor);
    float x = (float)(roomLeftX(room) + 10);
    int frame = 0;
    sf::Color tint = rgba(170, 170, 185, 255);
    if (objectives[OBJ_TRAIN_PREPARED]) {
        frame = ((int)(getAnimClock() * 4.f)) % 2;
        tint = sf::Color::White;
        drawCircle(window, x + 158.f, walk - 14.f, 9.f, rgba(255, 240, 160, 120));   // headlight
    }
    drawRect(window, (float)roomLeftX(room), walk - 4.f, (float)room_width, 4.f, colour_yellow, sf::Color::Black, 0.f);
    drawRegion(window, tex_train, frame * 160, 0, 160, 32, x, walk - 36.f, 1.f, 1.f, tint);
}

void drawBuilding(sf::RenderWindow& window, int playerFloor, int playerRoom, int time,
                  const bool objectives[NUM_OBJECTIVES],
                  const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                  const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                  const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                  bool choosingStart, int hoverFloor, int hoverRoom, int hoverItem) {
    // night sky: darker as the time runs out
    float daylight = 0.55f + 0.45f * (float)time / (float)MAX_TIME;
    if (daylight < 0.55f) daylight = 0.55f;
    int shade = (int)(255.f * daylight);
    drawRegion(window, tex_skyNight, 0, 0, window_width, window_height, 0.f, 0.f, 1.f, 1.f, rgba(shade, shade, shade, 255));

    // roof and ground
    drawRect(window, (float)(stairs_left - 8), (float)(roof_top - 14), (float)(building_right - stairs_left + 16), 14.f,
             rgba(70, 56, 60, 255), rgba(30, 24, 28, 255), 2.f);
    drawRect(window, 0.f, (float)(floorWalkY(1) + slab_height), (float)panel_left, 40.f, rgba(26, 26, 32, 255), sf::Color::Black, 0.f);

    drawStairs(window, horizontalConn);
    drawLiftTwoShaft(window, objectives, horizontalConn);

    for (int f = 1; f <= NUM_FLOORS; f++) {
        for (int r = 1; r <= ROOMS_PER_FLOOR; r++) {
            drawRoomBackground(window, f, r);
            drawFurniture(window, f, r);
        }
        float top = (float)floorTopY(f);
        // outer walls: openings to the stairs and to Lift 2
        drawSolidWall(window, (float)rooms_left, f, top);
        drawSolidWall(window, (float)liftTwo_left, f, top);
        if (hasStairAccess(f, horizontalConn)) {          // doorway to the staircase
            drawRect(window, (float)rooms_left - wall_width / 2.f, (float)(floorWalkY(f) - door_height), (float)wall_width, (float)door_height,
                     rgba(40, 34, 40, 255), sf::Color::Black, 0.f);
        }
        if (isLiftTwoStop(f, horizontalConn)) {           // doorway to Lift 2
            drawRect(window, (float)liftTwo_left - wall_width / 2.f, (float)(floorWalkY(f) - door_height), (float)wall_width, (float)door_height,
                     rgba(40, 34, 40, 255), sf::Color::Black, 0.f);
        }
        // walls between the rooms
        for (int r = 1; r < ROOMS_PER_FLOOR; r++) {
            char connector = horizontalConn[f - 1][r - 1];
            float x = (float)partitionX(r);
            if (connector == CONN_DOOR || connector == CONN_LOCKED_DOOR) {
                drawDoorway(window, x, f, connector, getDoorOpenAmount(f, r));
            } else if (connector == CONN_WINDOW) {
                drawWindowWall(window, x, f);
            } else if (connector == conn_liftOne) {
                drawSolidWall(window, x, f, top);
                drawLiftDoors(window, 1, f, x);
            } else {
                drawSolidWall(window, x, f, top);
            }
        }
        // floor slab with wooden planks
        drawTiled(window, tex_interior, 112, 32, 16, 5, art_scale, rooms_left, floorWalkY(f), room_width * ROOMS_PER_FLOOR,
                  slab_height, rgba(170, 150, 130, 255));
    }

    drawTrain(window, objectives);
    for (int f = 1; f <= NUM_FLOORS; f++) {
        for (int r = 1; r <= ROOMS_PER_FLOOR; r++) {
            int itemHover = -1;
            if (f == playerFloor && r == playerRoom) itemHover = hoverItem;
            drawRoomItems(window, f, r, objectives, roomEntities, entityCounts, itemHover);
        }
    }

    // room labels, then dim every room except the player's
    for (int f = 1; f <= NUM_FLOORS; f++) {
        for (int r = 1; r <= ROOMS_PER_FLOOR; r++) {
            char label[8];
            copyString(label, "F", 8);
            appendInt(label, f, 8);
            appendString(label, "-R", 8);
            appendInt(label, r, 8);
            drawText(window, font_text, label, 12, (float)(roomLeftX(r) + 8), (float)(floorTopY(f) + 6), colour_dim, 1.f);
            bool isCurrent = (f == playerFloor && r == playerRoom);
            if (!choosingStart && !isCurrent) {
                drawRect(window, (float)roomLeftX(r), (float)floorTopY(f), (float)room_width,
                         (float)(floor_height - slab_height), rgba(4, 6, 18, 120), sf::Color::Black, 0.f);
            }
        }
    }

    if (choosingStart && isValidRoom(hoverFloor, hoverRoom)) {
        sf::Color edge = colour_red;
        if (validateStartingRoom(hoverFloor, hoverRoom, horizontalConn)) edge = colour_green;
        drawRect(window, (float)roomLeftX(hoverRoom) + 3.f, (float)floorTopY(hoverFloor) + 3.f, (float)room_width - 6.f,
                 (float)(floor_height - slab_height) - 6.f, sf::Color::Transparent, edge, 3.f);
    }
}

// ---------------------------------------------------------------------------
// Characters and effects
// ---------------------------------------------------------------------------
static void drawSoldier(sf::RenderWindow& window, int row, int frame, float x, float y, int facing, sf::Color tint) {
    sf::Sprite sprite(guiTexture(tex_player));
    sprite.setTextureRect(sf::IntRect({ frame * 32, row * 30 }, { 32, 30 }));
    sprite.setOrigin({ 13.f, 28.f });                     // between the feet
    sprite.setScale({ (float)(player_scale * facing), (float)player_scale });
    sprite.setPosition({ x, y });
    sprite.setColor(tint);
    window.draw(sprite);
}

void drawCharacters(sf::RenderWindow& window, bool choosingStart) {
    if (choosingStart) return;
    float x = 0.f;
    float y = 0.f;
    int facing = 1;
    bool walking = false;
    bool hidden = false;
    if (getFollowerPosition(x, y, facing, walking, hidden) && !hidden) {
        int row = anim_idle;
        int frame = ((int)(getAnimClock() * 6.f)) % 6;
        if (walking) {
            row = anim_walk;
            frame = ((int)(getAnimClock() * 12.f)) % 8;
        }
        drawSoldier(window, row, frame, x, y, facing, sf::Color::White);
    }
    if (!isPlayerHidden()) {
        sf::Sprite knight(guiTexture(tex_knight));
        knight.setTextureRect(sf::IntRect({ getPlayerAnimFrame() * 72, getPlayerAnimRow() * 56 }, { 72, 56 }));
        knight.setOrigin({ 34.f, 55.f });                 // between the feet
        knight.setScale({ (float)(knight_scale * getPlayerFacing()), (float)knight_scale });
        knight.setPosition({ getPlayerDrawX(), getPlayerDrawY() });
        window.draw(knight);
    }
}

void drawEffects(sf::RenderWindow& window) {
    for (int i = 0; i < getFlyingCount(); i++) {
        drawIcon(window, getFlyingIcon(i), getFlyingX(i), getFlyingY(i), 1.2f, sf::Color::White);
    }
    for (int i = 0; i < getPopupCount(); i++) {
        drawCenteredText(window, font_text, getPopupText(i), 17, getPopupX(i), getPopupY(i),
                         popupColour(getPopupColor(i), getPopupAlpha(i)), 2.f);
    }
}

// ---------------------------------------------------------------------------
// Panel
// ---------------------------------------------------------------------------
static void drawMeter(sf::RenderWindow& window, int iconId, const char* label, int value, int maxValue,
                      float centerY, sf::Color barColour) {
    float x = (float)panel_left + 14.f;
    drawIcon(window, iconId, x + 10.f, centerY, 0.75f, sf::Color::White);
    drawText(window, font_text, label, 15, x + 28.f, centerY - 10.f, colour_text, 0.f);
    float barX = x + 92.f;
    float barW = 170.f;
    drawRect(window, barX, centerY - 7.f, barW, 14.f, rgba(40, 40, 56, 255), rgba(90, 90, 120, 255), 1.f);
    float ratio = 0.f;
    if (maxValue > 0) ratio = (float)clampInt(value, 0, maxValue) / (float)maxValue;
    drawRect(window, barX, centerY - 7.f, barW * ratio, 14.f, barColour, sf::Color::Black, 0.f);
    char text[16];
    copyString(text, "", 16);
    appendInt(text, value, 16);
    appendString(text, "/", 16);
    appendInt(text, maxValue, 16);
    drawText(window, font_text, text, 14, barX + barW + 8.f, centerY - 9.f, colour_text, 0.f);
}

static void drawCheck(sf::RenderWindow& window, float x, float y, bool done, const char* label) {
    if (done) drawRect(window, x, y + 3.f, 11.f, 11.f, colour_green, rgba(30, 80, 30, 255), 1.f);
    else drawRect(window, x, y + 3.f, 11.f, 11.f, rgba(40, 40, 56, 255), rgba(110, 110, 140, 255), 1.f);
    sf::Color colour = colour_dim;
    if (done) colour = colour_text;
    drawText(window, font_text, label, 14, x + 18.f, y, colour, 0.f);
}

void drawPanel(sf::RenderWindow& window, int playerFloor, int playerRoom,
               int energy, int time, int score,
               const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
               const bool objectives[NUM_OBJECTIVES], int emergencyTripsLeft,
               bool commandOpen, const char* commandText, int hoverSlot, bool choosingStart) {
    float x = (float)panel_left;
    float clock = getAnimClock();
    drawRect(window, x, 8.f, (float)panel_width, (float)(window_height - 16), colour_panel, colour_border, 2.f);
    drawText(window, font_title, "THE LAST TRAIN", 24, x + 14.f, 14.f, colour_yellow, 2.f);

    // location
    char location[64];
    if (choosingStart) {
        copyString(location, "Choose where to start", 64);
    } else {
        copyString(location, "F", 64);
        appendInt(location, playerFloor, 64);
        appendString(location, "-R", 64);
        appendInt(location, playerRoom, 64);
        appendString(location, "  ", 64);
        appendString(location, getRoomName(playerFloor, playerRoom), 64);
    }
    drawText(window, font_text, location, 17, x + 14.f, 50.f, colour_text, 0.f);

    // meters
    sf::Color energyColour = colour_green;
    if (energy <= 50) energyColour = colour_yellow;
    if (energy <= 20) energyColour = colour_red;
    drawMeter(window, icon_lightning, "Energy", energy, MAX_ENERGY, (float)panel_energyRowY, energyColour);
    sf::Color timeColour = colour_blue;
    if (time <= 20 && ((int)(clock * 3.f)) % 2 == 0) timeColour = colour_red;
    drawMeter(window, icon_clock, "Time", time, MAX_TIME, (float)panel_timeRowY, timeColour);

    char line[64];
    copyString(line, "Score ", 64);
    appendInt(line, score, 64);
    drawIcon(window, icon_star, x + 24.f, 142.f, 0.75f, sf::Color::White);
    drawText(window, font_text, line, 15, x + 42.f, 132.f, colour_text, 0.f);
    if (objectives[OBJ_LIFT2_ACTIVE]) {
        drawText(window, font_text, "Lift 2: running", 15, x + 170.f, 132.f, colour_green, 0.f);
    } else {
        copyString(line, "Lift 2 trips: ", 64);
        appendInt(line, emergencyTripsLeft, 64);
        drawText(window, font_text, line, 15, x + 170.f, 132.f, colour_dim, 0.f);
    }

    // inventory
    drawText(window, font_title, "BAG", 15, x + 14.f, 186.f, colour_yellow, 0.f);
    drawText(window, font_text, "click an item to use it", 13, x + 66.f, 188.f, colour_dim, 0.f);
    for (int slot = 0; slot < MAX_INVENTORY_CAPACITY; slot++) {
        float cx = 0.f;
        float cy = 0.f;
        getInventorySlotPosition(slot, cx, cy);
        sf::Color edge = rgba(80, 84, 120, 255);
        if (slot == hoverSlot && slot < inventoryCount) edge = colour_yellow;
        drawRect(window, cx - slot_size / 2.f, cy - slot_size / 2.f, (float)slot_size, (float)slot_size,
                 rgba(30, 32, 50, 255), edge, 2.f);
        if (slot < inventoryCount) drawIcon(window, iconForEntity(inventory[slot]), cx, cy, 1.3f, sf::Color::White);
    }

    // mission checklist
    float listY = 350.f;
    drawText(window, font_title, "MISSION", 15, x + 14.f, listY - 22.f, colour_yellow, 0.f);
    char clues[32];
    copyString(clues, "Clues ", 32);
    if (objectives[OBJ_CLUE_4]) appendString(clues, "4 ", 32);
    else appendString(clues, "_ ", 32);
    if (objectives[OBJ_CLUE_2]) appendString(clues, "2 ", 32);
    else appendString(clues, "_ ", 32);
    if (objectives[OBJ_CLUE_7]) appendString(clues, "7", 32);
    else appendString(clues, "_", 32);
    bool allClues = objectives[OBJ_CLUE_4] && objectives[OBJ_CLUE_2] && objectives[OBJ_CLUE_7];
    float col2 = x + 180.f;
    drawCheck(window, x + 16.f, listY, objectives[OBJ_MASTER_KEY], "Master Key");
    drawCheck(window, col2, listY, allClues, clues);
    drawCheck(window, x + 16.f, listY + 19.f, objectives[OBJ_CABINET_UNLOCKED], "Cabinet open");
    drawCheck(window, col2, listY + 19.f, objectives[OBJ_TRAIN_KEY], "Train Key");
    drawCheck(window, x + 16.f, listY + 38.f, objectives[OBJ_FUSE_INSTALLED], "Fuse installed");
    drawCheck(window, col2, listY + 38.f, objectives[OBJ_LIFT_PASS], "Lift Pass");
    drawCheck(window, x + 16.f, listY + 57.f, objectives[OBJ_PASSENGER_RESCUED], "Passenger");
    drawCheck(window, col2, listY + 57.f, objectives[OBJ_CAT_SECURED], "Cat");
    drawCheck(window, x + 16.f, listY + 76.f, objectives[OBJ_TRAIN_PREPARED], "Train ready");

    // message log (newest at the bottom)
    float logTop = 474.f;
    float logBottom = 636.f;
    drawText(window, font_title, "LOG", 15, x + 14.f, logTop - 24.f, colour_yellow, 0.f);
    drawRect(window, x + 10.f, logTop - 2.f, (float)panel_width - 20.f, logBottom - logTop + 4.f, rgba(10, 12, 22, 255),
             rgba(60, 64, 96, 255), 1.f);
    int linesShown = (int)((logBottom - logTop) / 17.f);
    int first = getLogCount() - linesShown;
    if (first < 0) first = 0;
    for (int i = first; i < getLogCount(); i++) {
        const char* text = getLogLine(i);
        sf::Color colour = colour_text;
        if (text[0] == '>') colour = colour_yellow;
        drawText(window, font_text, text, 14, x + 16.f, logTop + (float)(i - first) * 17.f, colour, 0.f);
    }

    // command box
    float boxY = 644.f;
    sf::Color boxEdge = rgba(70, 74, 110, 255);
    if (commandOpen) boxEdge = colour_yellow;
    drawRect(window, x + 10.f, boxY, (float)panel_width - 20.f, 26.f, rgba(10, 12, 22, 255), boxEdge, 2.f);
    if (commandOpen) {
        char shown[MAX_LINE_LEN];
        copyString(shown, "> ", MAX_LINE_LEN);
        appendString(shown, commandText, MAX_LINE_LEN);
        if (((int)(clock * 2.f)) % 2 == 0) appendString(shown, "_", MAX_LINE_LEN);
        drawText(window, font_text, shown, 15, x + 16.f, boxY + 3.f, colour_text, 0.f);
    } else {
        drawText(window, font_text, "Press T or Enter to type a command", 14, x + 16.f, boxY + 4.f, colour_dim, 0.f);
    }
    drawText(window, font_text, "Arrows move   C collect   I inspect   U use", 13, x + 14.f, 678.f, colour_dim, 0.f);
    drawText(window, font_text, "E unlock   S save   M music   H help   Esc menu", 13, x + 14.f, 694.f, colour_dim, 0.f);
}

// ---------------------------------------------------------------------------
// Overlays and other screens
// ---------------------------------------------------------------------------
void drawTooltip(sf::RenderWindow& window, const char* text, float x, float y) {
    if (text == nullptr || text[0] == '\0') return;
    float w = textWidth(font_text, text, 14) + 14.f;
    if (x + w > window_width - 4) x = window_width - 4 - w;
    drawRect(window, x, y, w, 22.f, rgba(16, 16, 28, 235), colour_border, 1.f);
    drawText(window, font_text, text, 14, x + 7.f, y + 2.f, colour_text, 0.f);
}

static float menuOptionY(int index, int optionCount, bool titleScreen) {
    if (titleScreen) return 360.f + index * 58.f;
    float boxH = 120.f + optionCount * 46.f;
    float boxTop = (window_height - boxH) / 2.f;
    return boxTop + 84.f + index * 46.f;
}

int findMenuOptionAt(float mouseX, float mouseY, int optionCount, bool titleScreen) {
    float halfW = 190.f;
    float centerX = window_width / 2.f;
    for (int i = 0; i < optionCount; i++) {
        float y = menuOptionY(i, optionCount, titleScreen);
        if (mouseX >= centerX - halfW && mouseX <= centerX + halfW && mouseY >= y - 6.f && mouseY <= y + 34.f) return i;
    }
    return -1;
}

static void drawMenuOption(sf::RenderWindow& window, int index, const char* text, float y, bool hovered) {
    float centerX = window_width / 2.f;
    sf::Color fill = rgba(20, 22, 40, 210);
    sf::Color edge = rgba(80, 84, 130, 255);
    if (hovered) {
        fill = rgba(60, 54, 30, 230);
        edge = colour_yellow;
    }
    drawRect(window, centerX - 190.f, y - 6.f, 380.f, 40.f, fill, edge, 2.f);
    char label[64];
    copyString(label, "", 64);
    appendInt(label, index + 1, 64);
    appendString(label, "   ", 64);
    appendString(label, text, 64);
    sf::Color colour = colour_text;
    if (hovered) colour = colour_yellow;
    drawCenteredText(window, font_text, label, 22, centerX, y, colour, 0.f);
}

void drawTitleScreen(sf::RenderWindow& window, int hoveredOption, const char* message) {
    drawRegion(window, tex_skyTitle, 0, 0, window_width, window_height, 0.f, 0.f, 1.f, 1.f, sf::Color::White);
    drawRect(window, 0.f, 0.f, (float)window_width, (float)window_height, rgba(10, 8, 30, 90), sf::Color::Black, 0.f);
    // the train crossing the bottom of the title screen
    float clock = getAnimClock();
    float trainX = fmodf(clock * 140.f, (float)(window_width + 700)) - 680.f;
    drawRect(window, 0.f, 640.f, (float)window_width, 80.f, rgba(20, 16, 30, 255), sf::Color::Black, 0.f);
    drawRect(window, 0.f, 636.f, (float)window_width, 6.f, rgba(90, 80, 90, 255), sf::Color::Black, 0.f);
    drawRegion(window, tex_train, (((int)(clock * 6.f)) % 2) * 160, 0, 160, 32, trainX, 540.f, 4.f, 3.f, sf::Color::White);

    drawCenteredText(window, font_title, "THE LAST TRAIN", 64, window_width / 2.f, 110.f, colour_yellow, 4.f);
    drawCenteredText(window, font_text, "Rescue the passenger and the cat, then catch the last train out.", 22,
                     window_width / 2.f, 210.f, colour_text, 2.f);
    const char* const options[3] = { "New game", "Resume saved game", "Quit" };
    for (int i = 0; i < 3; i++) {
        drawMenuOption(window, i, options[i], menuOptionY(i, 3, true), i == hoveredOption);
    }
    if (message != nullptr && message[0] != '\0') {
        drawCenteredText(window, font_text, message, 18, window_width / 2.f, 560.f, colour_red, 2.f);
    }
    drawCenteredText(window, font_text, "Press 1, 2 or 3, or click.   M: music on/off", 16, window_width / 2.f, 690.f,
                     colour_dim, 1.f);
}

void drawMenuBox(sf::RenderWindow& window, const char* title, const char* const* options,
                 int optionCount, int hoveredOption, const char* footer) {
    drawRect(window, 0.f, 0.f, (float)window_width, (float)window_height, rgba(0, 0, 10, 150), sf::Color::Black, 0.f);
    float boxH = 120.f + optionCount * 46.f;
    float boxTop = (window_height - boxH) / 2.f;
    drawRect(window, window_width / 2.f - 230.f, boxTop, 460.f, boxH, colour_panel, colour_border, 3.f);
    drawCenteredText(window, font_title, title, 28, window_width / 2.f, boxTop + 22.f, colour_yellow, 2.f);
    for (int i = 0; i < optionCount; i++) {
        drawMenuOption(window, i, options[i], menuOptionY(i, optionCount, false), i == hoveredOption);
    }
    if (footer != nullptr) {
        drawCenteredText(window, font_text, footer, 14, window_width / 2.f, boxTop + boxH - 26.f, colour_dim, 0.f);
    }
}

void drawHelpScreen(sf::RenderWindow& window) {
    drawRect(window, 0.f, 0.f, (float)window_width, (float)window_height, rgba(0, 0, 10, 170), sf::Color::Black, 0.f);
    float left = 190.f;
    float top = 70.f;
    drawRect(window, left, top, 900.f, 580.f, colour_panel, colour_border, 3.f);
    drawCenteredText(window, font_title, "HOW TO PLAY", 30, window_width / 2.f, top + 20.f, colour_yellow, 2.f);
    const char* const lines[] = {
        "Goal: rescue the injured passenger (F4-R1) and the cat (F3-R3), prepare the",
        "train with the Train Key, and be on the platform (F5-R2) before Energy or Time run out.",
        "",
        "Mouse:  click a room next to you to move there, click an item to pick it up,",
        "            click an item in your bag to use it. Hover over things to see their names.",
        "Keys:    Arrow keys - move left / right / up / down (stairs and lifts)",
        "            C collect   I inspect (finds clue digits)   U use the right item here",
        "            E enter the cabinet code (unlock 427 style)   S save   M music",
        "            T or Enter - type any console command, e.g.  move F2-R1  or  use medkit",
        "",
        "Doors cost 2 Energy and 1 Time, windows 3 and 2, lifts 4 and 3.",
        "The locked door needs the Master Key. Lift 2 needs the Fuse in the Control Panel",
        "and the Lift Pass, or the Emergency Access Card (3 trips).",
        "Energy Packs, the Toolkit and the Observation Token refill you when collected.",
        "",
        "Everything you do is saved to out/savegame.txt when you save or leave, and the",
        "summary report is written to out/game_summary.txt when the game ends."
    };
    int lineCount = (int)(sizeof(lines) / sizeof(lines[0]));
    for (int i = 0; i < lineCount; i++) {
        drawText(window, font_text, lines[i], 17, left + 30.f, top + 80.f + i * 26.f, colour_text, 0.f);
    }
    drawCenteredText(window, font_text, "Press any key to go back", 16, window_width / 2.f, top + 548.f, colour_dim, 0.f);
}

void drawEndScreen(sf::RenderWindow& window, bool won, int score, int energy, int time,
                   const bool objectives[NUM_OBJECTIVES], float endClock, bool summaryWritten) {
    int alpha = (int)(endClock * 200.f);
    if (alpha > 190) alpha = 190;
    drawRect(window, 0.f, 0.f, (float)window_width, (float)window_height, rgba(0, 0, 10, alpha), sf::Color::Black, 0.f);
    if (endClock < 0.6f) return;               // let the screen fade first
    float centerX = window_width / 2.f;
    if (won) {
        // the train leaves across the screen
        float trainX = -720.f + (endClock - 0.6f) * 420.f;
        drawRect(window, 0.f, 548.f, (float)window_width, 6.f, rgba(90, 80, 90, 255), sf::Color::Black, 0.f);
        drawRegion(window, tex_train, (((int)(endClock * 8.f)) % 2) * 160, 0, 160, 32, trainX, 452.f, 4.f, 3.f,
                   sf::Color::White);
        drawCenteredText(window, font_title, "VICTORY!", 64, centerX, 100.f, colour_yellow, 4.f);
        drawCenteredText(window, font_text, "The last train leaves with everyone on board.", 24, centerX, 190.f,
                         colour_text, 2.f);
    } else {
        drawCenteredText(window, font_title, "MISSION FAILED", 56, centerX, 100.f, colour_red, 4.f);
        if (energy <= 0) drawCenteredText(window, font_text, "You ran out of Energy.", 24, centerX, 190.f, colour_text, 2.f);
        else drawCenteredText(window, font_text, "You ran out of Time.", 24, centerX, 190.f, colour_text, 2.f);
    }
    int done = 0;
    int total = 0;
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        if (i == OBJ_MISSION_WON || i == OBJ_MISSION_FAILED) continue;
        total++;
        if (objectives[i]) done++;
    }
    char line[64];
    copyString(line, "Score: ", 64);
    appendInt(line, score, 64);
    appendString(line, "      Objectives: ", 64);
    appendInt(line, done, 64);
    appendString(line, "/", 64);
    appendInt(line, total, 64);
    drawCenteredText(window, font_text, line, 26, centerX, 250.f, colour_text, 2.f);
    copyString(line, "Energy left: ", 64);
    appendInt(line, energy, 64);
    appendString(line, "      Time left: ", 64);
    appendInt(line, time, 64);
    drawCenteredText(window, font_text, line, 22, centerX, 292.f, colour_dim, 2.f);
    if (summaryWritten) {
        drawCenteredText(window, font_text, "Summary written to out/game_summary.txt", 18, centerX, 340.f, colour_dim, 1.f);
    }
    if (endClock > 2.f) {
        drawCenteredText(window, font_text, "Press Enter to return to the title screen", 20, centerX, 640.f, colour_text, 2.f);
    }
}
