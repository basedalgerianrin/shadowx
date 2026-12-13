#include "check.h"

int g_failures = 0;
void testProtocol();
void testGames();
void testState();
void testLevels();

int main() {
    testProtocol();
    testGames();
    testState();
    testLevels();
    std::printf(g_failures ? "%d FAILED\n" : "all tests passed\n", g_failures);
    return g_failures ? 1 : 0;
}
