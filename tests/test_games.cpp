#include "../src/core/games.h"
#include "check.h"

void testGames() {
    std::vector<Game> games;
    std::string error;

    CHECK(parseGames("# comment\n\nElden Ring | EldenRing.exe | W a Space 1 Shift\r\n", games, error));
    CHECK(games.size() == 1);
    CHECK(games[0].name == "Elden Ring");
    CHECK(games[0].exe == "eldenring.exe");
    CHECK((games[0].keys == std::vector<int>{14, 9, 41, 7, 4}));

    CHECK(!parseGames("Bad | x.exe | W Hyper", games, error));
    CHECK(error.find("Hyper") != std::string::npos);
    CHECK(!parseGames("no separators", games, error));
    CHECK(error.find("line 1") != std::string::npos);
}
