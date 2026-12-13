#include <cmath>

#include "../src/core/levels.h"
#include "check.h"

void testLevels() {
    static LevelMaker maker;
    static std::array<float, LevelMaker::kWindow> window{};
    CHECK(maker.next(window) == proto::Levels32{});  // silence

    for (size_t i = 0; i < window.size(); ++i) {
        window[i] = static_cast<float>(std::sin(2.0 * 3.14159265358979 * 40.0 * i / window.size()));
    }
    proto::Levels32 levels = maker.next(window);
    CHECK(levels[13] == 6);  // bin 40 is bar 40 - 27
    CHECK(levels[0] == 0);
    CHECK(levels[31] == 0);
}
