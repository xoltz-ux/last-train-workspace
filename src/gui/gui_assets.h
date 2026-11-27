#ifndef GUI_ASSETS_H
#define GUI_ASSETS_H

#include <SFML/Graphics.hpp>

// Every picture, font and sound is loaded once at start-up into arrays and
// looked up by these index numbers.

// Textures
const int tex_player    = 0;   // soldier (the passenger): rows idle, walk, hurt, death (32x30 frames)
const int tex_cat       = 1;   // 4 frames of 56x52
const int tex_elevator  = 2;   // 7 frames of 32x48 (doors closed -> open)
const int tex_train     = 3;   // 2 frames of 160x32
const int tex_icons     = 4;   // one row of 32x32 icons (see icon_ numbers)
const int tex_interior  = 5;   // walls, floors and furniture
const int tex_skyNight  = 6;
const int tex_skyTitle  = 7;
const int tex_knight    = 8;   // player: rows idle, run, hurt, death, climb, jump (72x56 frames)
const int tex_count     = 9;

// Icons inside tex_icons (column number)
const int icon_masterKey     = 0;
const int icon_energyPack    = 1;
const int icon_toolkit       = 2;
const int icon_clueNote      = 3;
const int icon_fuse          = 4;
const int icon_controlPanel  = 5;
const int icon_liftPass      = 6;
const int icon_medicalKit    = 7;
const int icon_emergencyCard = 8;
const int icon_cabinet       = 9;
const int icon_trainKey      = 10;
const int icon_catCarrier    = 11;
const int icon_token         = 12;
const int icon_star          = 13;
const int icon_lightning     = 14;
const int icon_save          = 15;
const int icon_heart         = 16;
const int icon_clock         = 17;
const int icon_padlock       = 18;

// Fonts
const int font_text  = 0;      // Pixelify Sans: normal text
const int font_title = 1;      // Silkscreen: headings
const int font_count = 2;

// Sound effects
const int snd_step1   = 0;
const int snd_step2   = 1;
const int snd_door    = 2;
const int snd_window  = 3;
const int snd_lift    = 4;
const int snd_ding    = 5;
const int snd_pickup  = 6;
const int snd_powerup = 7;
const int snd_page    = 8;
const int snd_keys    = 9;
const int snd_unlock  = 10;
const int snd_panel   = 11;
const int snd_reject  = 12;
const int snd_bell    = 13;
const int snd_heart   = 14;
const int snd_whistle = 15;
const int snd_win     = 16;
const int snd_lose    = 17;
const int snd_tick    = 18;
const int snd_select  = 19;
const int snd_save    = 20;
const int snd_hurt    = 21;
const int snd_count   = 22;

// Loads everything from the assets/ folder. Returns false (after printing
// which file is missing) if a picture or font cannot be loaded.
// Missing sounds or music only print a warning: the game still runs silently.
bool loadGuiAssets();

// Releases everything loadGuiAssets created (call before the program ends).
void freeGuiAssets();

const sf::Texture& guiTexture(int textureId);
const sf::Font& guiFont(int fontId);

void playSound(int soundId);
void startMusic();
void toggleMusic();
bool isMusicOn();

#endif // GUI_ASSETS_H
