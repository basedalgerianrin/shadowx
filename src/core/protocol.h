#pragma once
#include <array>
#include <cstdint>
#include <vector>

// Bytes the keyboard understands. No Windows code here.
namespace proto {

using Report = std::array<uint8_t, 64>;
using Picture = std::array<uint8_t, 384>;  // 128 key slots x R,G,B
using Levels32 = std::array<uint8_t, 32>;  // music bars, each 0..6

struct Rgb {
    uint8_t r, g, b;
};

struct Led {
    uint8_t mode;
    uint8_t speed;       // 1 fastest .. 5 slowest
    uint8_t brightness;  // 0..4
    uint8_t option;      // direction or pattern, depends on mode
    uint8_t flags;       // 7 fixed colour, 4 fixed colour in music modes
    Rgb colour;
};

Report ledPacket(const Led& led);
Report getLedPacket();
Report idPacket();
Report restorePacket(const Report& savedReply);
std::vector<Report> picturePackets(const Picture& picture);
Report musicPacket(const Levels32& levels);
uint32_t parseId(const Report& reply);  // 0 if not an identify reply
Picture gamePicture(const std::vector<int>& keySlots, Rgb keys, Rgb rest);

}  // namespace proto
