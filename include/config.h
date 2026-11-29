#ifndef CONFIG_H
#define CONFIG_H

// Facility & Grid Constants
const int NUM_FLOORS = 5;
const int ROOMS_PER_FLOOR = 4;
const int TOTAL_ROOMS = 20;

//  Resource Pools: Energy and Time are clamped to 0..100 (brief, section 4).
//  From F1-R1 even the shortest full victory spends 87 Time, so Time starts
//  at 100 instead of the brief's 50.

// The starting values are read from data/initial-state.txt at run time;
// these constants are the caps and the fall-back defaults.
const int MAX_ENERGY = 100;
const int MAX_TIME = 100;               // changed by us: the skeleton had 50
const int INITIAL_ENERGY = 100;
const int INITIAL_TIME = 100;           // changed by us: the skeleton had 50
const int INITIAL_SCORE = 0;

// --- Inventory & Array Capacities ---
const int MAX_INVENTORY_CAPACITY = 10;
const int MAX_ENTITIES_PER_ROOM = 5;
const int MAX_NAME_LEN = 32;
const int MAX_LINE_LEN = 256;
const int auditLine_maxLen = 400;       // added by us

// --- Resource Action Costs ---
const int COST_MOVE_ORDINARY_ENERGY = -2;
const int COST_MOVE_ORDINARY_TIME   = -1;

const int COST_MOVE_WINDOW_ENERGY   = -3;
const int COST_MOVE_WINDOW_TIME     = -2;

const int COST_MOVE_LIFT_ENERGY     = -4;
const int COST_MOVE_LIFT_TIME       = -3;

const int COST_INSPECT_ENERGY       = -1;
const int COST_INSPECT_TIME         = -1;

const int COST_ITEM_PICKUP_ENERGY   = -1;
const int COST_ITEM_PICKUP_TIME     = -1;

const int COST_ITEM_USE_ENERGY      = -1;
const int COST_ITEM_USE_TIME        = -1;

// --- Resource Item Bonuses ---
const int BONUS_ENERGY_PACK         = 25;
const int BONUS_EMERGENCY_TOOLKIT   = 15;
const int BONUS_OBSERVATION_TOKEN   = 15;

// --- Score Awards ---
const int SCORE_KEY_COLLECT         = 10;
const int SCORE_CLUE_FOUND          = 10;
const int SCORE_CABINET_UNLOCK      = 30;
const int SCORE_TRAIN_KEY           = 10;
const int SCORE_RESCUE_PASSENGER    = 100;
const int SCORE_SECURE_CAT          = 100;
const int SCORE_INSTALL_FUSE        = 20;
const int SCORE_LIFT_PASS           = 20;
const int SCORE_PREPARE_TRAIN       = 100;
const int SCORE_MISSION_VICTORY     = 100;

// ===========================================================================
//  ADDED BY US: everything below this line is not in the skeleton.
//  The declarations above it are the skeleton's originals.
// ===========================================================================
const int score_max                 = 520;

// --- Puzzle Rules (from the project brief) ---
const int energyPack_count = 2;       // one ')' on the map stands for two packs
const int emergencyCard_trips   = 3;       // Lift 2 trips granted by the Emergency Access Card
const char cabinet_secretCode[]   = "427";   // clue digits in the order they are listed

//  Fixed Locations (floor, room) from the Entity Manifest 
const int masterKey_floor = 1;  const int masterKey_room = 2;

const int fuse_floor  = 3;  const int fuse_room       = 2;

const int cat_floor        = 3;  const int cat_room        = 3;

const int controlPanel_floor      = 3;  const int controlPanel_room = 4;

const int passenger_floor  = 4;  const int passenger_room  = 1;

const int accessCard_floor       = 4;  const int accessCard_room       = 2;

const int cabinet_floor    = 5;  const int cabinet_room    = 1;

const int trainPlatform_floor      = 5;  const int trainPlatform_room      = 2;

// --- Relative File Paths ---
const char* const buildingFile_path = "./data/building.txt";
const char* const saveFile_path     = "./out/savegame.txt";
const char* const summaryFile_path  = "./out/game_summary.txt";

#endif // CONFIG_H
