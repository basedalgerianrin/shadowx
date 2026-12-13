#include "check.h"

int g_failures = 0;
void testProtocol();
void testGames();

int main() {
    testProtocol();
    testGames();
    std::printf(g_failures ? "%d FAILED\n" : "all tests passed\n", g_failures);
    return g_failures ? 1 : 0;
}
