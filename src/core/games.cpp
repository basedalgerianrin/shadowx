#include "games.h"

#include <cctype>
#include <map>
#include <sstream>

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s) {
    size_t first = s.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    size_t last = s.find_last_not_of(" \t\r");
    return s.substr(first, last - first + 1);
}

// Key name -> Shadow-X matrix slot (column * 6 + row).
const std::map<std::string, int>& keySlots() {
    static const std::map<std::string, int> slots = {
        {"esc", 1},    {"tab", 2},     {"caps", 3},    {"shift", 4},   {"ctrl", 5},    {"1", 7},
        {"q", 8},      {"a", 9},       {"2", 13},      {"w", 14},      {"s", 15},      {"z", 16},
        {"win", 17},   {"3", 19},      {"e", 20},      {"d", 21},      {"x", 22},      {"alt", 23},
        {"4", 25},     {"r", 26},      {"f", 27},      {"c", 28},      {"5", 31},      {"t", 32},
        {"g", 33},     {"v", 34},      {"6", 37},      {"y", 38},      {"h", 39},      {"b", 40},
        {"space", 41}, {"7", 43},      {"u", 44},      {"j", 45},      {"n", 46},      {"8", 49},
        {"i", 50},     {"k", 51},      {"m", 52},      {"9", 55},      {"o", 56},      {"l", 57},
        {",", 58},     {"ralt", 59},   {"0", 61},      {"p", 62},      {";", 63},      {".", 64},
        {"fn", 65},    {"-", 67},      {"[", 68},      {"'", 69},      {"/", 70},      {"menu", 71},
        {"=", 73},     {"]", 74},      {"rshift", 76}, {"rctrl", 77},  {"backspace", 79},
        {"\\", 80},    {"enter", 81},  {"left", 83},   {"insert", 85}, {"delete", 86},
        {"up", 88},    {"down", 89},   {"home", 91},   {"end", 92},    {"pagedown", 93},
        {"right", 95}};
    return slots;
}

}  // namespace

bool parseGames(const std::string& text, std::vector<Game>& out, std::string& error) {
    out.clear();
    std::istringstream lines(text);
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        size_t first = line.find('|');
        size_t second = first == std::string::npos ? first : line.find('|', first + 1);
        if (second == std::string::npos) {
            error = "line " + std::to_string(number) + ": expected name | exe | keys";
            return false;
        }
        Game game;
        game.name = trim(line.substr(0, first));
        game.exe = lower(trim(line.substr(first + 1, second - first - 1)));
        std::istringstream keys(line.substr(second + 1));
        std::string key;
        while (keys >> key) {
            auto slot = keySlots().find(lower(key));
            if (slot == keySlots().end()) {
                error = "line " + std::to_string(number) + ": unknown key " + key;
                return false;
            }
            game.keys.push_back(slot->second);
        }
        out.push_back(game);
    }
    return true;
}
