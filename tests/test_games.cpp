#include "../src/core/games.h"
#include "check.h"

void testGames() {
    std::vector<Game> games;
    std::string error;

    CHECK(parseGames("# comment\n\nElden Ring | EldenRing.exe | 3\r\n", games, error));
    CHECK(games.size() == 1);
    CHECK(games[0].name == "Elden Ring");
    CHECK(games[0].exe == "eldenring.exe");
    CHECK(games[0].slot == 3);

    CHECK(!parseGames("Bad | x.exe | 4", games, error));
    CHECK(error.find("slot") != std::string::npos);
    CHECK(!parseGames("Bad | x.exe | W A S D", games, error));
    CHECK(!parseGames("no separators", games, error));
    CHECK(error.find("line 1") != std::string::npos);
}
