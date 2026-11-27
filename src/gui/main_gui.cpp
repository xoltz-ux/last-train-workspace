// THE LAST TRAIN - graphical version (SFML 3).
// Uses the same game logic as the console version (src/core); only the way
// the game is shown and controlled is different.
#include <SFML/Graphics.hpp>
#include "gui_assets.h"
#include "gui_anim.h"
#include "gui_draw.h"
#include "gui_game.h"
#include "gui_layout.h"
#include "simulator.h"
#include "level.h"
#include "logger.h"
#include "util.h"
#include <iostream>

using namespace std;

// ---------------------------------------------------------------------------
// Game state: the same primitive variables and arrays as main_core.cpp.
// They are kept at file level here because many event handlers need them.
// ---------------------------------------------------------------------------
static int playerFloor = 0;
static int playerRoom = 0;
static int energy = INITIAL_ENERGY;
static int timeLeft = INITIAL_TIME;      // named timeLeft: 'time' is also a C library function
static int score = INITIAL_SCORE;
static char inventory[MAX_INVENTORY_CAPACITY];
static int inventoryCount = 0;
static int emergencyTripsLeft = 0;
static bool objectives[NUM_OBJECTIVES];
static char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1];
static char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM];
static int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR];

// Session audit (dynamic array of text lines, as in the console version)
static char** auditLog = nullptr;
static int auditCount = 0;
static int auditCapacity = 0;
static bool sessionActive = false;

// Screens
const int screen_title  = 0;
const int screen_choose = 1;   // click the starting room
const int screen_play   = 2;
const int screen_pause  = 3;
const int screen_help   = 4;
const int screen_end    = 5;
static int screen = screen_title;

// Interface state
static float mouseX = 0.f;
static float mouseY = 0.f;
static int hoveredOption = -1;
static char titleMessage[128] = "";
static bool commandOpen = false;
static char commandText[MAX_LINE_LEN] = "";
static char lastCommand[MAX_LINE_LEN] = "";
static bool ignoreNextText = false;
static bool gameOverPending = false;
static bool endWon = false;
static bool summaryWritten = false;
static float endClock = 0.f;

static const char* const pause_options[4] = { "Back to the game", "Save game", "Save and go to title", "Save and quit" };
const int pause_optionCount = 4;

// ---------------------------------------------------------------------------
// Starting, resuming and ending a session
// ---------------------------------------------------------------------------
static void clearBuilding() {
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            entityCounts[f][r] = 0;
            for (int i = 0; i < MAX_ENTITIES_PER_ROOM; i++) roomEntities[f][r][i] = ENT_NONE;
            if (r < ROOMS_PER_FLOOR - 1) horizontalConn[f][r] = CONN_NONE;
        }
    }
}

static void beginSession() {
    auditLog = nullptr;
    auditCount = 0;
    auditCapacity = 0;
    sessionActive = true;
    gameOverPending = false;
    summaryWritten = false;
    commandOpen = false;
    commandText[0] = '\0';
    clearMessageLog();
    resetAnimations(playerFloor, playerRoom);
    setLiftTwoCarFloor(2);
    if (playerRoom == ROOMS_PER_FLOOR && playerFloor != 1 && playerFloor != 3) setLiftTwoCarFloor(playerFloor);
    enableFollower(objectives[OBJ_PASSENGER_RESCUED]);
    addLogMessage("Rescue the passenger and the cat, then board the last train.");
    addLogMessage("Press H for help.");
    screen = screen_play;
}

// Ends the session like the console game: always saves; when the game is
// over it also writes the summary report with the audit log.
static void endSession(bool gameOver) {
    if (!sessionActive) return;
    beginCapture();
    finishSession(gameOver, playerFloor, playerRoom, energy, timeLeft, score, inventory, inventoryCount,
                  objectives, emergencyTripsLeft, roomEntities, entityCounts, auditLog, auditCount);
    endCapture();
    freeAuditLog(auditLog, auditCount, auditCapacity);
    sessionActive = false;
}

