#include "looks.h"

#include <cstdio>
#include <string>

#include "../core/settings.h"

bool showIdle(Keyboard& kb) { return kb.setLed(settings::kIdle); }
bool showTyping(Keyboard& kb) { return kb.setLed(settings::kTyping); }
bool showMusic(Keyboard& kb) { return kb.setLed(settings::kMusic); }

bool showGame(Keyboard& kb, const Game& game) {
    proto::Picture picture =
        proto::gamePicture(game.keys, settings::kGameKeyColour, settings::kGameRestColour);

    // lastpic.bin remembers what is stored on the keyboard, so we rewrite flash only on change.
    const std::wstring file = dataDir() + L"lastpic.bin";
    proto::Picture last{};
    bool same = false;
    FILE* f = nullptr;
    if (_wfopen_s(&f, file.c_str(), L"rb") == 0 && f) {
        same = std::fread(last.data(), 1, last.size(), f) == last.size() && last == picture;
        std::fclose(f);
    }
    if (!same) {
        if (!kb.setPicture(picture)) return false;
        if (!kb.dryRun() && _wfopen_s(&f, file.c_str(), L"wb") == 0 && f) {
            std::fwrite(picture.data(), 1, picture.size(), f);
            std::fclose(f);
        }
    }
    return kb.setLed(settings::kPicture);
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
