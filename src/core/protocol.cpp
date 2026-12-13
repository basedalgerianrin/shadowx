#include "protocol.h"

#include <algorithm>

namespace proto {
namespace {

// The checksum byte sits right after the bytes it covers.
void addChecksum(Report& r, int position) {
    int sum = 0;
    for (int i = 0; i < position; ++i) sum += r[i];
    r[position] = static_cast<uint8_t>(0xFF - (sum & 0xFF));
}

Report command(uint8_t opcode) {
    Report r{};
    r[0] = opcode;
    addChecksum(r, 7);
    return r;
}

}  // namespace

Report ledPacket(const Led& led) {
    Report r{};
    r[0] = 0x07;
    r[1] = led.mode;
    r[2] = led.speed;
    r[3] = led.brightness;
    r[4] = static_cast<uint8_t>((led.option << 4) | led.flags);
    r[5] = led.colour.r;
    r[6] = led.colour.g;
    r[7] = led.colour.b;
    addChecksum(r, 8);
    return r;
}

Report getLedPacket() { return command(0x87); }
Report idPacket() { return command(0x8F); }

Report restorePacket(const Report& savedReply) {
    Report r{};
    r[0] = 0x07;
    std::copy(savedReply.begin() + 1, savedReply.begin() + 8, r.begin() + 1);
    addChecksum(r, 8);
    return r;
}

std::vector<Report> picturePackets(const Picture& picture) {
    constexpr size_t kPageData = 56;
    std::vector<Report> pages;
    for (size_t page = 0; page < 7; ++page) {
        Report r{};
        r[0] = 0x0C;
        r[2] = 0x80;  // length 384 = 0x0180, low byte first
        r[3] = 0x01;
        r[4] = static_cast<uint8_t>(page);
        addChecksum(r, 7);
        size_t start = page * kPageData;
        size_t count = std::min(kPageData, picture.size() - start);
        std::copy_n(picture.begin() + start, count, r.begin() + 8);
        pages.push_back(r);
    }
    return pages;
}

Report musicPacket(const Levels32& levels) {
    Report r = command(0x0D);
    std::copy(levels.begin(), levels.end(), r.begin() + 8);
    return r;
}

uint32_t parseId(const Report& reply) {
    if (reply[0] != 0x8F) return 0;
    return reply[1] | (reply[2] << 8) | (reply[3] << 16) | (static_cast<uint32_t>(reply[4]) << 24);
}

Picture gamePicture(const std::vector<int>& keySlots, Rgb keys, Rgb rest) {
    Picture p{};
    auto paint = [&p](int slot, Rgb c) {
        p[slot * 3] = c.r;
        p[slot * 3 + 1] = c.g;
        p[slot * 3 + 2] = c.b;
    };
    for (int slot = 0; slot < 128; ++slot) paint(slot, rest);
    for (int slot : keySlots) {
        if (slot >= 0 && slot < 128) paint(slot, keys);
    }
    return p;
}

}  // namespace proto