static void startNewGame() {
    clearBuilding();
    if (!loadBuildingMap(buildingFile_path, horizontalConn, roomEntities, entityCounts)) {
        copyString(titleMessage, "Could not load data/building.txt", 128);
        return;
    }
    if (!loadInitialState("data/initial-state.txt", playerFloor, playerRoom, energy, timeLeft, score,
                          inventory, inventoryCount, objectives, emergencyTripsLeft)) {
        copyString(titleMessage, "Could not load data/initial-state.txt", 128);
        return;
    }
    titleMessage[0] = '\0';
    if (isValidRoom(playerFloor, playerRoom) && validateStartingRoom(playerFloor, playerRoom, horizontalConn)) {
        beginSession();                       // the state file fixed a playable room
    } else {
        clearMessageLog();
        addLogMessage("Click the room where you want to start.");
        addLogMessage("Green outline = playable, red = cut off from the rest of the building.");
        screen = screen_choose;
    }
}

static void resumeGame() {
    clearBuilding();
    if (!loadBuildingMap(buildingFile_path, horizontalConn, roomEntities, entityCounts)) {
        copyString(titleMessage, "Could not load data/building.txt", 128);
        return;
    }
    if (!loadGameStateFromFile(saveFile_path, playerFloor, playerRoom, energy, timeLeft, score,
                               inventory, inventoryCount, objectives, emergencyTripsLeft,
                               roomEntities, entityCounts)) {
        copyString(titleMessage, "No usable save file was found in out/savegame.txt", 128);
        return;
    }
    if (checkEndConditions(energy, timeLeft, objectives)) {
        copyString(titleMessage, "That saved game has already finished. Start a new game.", 128);
        return;
    }
    titleMessage[0] = '\0';
    beginSession();
    addLogMessage("Saved game loaded.");
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------
static void submitCommand(const char* text) {
    char command[MAX_LINE_LEN];
    copyString(command, text, MAX_LINE_LEN);
    trimWhitespace(command);
    if (command[0] == '\0') return;
    copyString(lastCommand, command, MAX_LINE_LEN);
    int kind = classifyTypedCommand(command);
    if (kind == typed_help) {
        screen = screen_help;
        return;
    }
    if (kind == typed_menu) {
        screen = screen_pause;
        hoveredOption = -1;
        return;
    }
    if (kind == typed_onScreen) {
        addLogMessage("That information is already on screen (right panel and building).");
        return;
    }
    runGuiCommand(command, playerFloor, playerRoom, energy, timeLeft, score, inventory, inventoryCount,
                  objectives, emergencyTripsLeft, horizontalConn, roomEntities, entityCounts,
                  auditLog, auditCount, auditCapacity);
    if (checkEndConditions(energy, timeLeft, objectives)) gameOverPending = true;
}

static void openCommandBox(const char* startText, bool skipNextCharacter) {
    commandOpen = true;
    copyString(commandText, startText, MAX_LINE_LEN);
    ignoreNextText = skipNextCharacter;
}

static void saveGame() {
    submitCommand("save");
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
static void chooseTitleOption(int option, sf::RenderWindow& window) {
    playSound(snd_select);
    if (option == 0) startNewGame();
    else if (option == 1) resumeGame();
    else if (option == 2) window.close();
}

static void choosePauseOption(int option, sf::RenderWindow& window) {
    playSound(snd_select);
    if (option == 0) {
        screen = screen_play;
    } else if (option == 1) {
        saveGame();
        screen = screen_play;
    } else if (option == 2) {
        endSession(false);
        screen = screen_title;
        hoveredOption = -1;
    } else if (option == 3) {
        endSession(false);
        window.close();
    }
}

static void handleGameKey(sf::Keyboard::Key key) {
    char command[MAX_LINE_LEN];
    bool busy = isMoveAnimating() || gameOverPending;
    switch (key) {
        case sf::Keyboard::Key::Escape: screen = screen_pause; hoveredOption = -1; return;
        case sf::Keyboard::Key::H:
        case sf::Keyboard::Key::F1:     screen = screen_help; return;
        case sf::Keyboard::Key::M:      toggleMusic(); return;
        case sf::Keyboard::Key::T:      openCommandBox("", true); return;
        case sf::Keyboard::Key::Slash:  openCommandBox("", true); return;
        case sf::Keyboard::Key::Enter:  openCommandBox("", false); return;
        default: break;
    }
    if (busy) return;                          // wait until the player has arrived
    switch (key) {
        case sf::Keyboard::Key::Left:
            if (buildMoveCommand(dir_left, playerFloor, playerRoom, horizontalConn, command, MAX_LINE_LEN)) submitCommand(command);
            break;
        case sf::Keyboard::Key::Right:
            if (buildMoveCommand(dir_right, playerFloor, playerRoom, horizontalConn, command, MAX_LINE_LEN)) submitCommand(command);
            break;
        case sf::Keyboard::Key::Up:
            if (buildMoveCommand(dir_up, playerFloor, playerRoom, horizontalConn, command, MAX_LINE_LEN)) submitCommand(command);
            break;
        case sf::Keyboard::Key::Down:
            if (buildMoveCommand(dir_down, playerFloor, playerRoom, horizontalConn, command, MAX_LINE_LEN)) submitCommand(command);
            break;
        case sf::Keyboard::Key::C:
            if (buildCollectCommand(playerFloor, playerRoom, objectives, roomEntities, entityCounts, command, MAX_LINE_LEN)) {
                submitCommand(command);
            }
            break;
        case sf::Keyboard::Key::I:
            submitCommand("inspect");
            break;
        case sf::Keyboard::Key::U:
            if (buildUseCommand(playerFloor, playerRoom, objectives, inventory, inventoryCount, roomEntities, entityCounts,
                                command, MAX_LINE_LEN)) {
                submitCommand(command);
            }
            break;
        case sf::Keyboard::Key::E:
            openCommandBox("unlock ", true);
            break;
        case sf::Keyboard::Key::S:
            saveGame();
            break;
        default:
            break;
    }
}

static void handleCommandBoxKey(sf::Keyboard::Key key) {
    if (key == sf::Keyboard::Key::Escape) {
        commandOpen = false;
    } else if (key == sf::Keyboard::Key::Enter) {
        commandOpen = false;
        if (!isMoveAnimating() && !gameOverPending) submitCommand(commandText);
        commandText[0] = '\0';
    } else if (key == sf::Keyboard::Key::Backspace) {
        int length = stringLength(commandText);
        if (length > 0) commandText[length - 1] = '\0';
    } else if (key == sf::Keyboard::Key::Up) {
        copyString(commandText, lastCommand, MAX_LINE_LEN);
    }
}

static void handleTextEntered(char32_t unicode) {
    if (!commandOpen) return;
    if (ignoreNextText) {                       // the letter that opened the box
        ignoreNextText = false;
        return;
    }
    if (unicode < 32 || unicode > 126) return;  // printable ASCII only
    int length = stringLength(commandText);
    if (length < 60) {
        commandText[length] = (char)unicode;
        commandText[length + 1] = '\0';
    }
}

static void handleGameClick() {
    if (isMoveAnimating() || gameOverPending) return;
    char command[MAX_LINE_LEN];
    int slot = findInventorySlotAt(mouseX, mouseY);
    if (slot >= 0) {
        if (slot < inventoryCount) {
            copyString(command, "use ", MAX_LINE_LEN);
            char symbolText[2] = { inventory[slot], '\0' };
            appendString(command, symbolText, MAX_LINE_LEN);
            submitCommand(command);
        }
        return;
    }
    int item = findItemAt(mouseX, mouseY, playerFloor, playerRoom, roomEntities, entityCounts);
    if (item >= 0) {
        char symbol = roomEntities[playerFloor - 1][playerRoom - 1][item];
        if (buildItemClickCommand(symbol, objectives, command, MAX_LINE_LEN)) submitCommand(command);
        else openCommandBox("unlock ", false);
        return;
    }
    if (playerFloor == trainPlatform_floor && playerRoom == trainPlatform_room &&
        mouseX >= (float)roomLeftX(trainPlatform_room) && mouseX < (float)(roomLeftX(trainPlatform_room) + room_width) &&
        mouseY > (float)(floorWalkY(trainPlatform_floor) - 40) && mouseY < (float)floorWalkY(trainPlatform_floor)) {
        submitCommand("use ^");                 // clicking the train
        return;
    }
    int floor = 0;
    int room = 0;
    if (findLiftTwoFloorAt(mouseX, mouseY, floor)) {           // clicking Lift 2 at a floor
        if (floor != playerFloor) {
            copyString(command, "move F", MAX_LINE_LEN);
            appendInt(command, floor, MAX_LINE_LEN);
            appendString(command, "-R", MAX_LINE_LEN);
            appendInt(command, ROOMS_PER_FLOOR, MAX_LINE_LEN);
            submitCommand(command);
        }
        return;
    }
    if (findRoomAt(mouseX, mouseY, floor, room) && (floor != playerFloor || room != playerRoom)) {
        copyString(command, "move F", MAX_LINE_LEN);
        appendInt(command, floor, MAX_LINE_LEN);
        appendString(command, "-R", MAX_LINE_LEN);
        appendInt(command, room, MAX_LINE_LEN);
        submitCommand(command);
    }
}

static void handleChooseClick() {
    int floor = 0;
    int room = 0;
    if (!findRoomAt(mouseX, mouseY, floor, room)) return;
    if (validateStartingRoom(floor, room, horizontalConn)) {
        playerFloor = floor;
        playerRoom = room;
        playSound(snd_select);
        beginSession();
    } else {
        playSound(snd_reject);
        char message[96];
        copyString(message, "F", 96);
        appendInt(message, floor, 96);
        appendString(message, "-R", 96);
        appendInt(message, room, 96);
        appendString(message, " cannot be a starting room: the rest of the building cannot be reached from it.", 96);
        addLogMessage(message);
    }
}

static void handleEvent(const sf::Event& event, sf::RenderWindow& window) {
    if (event.is<sf::Event::Closed>()) {
        endSession(false);                      // leaving mid-game saves, like the console
        window.close();
        return;
    }
    if (const auto* moved = event.getIf<sf::Event::MouseMoved>()) {
        mouseX = (float)moved->position.x;
        mouseY = (float)moved->position.y;
        if (screen == screen_title) hoveredOption = findMenuOptionAt(mouseX, mouseY, 3, true);
        if (screen == screen_pause) hoveredOption = findMenuOptionAt(mouseX, mouseY, pause_optionCount, false);
        return;
    }
    if (const auto* text = event.getIf<sf::Event::TextEntered>()) {
        if (screen == screen_play) handleTextEntered(text->unicode);
        return;
    }
    if (const auto* click = event.getIf<sf::Event::MouseButtonPressed>()) {
        if (click->button != sf::Mouse::Button::Left) return;
        mouseX = (float)click->position.x;
        mouseY = (float)click->position.y;
        if (screen == screen_title) {
            int option = findMenuOptionAt(mouseX, mouseY, 3, true);
            if (option >= 0) chooseTitleOption(option, window);
        } else if (screen == screen_choose) {
            handleChooseClick();
        } else if (screen == screen_play) {
            handleGameClick();
        } else if (screen == screen_pause) {
            int option = findMenuOptionAt(mouseX, mouseY, pause_optionCount, false);
            if (option >= 0) choosePauseOption(option, window);
        } else if (screen == screen_help) {
            screen = screen_play;
        } else if (screen == screen_end && endClock > 2.f) {
            screen = screen_title;
        }
        return;
    }
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        sf::Keyboard::Key code = key->code;
        if (screen == screen_title) {
            if (code == sf::Keyboard::Key::Num1 || code == sf::Keyboard::Key::Numpad1) chooseTitleOption(0, window);
            else if (code == sf::Keyboard::Key::Num2 || code == sf::Keyboard::Key::Numpad2) chooseTitleOption(1, window);
            else if (code == sf::Keyboard::Key::Num3 || code == sf::Keyboard::Key::Numpad3 ||
                     code == sf::Keyboard::Key::Escape) chooseTitleOption(2, window);
            else if (code == sf::Keyboard::Key::M) toggleMusic();
        } else if (screen == screen_choose) {
            if (code == sf::Keyboard::Key::Escape) screen = screen_title;
        } else if (screen == screen_play) {
            if (commandOpen) handleCommandBoxKey(code);
            else handleGameKey(code);
        } else if (screen == screen_pause) {
            if (code == sf::Keyboard::Key::Escape || code == sf::Keyboard::Key::Num1) choosePauseOption(0, window);
            else if (code == sf::Keyboard::Key::Num2) choosePauseOption(1, window);
            else if (code == sf::Keyboard::Key::Num3) choosePauseOption(2, window);
            else if (code == sf::Keyboard::Key::Num4) choosePauseOption(3, window);
        } else if (screen == screen_help) {
            screen = screen_play;
        } else if (screen == screen_end) {
            if (code == sf::Keyboard::Key::Enter && endClock > 2.f) {
                screen = screen_title;
                hoveredOption = -1;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Per-frame update and drawing
// ---------------------------------------------------------------------------
static void updateGame(float dt) {
    updateAnimations(dt);
    if (screen == screen_end) endClock += dt;
    // the game is over: wait until the last walk has finished, then end it
    if (gameOverPending && screen == screen_play && !isMoveAnimating()) {
        gameOverPending = false;
        endWon = objectives[OBJ_MISSION_WON];
        if (endWon) {
            playSound(snd_win);
        } else {
            playDeathAnimation();
            playSound(snd_lose);
        }
        endSession(true);
        summaryWritten = true;
        endClock = 0.f;
        screen = screen_end;
    }
}

static void buildTooltip(char* tooltip, int size) {
    tooltip[0] = '\0';
    if (screen != screen_play || commandOpen) return;
    int slot = findInventorySlotAt(mouseX, mouseY);
    if (slot >= 0 && slot < inventoryCount) {
        copyString(tooltip, getEntityName(inventory[slot]), size);
        if (inventory[slot] == ENT_CABINET_TRAIN_KEY) copyString(tooltip, "Train Key", size);
        appendString(tooltip, " - click to use", size);
        return;
    }
    int item = findItemAt(mouseX, mouseY, playerFloor, playerRoom, roomEntities, entityCounts);
    if (item >= 0) {
        char symbol = roomEntities[playerFloor - 1][playerRoom - 1][item];
        copyString(tooltip, getEntityName(symbol), size);
        switch (symbol) {
            case ENT_CLUE_4:
            case ENT_CLUE_2:
            case ENT_CLUE_7:            appendString(tooltip, " - click to inspect", size); break;
            case ENT_CAT:               appendString(tooltip, " - click to use the Cat Carrier", size); break;
            case ENT_PASSENGER:         appendString(tooltip, " - click to use the Medical Kit", size); break;
            case ENT_CONTROL_PANEL:     appendString(tooltip, " - click to install the Fuse", size); break;
            case ENT_CABINET_TRAIN_KEY:
                if (objectives[OBJ_CABINET_UNLOCKED]) appendString(tooltip, " - click to take the Train Key", size);
                else appendString(tooltip, " - click to enter the code", size);
                break;
            default:                    appendString(tooltip, " - click to pick up", size); break;
        }
        return;
    }
    int floor = 0;
    int room = 0;
    if (findLiftTwoFloorAt(mouseX, mouseY, floor)) {
        copyString(tooltip, "Lift 2 - click to ride to F", size);
        appendInt(tooltip, floor, size);
        appendString(tooltip, "-R", size);
        appendInt(tooltip, ROOMS_PER_FLOOR, size);
        return;
    }
    if (findRoomAt(mouseX, mouseY, floor, room)) {
        copyString(tooltip, "F", size);
        appendInt(tooltip, floor, size);
        appendString(tooltip, "-R", size);
        appendInt(tooltip, room, size);
        appendString(tooltip, "  ", size);
        appendString(tooltip, getRoomName(floor, room), size);
    }
}

static void drawFrame(sf::RenderWindow& window) {
    window.clear(sf::Color(8, 8, 16));
    if (screen == screen_title) {
        window.setView(window.getDefaultView());
        drawTitleScreen(window, hoveredOption, titleMessage);
        window.display();
        return;
    }
    bool choosing = (screen == screen_choose);
    int hoverFloor = 0;
    int hoverRoom = 0;
    if (choosing) findRoomAt(mouseX, mouseY, hoverFloor, hoverRoom);
    int hoverItem = -1;
    if (screen == screen_play) hoverItem = findItemAt(mouseX, mouseY, playerFloor, playerRoom, roomEntities, entityCounts);
    // the lit room is the one the player is drawn in (it changes half-way through a walk)
    int litFloor = playerFloor;
    int litRoom = playerRoom;
    if (isMoveAnimating()) {
        hoverItem = -1;
        if (isPlayerHidden() || !findRoomAt(getPlayerDrawX(), getPlayerDrawY() - 20.f, litFloor, litRoom)) {
            litFloor = 0;
            litRoom = 0;
        }
    }

    // the building shakes sideways after a rejected command
    sf::View view = window.getDefaultView();
    view.move({ -getShakeOffset(), 0.f });
    window.setView(view);
    drawBuilding(window, litFloor, litRoom, timeLeft, objectives, horizontalConn, roomEntities, entityCounts,
                 choosing, hoverFloor, hoverRoom, hoverItem);
    drawCharacters(window, choosing);
    window.setView(window.getDefaultView());

    int hoverSlot = -1;
    if (screen == screen_play) hoverSlot = findInventorySlotAt(mouseX, mouseY);
    drawPanel(window, playerFloor, playerRoom, energy, timeLeft, score, inventory, inventoryCount, objectives,
              emergencyTripsLeft, commandOpen, commandText, hoverSlot, choosing);
    drawEffects(window);

    if (choosing) {
        drawRect(window, (float)rooms_left, 8.f, (float)(room_width * ROOMS_PER_FLOOR), 36.f,
                 sf::Color(18, 20, 34, 230), sf::Color(250, 210, 90), 2.f);
        drawText(window, font_text, "Click the room where you want to start  (Esc: back)", 18,
                 (float)rooms_left + 16.f, 14.f, sf::Color(250, 210, 90), 0.f);
    }
    char tooltip[128];
    buildTooltip(tooltip, 128);
    if (tooltip[0] != '\0') drawTooltip(window, tooltip, mouseX + 16.f, mouseY + 18.f);

    if (screen == screen_pause) {
        drawMenuBox(window, "PAUSED", pause_options, pause_optionCount, hoveredOption,
                    "Saved games go to out/savegame.txt");
    } else if (screen == screen_help) {
        drawHelpScreen(window);
    } else if (screen == screen_end) {
        drawEndScreen(window, endWon, score, energy, timeLeft, objectives, endClock, summaryWritten);
    }
    window.display();
}

int main() {
    sf::RenderWindow window(sf::VideoMode({ (unsigned int)window_width, (unsigned int)window_height }),
                            "The Last Train", sf::Style::Titlebar | sf::Style::Close);
    window.setFramerateLimit(60);
    window.setKeyRepeatEnabled(false);

    if (!loadGuiAssets()) {
        cerr << "Run the game from the project folder (the one that contains assets/ and data/).\n";
        freeGuiAssets();
        return 1;
    }
    startMusic();
    resetAnimations(1, 1);

    sf::Clock frameClock;
    while (window.isOpen()) {
        while (const optional<sf::Event> event = window.pollEvent()) {
            handleEvent(*event, window);
            if (!window.isOpen()) break;
        }
        if (!window.isOpen()) break;
        updateGame(frameClock.restart().asSeconds());
        drawFrame(window);
    }

    if (sessionActive) endSession(false);
    freeGuiAssets();
    return 0;
}
