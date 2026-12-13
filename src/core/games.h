#pragma once
#include <string>
#include <vector>

struct Game {
    std::string name;
    std::string exe;        // lower case
    int slot;         // which User Picture slot to show, 1..3
};

// Lines are "name | exe | slot". '#' starts a comment line.
bool parseGames(const std::string& text, std::vector<Game>& out, std::string& error);
