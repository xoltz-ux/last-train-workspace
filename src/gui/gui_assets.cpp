#include "gui_assets.h"
#include <SFML/Audio.hpp>
#include <iostream>

using namespace std;

// All SFML objects are created with new and deleted in freeGuiAssets(), so they
// are released while the window and audio device still exist.

static const char* const texture_files[tex_count] = {
    "assets/sprites/player.png", "assets/sprites/cat.png", "assets/sprites/elevator.png",
    "assets/sprites/train.png", "assets/sprites/icons.png", "assets/tiles/interior.png",
    "assets/backgrounds/sky_night.png", "assets/backgrounds/sky_title.png", "assets/sprites/knight.png"
};
static const char* const font_files[font_count] = {
    "assets/fonts/PixelifySans-Medium.ttf", "assets/fonts/Silkscreen-Regular.ttf"
};
static const char* const sound_files[snd_count] = {
    "assets/sounds/step1.wav", "assets/sounds/step2.wav", "assets/sounds/door.wav",
    "assets/sounds/window.wav", "assets/sounds/lift.wav", "assets/sounds/ding.wav",
    "assets/sounds/pickup.wav", "assets/sounds/powerup.wav", "assets/sounds/page.wav",
    "assets/sounds/keys.wav", "assets/sounds/unlock.wav", "assets/sounds/panel.wav",
    "assets/sounds/reject.wav", "assets/sounds/bell.wav", "assets/sounds/heart.wav",
    "assets/sounds/whistle.wav", "assets/sounds/win.wav", "assets/sounds/lose.wav",
    "assets/sounds/tick.wav", "assets/sounds/select.wav", "assets/sounds/save.wav",
    "assets/sounds/hurt.wav"
};
// Volume of each sound (0-100), so quiet and loud recordings sound even.
static const float sound_volumes[snd_count] = {
    35, 35, 60, 55, 45, 50, 55, 55, 70, 60, 70, 55, 50, 60, 60, 55, 70, 70, 60, 45, 55, 55
};
static const char* const music_file = "assets/music/theme.ogg";

static sf::Texture* textures[tex_count] = { nullptr };
static sf::Font* fonts[font_count] = { nullptr };
static sf::SoundBuffer* soundBuffers[snd_count] = { nullptr };
static sf::Sound* soundPlayers[snd_count] = { nullptr };
static sf::Music* music = nullptr;
static bool musicOn = true;

bool loadGuiAssets() {
    bool allLoaded = true;
    for (int i = 0; i < tex_count; i++) {
        textures[i] = new sf::Texture();
        if (!textures[i]->loadFromFile(texture_files[i])) {
            cerr << "Missing picture: " << texture_files[i] << "\n";
            allLoaded = false;
        }
        textures[i]->setSmooth(false);   // keep pixel art sharp
    }
    for (int i = 0; i < font_count; i++) {
        fonts[i] = new sf::Font();
        if (!fonts[i]->openFromFile(font_files[i])) {
            cerr << "Missing font: " << font_files[i] << "\n";
            allLoaded = false;
        }
        fonts[i]->setSmooth(false);
    }
    for (int i = 0; i < snd_count; i++) {
        soundBuffers[i] = new sf::SoundBuffer();
        if (soundBuffers[i]->loadFromFile(sound_files[i])) {
            soundPlayers[i] = new sf::Sound(*soundBuffers[i]);
            soundPlayers[i]->setVolume(sound_volumes[i]);
        } else {
            cerr << "Warning: missing sound " << sound_files[i] << "\n";
        }
    }
    music = new sf::Music();
    if (music->openFromFile(music_file)) {
        music->setLooping(true);
        music->setVolume(30);
    } else {
        cerr << "Warning: missing music " << music_file << "\n";
        delete music;
        music = nullptr;
    }
    return allLoaded;
}

void freeGuiAssets() {
    if (music != nullptr) {
        music->stop();
        delete music;
        music = nullptr;
    }
    for (int i = 0; i < snd_count; i++) {
        delete soundPlayers[i];      // delete on nullptr does nothing
        soundPlayers[i] = nullptr;
        delete soundBuffers[i];
        soundBuffers[i] = nullptr;
    }
    for (int i = 0; i < font_count; i++) {
        delete fonts[i];
        fonts[i] = nullptr;
    }
    for (int i = 0; i < tex_count; i++) {
        delete textures[i];
        textures[i] = nullptr;
    }
}

const sf::Texture& guiTexture(int textureId) {
    return *textures[textureId];
}

const sf::Font& guiFont(int fontId) {
    return *fonts[fontId];
}

void playSound(int soundId) {
    if (soundId < 0 || soundId >= snd_count) return;
    if (soundPlayers[soundId] != nullptr) soundPlayers[soundId]->play();
}

void startMusic() {
    if (music != nullptr && musicOn && music->getStatus() != sf::SoundSource::Status::Playing) {
        music->play();
    }
}

void toggleMusic() {
    musicOn = !musicOn;
    if (music == nullptr) return;
    if (musicOn) music->play();
    else music->pause();
}

bool isMusicOn() {
    return musicOn;
}
