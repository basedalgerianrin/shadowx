#pragma once
#include <string>
#include <vector>

struct Game {
    std::string name;
    std::string exe;        // lower case
    std::vector<int> keys;  // keyboard matrix slots to light red
};

// Lines are "name | exe | key key key". '#' starts a comment line.
bool parseGames(const std::string& text, std::vector<Game>& out, std::string& error);
