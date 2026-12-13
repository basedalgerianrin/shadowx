#include "looks.h"

#include <cstdio>
#include <string>

#include "../core/settings.h"

bool showIdle(Keyboard& kb) { return kb.setLed(settings::kIdle); }
bool showTyping(Keyboard& kb) { return kb.setLed(settings::kTyping); }
bool showMusic(Keyboard& kb) { return kb.setLed(settings::kMusic); }

// The pictures are drawn and saved in the EPOMAKER app; we only choose which one shows.
// Uploading them from here factory-reset the keyboard, so we never do.
bool showGame(Keyboard& kb, const Game& game) {
    proto::Led led = settings::kPicture;
    led.option = static_cast<uint8_t>(game.slot - 1);
    return kb.setLed(led);
}

std::vector<Game> loadGames() {
    std::vector<Game> games;
    FILE* f = nullptr;
    if (_wfopen_s(&f, (dataDir() + L"games.txt").c_str(), L"rb") != 0 || !f) {
        std::printf("games.txt not found\n");
        return games;
    }
    std::string text;
    char buffer[4096];
    for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0;) text.append(buffer, n);
    std::fclose(f);

    std::string error;
    if (!parseGames(text, games, error)) {
        std::printf("games.txt %s\n", error.c_str());
        games.clear();
    }
    return games;
}
