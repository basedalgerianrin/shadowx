#include <cstdio>
#include <string>
#include <vector>

#include "win/keyboard.h"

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

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    bool dryRun = false;
    if (!args.empty() && args[0] == "--dry-run") {
        dryRun = true;
        args.erase(args.begin());
    }
    const std::string command = args.empty() ? "" : args[0];

    Keyboard kb(dryRun);
    if (command == "read" || command == "restore") {
        if (!kb.open()) {
            std::printf("keyboard not found (wired? EPOMAKER Driver closed?)\n");
            return 1;
        }
        return command == "read" ? readCommand(kb) : restoreCommand(kb);
    }
    std::printf("usage: shadowx [--dry-run] read | restore\n");
    return 2;
}
