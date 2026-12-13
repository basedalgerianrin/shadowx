#include "../src/core/protocol.h"
#include "check.h"

void testProtocol() {
    using namespace proto;

    Report led = ledPacket({11, 3, 4, 0, 7, {70, 25, 100}});
    CHECK(led[0] == 0x07 && led[1] == 11 && led[2] == 3 && led[3] == 4 && led[4] == 0x07);
    CHECK(led[5] == 70 && led[6] == 25 && led[7] == 100);
    CHECK(led[8] == 0xFF - ((0x07 + 11 + 3 + 4 + 7 + 70 + 25 + 100) & 0xFF));

    CHECK(getLedPacket()[0] == 0x87 && getLedPacket()[7] == 0xFF - 0x87);
    CHECK(idPacket()[0] == 0x8F && idPacket()[7] == 0xFF - 0x8F);

    Report idReply{};
    idReply[0] = 0x8F;
    idReply[1] = 0xAA;
    idReply[2] = 0x03;
    CHECK(parseId(idReply) == 938);
    CHECK(parseId(Report{}) == 0);

    Levels32 levels{};
    levels[0] = 6;
    levels[31] = 1;
    Report music = musicPacket(levels);
    CHECK(music[0] == 0x0D && music[7] == 0xF2 && music[8] == 6 && music[39] == 1 && music[40] == 0);

    Picture pic = gamePicture({1, 14}, {255, 0, 0}, {40, 40, 40});
    CHECK(pic[0] == 40 && pic[1] == 40 && pic[2] == 40);
    CHECK(pic[3] == 255 && pic[4] == 0 && pic[5] == 0);
    CHECK(pic[14 * 3] == 255 && pic[383] == 40);

    auto pages = picturePackets(pic);
    CHECK(pages.size() == 7);
    CHECK(pages[2][0] == 0x0C && pages[2][2] == 0x80 && pages[2][3] == 0x01 && pages[2][4] == 2);
    CHECK(pages[0][8 + 3] == 255);
    CHECK(pages[6][8] == pic[6 * 56]);

    Report saved{};
    saved[0] = 0x87;
    for (int i = 1; i < 8; ++i) saved[i] = static_cast<uint8_t>(i);
    Report back = restorePacket(saved);
    CHECK(back[0] == 0x07 && back[1] == 1 && back[7] == 7);
    CHECK(back[8] == 0xFF - (0x07 + 28));
}
