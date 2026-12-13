#include "games.h"

#include <cctype>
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
            error = "line " + std::to_string(number) + ": expected name | exe | slot";
            return false;
        }
        Game game;
        game.name = trim(line.substr(0, first));
        game.exe = lower(trim(line.substr(first + 1, second - first - 1)));
        const std::string slot = trim(line.substr(second + 1));
        if (slot != "1" && slot != "2" && slot != "3") {
            error = "line " + std::to_string(number) + ": slot must be 1, 2 or 3";
            return false;
        }
        game.slot = slot[0] - '0';
        out.push_back(game);
    }
    return true;
}
