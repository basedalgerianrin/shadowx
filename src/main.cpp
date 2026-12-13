#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/settings.h"
#include "win/app.h"
#include "win/keyboard.h"
#include "win/looks.h"

namespace {

int readCommand(Keyboard& kb) {
    proto::Report reply{};
    if (!kb.query(proto::getLedPacket(), reply)) {
        std::printf("read failed\n");
        return 1;
    }
    std::printf("mode %d  speed %d  brightness %d  option %d  flags %d  colour %d,%d,%d\n", reply[1],
                reply[2], reply[3], reply[4] >> 4, reply[4] & 0x0F, reply[5], reply[6], reply[7]);
    if (!ensureBackup(kb)) {
        std::printf("could not save backup.bin\n");
        return 1;
    }
    return 0;
}

int restoreCommand(Keyboard& kb) {
    FILE* in = nullptr;
    proto::Report saved{};
    if (_wfopen_s(&in, (dataDir() + L"backup.bin").c_str(), L"rb") != 0 || !in) {
        std::printf("no backup.bin\n");
        return 1;
    }
    bool ok = std::fread(saved.data(), 1, saved.size(), in) == saved.size();
    std::fclose(in);
    if (!ok || !kb.send(proto::restorePacket(saved))) return 1;
    std::printf("restored\n");
    return 0;
}

int setCommand(Keyboard& kb, const std::vector<std::string>& args) {
    const std::string what = args.size() > 1 ? args[1] : "";
    bool ok = false;
    if (what == "idle") ok = showIdle(kb);
    else if (what == "typing") ok = showTyping(kb);
    else if (what == "game" && args.size() > 2) {
        for (const Game& game : loadGames()) {
            if (game.name == args[2]) ok = showGame(kb, game);
        }
    }
    std::printf(ok ? "set\n" : "failed (set idle | typing | game \"Name\")\n");
    return ok ? 0 : 1;
}

// Selects a music mode and feeds it a moving test pattern for 10 seconds.
int levelsCommand(Keyboard& kb, const std::vector<std::string>& args) {
    proto::Led led = settings::kMusic;
    if (args.size() > 1) led.mode = static_cast<uint8_t>(std::atoi(args[1].c_str()));
    if (led.mode != 20 && led.mode != 22) {
        std::printf("levels 20 | 22\n");
        return 1;
    }
    if (!kb.setLed(led)) return 1;
    for (int tick = 0; tick < 330; ++tick) {
        proto::Levels32 levels{};
        for (int i = 0; i < 32; ++i) {
            int step = (i + tick / 3) % 12;
            levels[i] = static_cast<uint8_t>(step <= 6 ? step : 12 - step);
        }
        if (!kb.sendLevels(levels)) return 1;
        Sleep(30);
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    bool dryRun = false;
    if (!args.empty() && args[0] == "--dry-run") {
        dryRun = true;
        args.erase(args.begin());
    }
    const std::string command = args.empty() ? "" : args[0];

    if (command == "run") return runApp(dryRun);
    if (command == "stop") return stopApp();

    Keyboard kb(dryRun);
    if (command == "read" || command == "restore" || command == "set" || command == "levels") {
        if (!kb.open()) {
            std::printf("keyboard not found (wired? EPOMAKER Driver closed?)\n");
            return 1;
        }
        if (command == "read") return readCommand(kb);
        if (command == "restore") return restoreCommand(kb);
        if (!ensureBackup(kb)) {
            std::printf("could not save backup.bin, not writing\n");
            return 1;
        }
        return command == "set" ? setCommand(kb, args) : levelsCommand(kb, args);
    }
    std::printf("usage: shadowx [--dry-run] run | stop | read | restore | set <look> | levels <mode>\n");
    return 2;
}
