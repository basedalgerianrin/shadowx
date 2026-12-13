#pragma once
#include <vector>

#include "../core/games.h"
#include "keyboard.h"

// The four looks. Each returns false if the keyboard could not be written.
bool showIdle(Keyboard& kb);
bool showTyping(Keyboard& kb);
bool showMusic(Keyboard& kb);
bool showGame(Keyboard& kb, const Game& game);

std::vector<Game> loadGames();  // reads games.txt next to the exe
