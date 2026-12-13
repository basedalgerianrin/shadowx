# Shadow-X Lighting Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A small Windows program that switches the Shadow-X's built-in lighting between idle, typing, music and game looks.

**Architecture:** Pure logic (`src/core`: packets, state, games file, music levels) is separate from Windows code (`src/win`: keyboard HID, detection, audio, run loop), so the logic is tested without a keyboard. The program talks to the keyboard directly over HID; the EPOMAKER Driver stays closed.

**Tech Stack:** C++17, MSVC 14.41 (Visual Studio 2022 Community, SDK 10.0.22621), Windows APIs only (HID, SetupAPI, Raw Input, WASAPI, Tool Help). One `build.bat`, no CMake, no third-party libraries.

## Global Constraints

- Spec: `docs/superpowers/specs/2026-12-13-shadowx-lighting-design.md`.
- Keyboard: USB `3151:4015`, usage page `0xFFFF`, usage `2`, 64-byte feature reports, device id `938`. Never write to a device that does not answer id 938.
- Starting colours: idle (70, 25, 100); ripple and music (165, 60, 255). Game keys red (255, 0, 0); others dim white (40, 40, 40).
- State priority: Game > Music > Typing > Idle. Typing ends after 30 s with no key. Music ends after 5 s paused or stopped.
- Lighting settings are written only when the state changes. A game picture is uploaded only if it differs from the last one.
- Key detection never records which key. It is off while a game runs.
- On unplug: wait, reconnect, reapply. On exit: set the idle look.
- Source lives in WSL at `~/shadowx`; builds go to `%LOCALAPPDATA%\ShadowX` on Windows.
- Commits are local (this repo has no remote). End each message with `Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>`.
- Explain each task's code to the user before moving to the next (the user must understand all of it).

## Protocol facts used

| Packet | Bytes | Checksum | Source |
|---|---|---|---|
| Set lighting | `07 mode speed brightness (option<<4)\|flags R G B ck` | byte 8 = 0xFF − sum(0..7) | sharkfin PROTOCOL.md, app `setLightSetting` |
| Read lighting | `87`, reply echoes `87 mode speed brightness flags R G B` | byte 7 = 0xFF − sum(0..6) | sharkfin |
| Identify | `8F`, reply `8F id(u32 LE)` | byte 7 | sharkfin |
| Per-key picture | `0C 00 80 01 page 00 00 ck` + 56 data bytes, 7 pages, 128 × RGB | byte 7 | sharkfin `userpic_write_packet` |
| Music levels | `0D 00 00 00 00 00 00 F2` + 32 levels (0..6) | byte 7 | app `setMusicFollow` |

Modes: 5 ripple, 11 Caispring Surging (app `LightKaleidoscope`, option 0 out / 1 in), 13 per-key picture, 22 or 20 music (Task 3 decides which). Flags: 7 fixed colour, 4 fixed colour in the music modes, 0 for the picture. Speed on the wire: 1 fastest, 5 slowest.

## Files

```
build.bat                 compile app and tests on Windows
games.txt                 game name | exe | red keys
install.bat, uninstall.bat  start at login
src/core/protocol.h/.cpp  packet bytes
src/core/state.h/.cpp     which state to show
src/core/games.h/.cpp     games.txt parser, key names
src/core/levels.h/.cpp    sound -> 32 music levels
src/core/settings.h       colours, speeds, mode numbers
src/win/keyboard.h/.cpp   find, open, read, write the keyboard
src/win/detect.h/.cpp     processes, key presses, music playing
src/win/audio.h/.cpp      capture PC sound
src/win/app.h/.cpp        run loop
src/main.cpp              command line
tests/check.h, test_main.cpp, test_*.cpp
```

Build from WSL (used in every task):

```bash
cd /mnt/c && cmd.exe /c "$(wslpath -w ~/shadowx/build.bat)"
SX="$(wslpath "$(cmd.exe /c 'echo %LOCALAPPDATA%' 2>/dev/null | tr -d '\r')")/ShadowX"
```

Before each build after Task 5: `"$SX/shadowx.exe" stop` (a running exe cannot be overwritten).

---

### Task 1: Build script, test harness, packets

**Files:**
- Create: `.gitignore`, `build.bat`, `tests/check.h`, `tests/test_main.cpp`, `tests/test_protocol.cpp`, `src/core/protocol.h`, `src/core/protocol.cpp`

**Interfaces:**
- Produces, in namespace `proto`: `Report` (`std::array<uint8_t,64>`), `Rgb{r,g,b}`, `Picture` (`std::array<uint8_t,384>`), `Levels32` (`std::array<uint8_t,32>`), `Led{mode,speed,brightness,option,flags,colour}`, `ledPacket(const Led&)`, `getLedPacket()`, `idPacket()`, `restorePacket(const Report&)`, `picturePackets(const Picture&) -> std::vector<Report>`, `musicPacket(const Levels32&)`, `parseId(const Report&) -> uint32_t`, `gamePicture(const std::vector<int>&, Rgb, Rgb) -> Picture`.

- [ ] **Step 1: Create `.gitignore`**

```
screens/
*.gif
*.png
```

- [ ] **Step 2: Create `build.bat`**

```bat
@echo off
setlocal
pushd "%~dp0" || exit /b 1
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || goto :fail
set OUT=%LOCALAPPDATA%\ShadowX
if not exist "%OUT%\obj\test" mkdir "%OUT%\obj\test"
if not exist "%OUT%\obj\app" mkdir "%OUT%\obj\app"
set FLAGS=/nologo /std:c++17 /EHsc /W4 /O2 /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX

cl %FLAGS% /Fo"%OUT%\obj\test\\" /Fe"%OUT%\tests.exe" tests\*.cpp src\core\*.cpp || goto :fail
"%OUT%\tests.exe" || goto :fail

if not exist src\main.cpp goto :done
cl %FLAGS% /Fo"%OUT%\obj\app\\" /Fe"%OUT%\shadowx.exe" src\main.cpp src\core\*.cpp src\win\*.cpp || goto :fail
link /nologo /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /OUT:"%OUT%\shadowxw.exe" "%OUT%\obj\app\*.obj" || goto :fail
if exist games.txt copy /y games.txt "%OUT%\games.txt" >nul

:done
popd
echo BUILD OK
exit /b 0
:fail
popd
echo BUILD FAILED
exit /b 1
```

`shadowx.exe` has a console for the commands. `shadowxw.exe` is the same code with no window, for starting at login. Libraries are named with `#pragma comment(lib, ...)` in the source, so `link` needs no list.

- [ ] **Step 3: Create the test harness**

`tests/check.h`:

```cpp
#pragma once
#include <cstdio>

extern int g_failures;

#define CHECK(x) \
    do { \
        if (!(x)) { \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); \
            ++g_failures; \
        } \
    } while (0)
```

`tests/test_main.cpp`:

```cpp
#include "check.h"

int g_failures = 0;
void testProtocol();

int main() {
    testProtocol();
    std::printf(g_failures ? "%d FAILED\n" : "all tests passed\n", g_failures);
    return g_failures ? 1 : 0;
}
```

- [ ] **Step 4: Write the failing test `tests/test_protocol.cpp`**

```cpp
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
```

- [ ] **Step 5: Run it to see it fail**

Run the build command. Expected: compile error, `protocol.h` not found, `BUILD FAILED`.

- [ ] **Step 6: Create `src/core/protocol.h`**

```cpp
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
```

- [ ] **Step 7: Create `src/core/protocol.cpp`**

```cpp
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
```

- [ ] **Step 8: Build and run tests**

Expected: `all tests passed`, `BUILD OK`.

- [ ] **Step 9: Commit**

```bash
cd ~/shadowx && git add .gitignore build.bat tests src combine.py
git commit -m "Add build script, tests and keyboard packets

Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>"
```

---

### Task 2: Talk to the keyboard (read only)

**Files:**
- Create: `src/win/keyboard.h`, `src/win/keyboard.cpp`, `src/main.cpp`

**Interfaces:**
- Consumes: `proto::*` from Task 1.
- Produces: `class Keyboard { explicit Keyboard(bool dryRun); bool open(); bool alive(); bool connected() const; void close(); bool send(const proto::Report&); bool query(const proto::Report&, proto::Report&); bool setLed(const proto::Led&); bool setPicture(const proto::Picture&); bool sendLevels(const proto::Levels32&); }`, `std::wstring dataDir()` (folder of the exe, with trailing `\`), `bool ensureBackup(Keyboard&)`.

- [ ] **Step 1: Create `src/win/keyboard.h`**

```cpp
#pragma once
#include <windows.h>

#include <string>

#include "../core/protocol.h"

// The Shadow-X's vendor HID interface.
class Keyboard {
public:
    explicit Keyboard(bool dryRun) : dryRun_(dryRun) {}
    ~Keyboard() { close(); }
    Keyboard(const Keyboard&) = delete;
    Keyboard& operator=(const Keyboard&) = delete;

    bool open();   // finds the keyboard and checks it is device 938
    bool alive();  // false once it has been unplugged
    bool connected() const { return dryRun_ || handle_ != INVALID_HANDLE_VALUE; }
    bool dryRun() const { return dryRun_; }
    void close();

    bool send(const proto::Report& report);
    bool query(const proto::Report& request, proto::Report& reply);

    bool setLed(const proto::Led& led);
    bool setPicture(const proto::Picture& picture);
    bool sendLevels(const proto::Levels32& levels);

private:
    bool dryRun_;
    HANDLE handle_ = INVALID_HANDLE_VALUE;
};

std::wstring dataDir();         // folder of the running exe, ends with '\'
bool ensureBackup(Keyboard& kb);  // saves the current lighting once, before any write
```

- [ ] **Step 2: Create `src/win/keyboard.cpp`**

```cpp
#include "keyboard.h"

#include <hidsdi.h>
#include <setupapi.h>

#include <cstdio>
#include <vector>

#pragma comment(lib, "hid.lib")
#pragma comment(lib, "setupapi.lib")

namespace {

constexpr USHORT kVendor = 0x3151;
constexpr USHORT kProduct = 0x4015;
constexpr uint32_t kDeviceId = 938;

// Opens the HID path if it is the keyboard's vendor interface, else INVALID_HANDLE_VALUE.
HANDLE openIfVendorInterface(const wchar_t* path) {
    HANDLE h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return h;

    HIDD_ATTRIBUTES attributes{sizeof(attributes)};
    PHIDP_PREPARSED_DATA parsed = nullptr;
    bool match = false;
    if (HidD_GetAttributes(h, &attributes) && attributes.VendorID == kVendor &&
        attributes.ProductID == kProduct && HidD_GetPreparsedData(h, &parsed)) {
        HIDP_CAPS caps{};
        match = HidP_GetCaps(parsed, &caps) == HIDP_STATUS_SUCCESS && caps.UsagePage == 0xFFFF &&
                caps.Usage == 2 && caps.FeatureReportByteLength == 65;
        HidD_FreePreparsedData(parsed);
    }
    if (match) return h;
    CloseHandle(h);
    return INVALID_HANDLE_VALUE;
}

HANDLE findKeyboard() {
    GUID hid;
    HidD_GetHidGuid(&hid);
    HDEVINFO list = SetupDiGetClassDevsW(&hid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (list == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;

    HANDLE found = INVALID_HANDLE_VALUE;
    SP_DEVICE_INTERFACE_DATA item{sizeof(item)};
    for (DWORD i = 0; found == INVALID_HANDLE_VALUE &&
                      SetupDiEnumDeviceInterfaces(list, nullptr, &hid, i, &item);
         ++i) {
        DWORD size = 0;
        SetupDiGetDeviceInterfaceDetailW(list, &item, nullptr, 0, &size, nullptr);
        std::vector<BYTE> buffer(size);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buffer.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (SetupDiGetDeviceInterfaceDetailW(list, &item, detail, size, nullptr, nullptr)) {
            found = openIfVendorInterface(detail->DevicePath);
        }
    }
    SetupDiDestroyDeviceInfoList(list);
    return found;
}

void printReport(const proto::Report& r) {
    std::printf("dry-run:");
    for (int i = 0; i < 48; ++i) std::printf(" %02X", r[i]);
    std::printf("\n");
}

}  // namespace

bool Keyboard::open() {
    if (dryRun_) return true;
    close();
    handle_ = findKeyboard();
    if (handle_ == INVALID_HANDLE_VALUE) return false;
    proto::Report reply{};
    if (!query(proto::idPacket(), reply) || proto::parseId(reply) != kDeviceId) {
        close();
        return false;
    }
    return true;
}

bool Keyboard::alive() {
    if (dryRun_) return true;
    HIDD_ATTRIBUTES attributes{sizeof(attributes)};
    if (handle_ != INVALID_HANDLE_VALUE && HidD_GetAttributes(handle_, &attributes)) return true;
    close();
    return false;
}

void Keyboard::close() {
    if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_);
    handle_ = INVALID_HANDLE_VALUE;
}

bool Keyboard::send(const proto::Report& report) {
    if (dryRun_) {
        printReport(report);
        return true;
    }
    if (handle_ == INVALID_HANDLE_VALUE) return false;
    BYTE buffer[65] = {};  // byte 0 is the report ID, always 0
    std::copy(report.begin(), report.end(), buffer + 1);
    if (HidD_SetFeature(handle_, buffer, sizeof(buffer))) return true;
    close();
    return false;
}

bool Keyboard::query(const proto::Report& request, proto::Report& reply) {
    if (dryRun_ || !send(request)) return false;
    Sleep(50);
    BYTE buffer[65] = {};
    if (!HidD_GetFeature(handle_, buffer, sizeof(buffer))) return false;
    std::copy(buffer + 1, buffer + 65, reply.begin());
    return true;
}

bool Keyboard::setLed(const proto::Led& led) {
    if (!send(proto::ledPacket(led))) return false;
    Sleep(100);  // the keyboard stores the setting; give it time
    return true;
}

bool Keyboard::setPicture(const proto::Picture& picture) {
    for (const auto& page : proto::picturePackets(picture)) {
        if (!send(page)) return false;
        Sleep(50);
    }
    Sleep(200);
    return true;
}

bool Keyboard::sendLevels(const proto::Levels32& levels) { return send(proto::musicPacket(levels)); }

std::wstring dataDir() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring full(path);
    return full.substr(0, full.find_last_of(L'\\') + 1);
}

bool ensureBackup(Keyboard& kb) {
    if (kb.dryRun()) return true;
    const std::wstring file = dataDir() + L"backup.bin";
    if (GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES) return true;

    proto::Report reply{};
    if (!kb.query(proto::getLedPacket(), reply) || reply[0] != 0x87) return false;
    FILE* out = nullptr;
    if (_wfopen_s(&out, file.c_str(), L"wb") != 0 || !out) return false;
    bool ok = std::fwrite(reply.data(), 1, reply.size(), out) == reply.size();
    std::fclose(out);
    return ok;
}
```

- [ ] **Step 3: Create `src/main.cpp`**

```cpp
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
```

- [ ] **Step 4: Build.** Expected: `BUILD OK`.

- [ ] **Step 5: First contact, read only**

The user quits EPOMAKER Driver from the tray (right-click, Quit). Run: `"$SX/shadowx.exe" read`
Expected: one line `mode .. speed .. brightness ..`, and `$SX/backup.bin` exists (64 bytes).
If `keyboard not found`: stop and debug with superpowers:systematic-debugging; do not loosen the id check.

- [ ] **Step 6: Confirm the mode numbers by reading them back**

For each of these: the user picks the effect in EPOMAKER Driver, quits it from the tray, then run `"$SX/shadowx.exe" read` and record the line.
1. Caispring Surging (expected mode 11), in the direction the user prefers (note `option`).
2. The ripple effect (expected mode 5).
3. The music effect the user liked (expected mode 22 or 20; note `option`, `flags`, `speed`).

If a number differs from "Protocol facts used", use the number read from the keyboard in Task 3's `settings.h`.

- [ ] **Step 7: Commit**

```bash
cd ~/shadowx && git add src
git commit -m "Read lighting settings from the keyboard

Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>"
```

---

### Task 3: Games file and setting looks by hand

**Files:**
- Create: `src/core/settings.h`, `src/core/games.h`, `src/core/games.cpp`, `games.txt`, `tests/test_games.cpp`, `src/win/looks.h`, `src/win/looks.cpp`
- Modify: `tests/test_main.cpp`, `src/main.cpp`

**Interfaces:**
- Consumes: `Keyboard`, `ensureBackup`, `dataDir`, `proto::*`.
- Produces: `namespace settings` (constants below); `struct Game { std::string name; std::string exe; std::vector<int> keys; }` (`exe` lower case); `bool parseGames(const std::string& text, std::vector<Game>& out, std::string& error)`; `std::vector<Game> loadGames()`; `bool showIdle(Keyboard&)`, `bool showTyping(Keyboard&)`, `bool showMusic(Keyboard&)`, `bool showGame(Keyboard&, const Game&)`.

- [ ] **Step 1: Create `src/core/settings.h`** (adjust mode numbers to what Task 2 step 6 read)

```cpp
#pragma once
#include "protocol.h"

// Everything you might want to tune. Rebuild after changing.
namespace settings {

constexpr proto::Rgb kIdleColour{70, 25, 100};
constexpr proto::Rgb kEffectColour{165, 60, 255};
constexpr proto::Rgb kGameKeyColour{255, 0, 0};
constexpr proto::Rgb kGameRestColour{40, 40, 40};  // below 8 renders unlit

//                              mode speed bright option flags colour
constexpr proto::Led kIdle{11, 3, 4, 0, 7, kIdleColour};    // Caispring Surging
constexpr proto::Led kTyping{5, 3, 4, 0, 7, kEffectColour};  // ripple
constexpr proto::Led kMusic{22, 3, 4, 0, 4, kEffectColour};  // music, levels sent by us
constexpr proto::Led kPicture{13, 3, 4, 0, 0, {0, 200, 200}};  // the per-key picture

}  // namespace settings
```

- [ ] **Step 2: Write the failing test `tests/test_games.cpp`**

```cpp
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
```

In `tests/test_main.cpp` add `void testGames();` under `void testProtocol();` and `testGames();` under `testProtocol();`.

- [ ] **Step 3: Build to see it fail.** Expected: `games.h` not found.

- [ ] **Step 4: Create `src/core/games.h`**

```cpp
#pragma once
#include <string>
#include <vector>

struct Game {
    std::string name;
    std::string exe;        // lower case
    std::vector<int> keys;  // keyboard matrix slots to light red
};

// Lines are "name | exe | key key key". '#' starts a comment line.
bool parseGames(const std::string& text, std::vector<Game>& out, std::string& error);
```

- [ ] **Step 5: Create `src/core/games.cpp`**

```cpp
#include "games.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s) {
    size_t first = s.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    size_t last = s.find_last_not_of(" \t\r");
    return s.substr(first, last - first + 1);
}

// Key name -> Shadow-X matrix slot (column * 6 + row).
const std::map<std::string, int>& keySlots() {
    static const std::map<std::string, int> slots = {
        {"esc", 1},    {"tab", 2},     {"caps", 3},   {"shift", 4},  {"ctrl", 5},   {"1", 7},
        {"q", 8},      {"a", 9},       {"2", 13},     {"w", 14},     {"s", 15},     {"z", 16},
        {"win", 17},   {"3", 19},      {"e", 20},     {"d", 21},     {"x", 22},     {"alt", 23},
        {"4", 25},     {"r", 26},      {"f", 27},     {"c", 28},     {"5", 31},     {"t", 32},
        {"g", 33},     {"v", 34},      {"6", 37},     {"y", 38},     {"h", 39},     {"b", 40},
        {"space", 41}, {"7", 43},      {"u", 44},     {"j", 45},     {"n", 46},     {"8", 49},
        {"i", 50},     {"k", 51},      {"m", 52},     {"9", 55},     {"o", 56},     {"l", 57},
        {",", 58},     {"ralt", 59},   {"0", 61},     {"p", 62},     {";", 63},     {".", 64},
        {"fn", 65},    {"-", 67},      {"[", 68},     {"'", 69},     {"/", 70},     {"menu", 71},
        {"=", 73},     {"]", 74},      {"rshift", 76}, {"rctrl", 77}, {"backspace", 79},
        {"\\", 80},    {"enter", 81},  {"left", 83},  {"insert", 85}, {"delete", 86},
        {"up", 88},    {"down", 89},   {"home", 91},  {"end", 92},   {"pagedown", 93},
        {"right", 95}};
    return slots;
}

}  // namespace

bool parseGames(const std::string& text, std::vector<Game>& out, std::string& error) {
    out.clear();
    std::istringstream lines(text);
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        size_t first = line.find('|');
        size_t second = first == std::string::npos ? first : line.find('|', first + 1);
        if (second == std::string::npos) {
            error = "line " + std::to_string(number) + ": expected name | exe | keys";
            return false;
        }
        Game game;
        game.name = trim(line.substr(0, first));
        game.exe = lower(trim(line.substr(first + 1, second - first - 1)));
        std::istringstream keys(line.substr(second + 1));
        std::string key;
        while (keys >> key) {
            auto slot = keySlots().find(lower(key));
            if (slot == keySlots().end()) {
                error = "line " + std::to_string(number) + ": unknown key " + key;
                return false;
            }
            game.keys.push_back(slot->second);
        }
        out.push_back(game);
    }
    return true;
}
```

- [ ] **Step 6: Build.** Expected: `all tests passed`, `BUILD OK`.

- [ ] **Step 7: Create `games.txt`**

Key lists are each game's default bindings from memory. Task 5 checks them against each game's controls screen. The keyboard has no F-row.

```
# name | exe | keys to light red
Overwatch          | Overwatch.exe                      | W A S D Space Shift Ctrl Esc Q E R F V H Z Tab
World of Warcraft  | Wow.exe                            | W A S D Space Shift Ctrl Esc Q E 1 2 3 4 5 6 7 8 9 0 - = Tab M B C Enter
Valorant           | VALORANT-Win64-Shipping.exe        | W A S D Space Shift Ctrl Esc Q E C X R F G B Z 1 2 3 4 5 Tab
Counter-Strike 2   | cs2.exe                            | W A S D Space Shift Ctrl Esc R E F G Q B 1 2 3 4 5 Tab
Fortnite           | FortniteClient-Win64-Shipping.exe  | W A S D Space Shift Ctrl Esc E R F G Q 1 2 3 4 5 Tab M
Elden Ring         | eldenring.exe                      | W A S D Space Shift Ctrl Esc E F R Q X G Up Down Left Right
GTA V              | GTA5.exe                           | W A S D Space Shift Ctrl Esc E F Q R V M Z T Tab 1 2 3 4 5 6 7 8 9
Skyrim             | SkyrimSE.exe                       | W A S D Space Shift Ctrl Esc E R F Q Z T J M I P Tab Alt
Minecraft (Bedrock)| Minecraft.Windows.exe              | W A S D Space Shift Ctrl Esc E Q F T 1 2 3 4 5 6 7 8 9 Tab
Minecraft (Java)   | javaw.exe                          | W A S D Space Shift Ctrl Esc E Q F T 1 2 3 4 5 6 7 8 9 Tab
Warframe           | Warframe.x64.exe                   | W A S D Space Shift Ctrl Esc 1 2 3 4 E R F X V M Tab
```

- [ ] **Step 8: Create `src/win/looks.h`**

```cpp
#pragma once
#include <vector>

#include "../core/games.h"
#include "keyboard.h"

// The four looks. Each returns false if the keyboard could not be written.
bool showIdle(Keyboard& kb);
bool showTyping(Keyboard& kb);
bool showMusic(Keyboard& kb);
bool showGame(Keyboard& kb, const Game& game);

std::vector<Game> loadGames();  // reads games.txt next to the exe
```

- [ ] **Step 9: Create `src/win/looks.cpp`**

```cpp
#include "looks.h"

#include <cstdio>
#include <string>

#include "../core/settings.h"

bool showIdle(Keyboard& kb) { return kb.setLed(settings::kIdle); }
bool showTyping(Keyboard& kb) { return kb.setLed(settings::kTyping); }
bool showMusic(Keyboard& kb) { return kb.setLed(settings::kMusic); }

bool showGame(Keyboard& kb, const Game& game) {
    proto::Picture picture =
        proto::gamePicture(game.keys, settings::kGameKeyColour, settings::kGameRestColour);

    // lastpic.bin remembers what is stored on the keyboard, so we rewrite flash only on change.
    const std::wstring file = dataDir() + L"lastpic.bin";
    proto::Picture last{};
    bool same = false;
    FILE* f = nullptr;
    if (_wfopen_s(&f, file.c_str(), L"rb") == 0 && f) {
        same = std::fread(last.data(), 1, last.size(), f) == last.size() && last == picture;
        std::fclose(f);
    }
    if (!same) {
        if (!kb.setPicture(picture)) return false;
        if (!kb.dryRun() && _wfopen_s(&f, file.c_str(), L"wb") == 0 && f) {
            std::fwrite(picture.data(), 1, picture.size(), f);
            std::fclose(f);
        }
    }
    return kb.setLed(settings::kPicture);
}

std::vector<Game> loadGames() {
    std::vector<Game> games;
    FILE* f = nullptr;
    if (_wfopen_s(&f, (dataDir() + L"games.txt").c_str(), L"rb") != 0 || !f) {
        std::printf("games.txt not found\n");
        return games;
    }
    std::string text;
    char buffer[4096];
    for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0;) text.append(buffer, n);
    std::fclose(f);

    std::string error;
    if (!parseGames(text, games, error)) {
        std::printf("games.txt %s\n", error.c_str());
        games.clear();
    }
    return games;
}
```

- [ ] **Step 10: Add the hand-test commands to `src/main.cpp`**

Add `#include <cstdlib>`, `#include "core/settings.h"` and `#include "win/looks.h"` to the includes. Add these two functions inside the anonymous namespace, after `restoreCommand`:

```cpp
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
```

Replace everything in `main` from `Keyboard kb(dryRun);` to the end with:

```cpp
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
    std::printf("usage: shadowx [--dry-run] read | restore | set <look> | levels <mode>\n");
    return 2;
```

- [ ] **Step 11: Build, then check the bytes without sending**

Run: `"$SX/shadowx.exe" --dry-run set idle`
Expected: `dry-run: 07 0B 03 04 07 46 19 64 ..` then `set`.

- [ ] **Step 12: First writes, one at a time, user checks each by eye**

1. `"$SX/shadowx.exe" set idle` — Caispring Surging, darker duller purple.
2. `"$SX/shadowx.exe" restore` — the previous look returns.
3. `"$SX/shadowx.exe" set typing` — brighter purple ripple; keys ripple when pressed.
4. `"$SX/shadowx.exe" set game "Minecraft (Java)"` — W A S D, Space, Shift, Ctrl, Esc, E, Q, F, T, 1-9, Tab red; others dim white. If a wrong key is red, fix that slot number in `games.cpp`.
5. `"$SX/shadowx.exe" levels 22`, then `levels 20` — moving bars. The user says which looks like the music effect they liked; set `kMusic` mode in `settings.h` to it.

Tune the two purples in `settings.h` until the user is happy.

- [ ] **Step 13: Commit**

```bash
cd ~/shadowx && git add games.txt src tests
git commit -m "Set idle, typing, game and music looks by hand

Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>"
```

---

### Task 4: State machine

**Files:**
- Create: `src/core/state.h`, `src/core/state.cpp`, `tests/test_state.cpp`
- Modify: `tests/test_main.cpp`

**Interfaces:**
- Produces: `enum class State { Idle, Typing, Music, Game }`; `struct Inputs { bool gameRunning; bool musicPlaying; bool keyPressed; }`; `class StateMachine { State update(const Inputs&, uint64_t nowMs); }`.

- [ ] **Step 1: Write the failing test `tests/test_state.cpp`**

```cpp
#include "../src/core/state.h"
#include "check.h"

void testState() {
    StateMachine m;
    CHECK(m.update({false, false, false}, 0) == State::Idle);

    CHECK(m.update({false, false, true}, 1000) == State::Typing);
    CHECK(m.update({false, false, false}, 30999) == State::Typing);
    CHECK(m.update({false, false, false}, 31000) == State::Idle);

    CHECK(m.update({false, true, false}, 40000) == State::Music);
    CHECK(m.update({false, true, true}, 41000) == State::Music);    // typing does not interrupt
    CHECK(m.update({false, false, false}, 45999) == State::Music);  // 5 s grace
    CHECK(m.update({false, false, false}, 46000) == State::Typing);  // typed at 41 s

    CHECK(m.update({true, true, false}, 50000) == State::Game);
    CHECK(m.update({false, false, false}, 200000) == State::Idle);
}
```

Add `void testState();` and `testState();` to `tests/test_main.cpp` as in Task 3.

- [ ] **Step 2: Build to see it fail.** Expected: `state.h` not found.

- [ ] **Step 3: Create `src/core/state.h`**

```cpp
#pragma once
#include <cstdint>

enum class State { Idle, Typing, Music, Game };

struct Inputs {
    bool gameRunning;
    bool musicPlaying;
    bool keyPressed;  // since the last update
};

// Decides which look to show. Highest wins: Game, Music, Typing, Idle.
class StateMachine {
public:
    State update(const Inputs& in, uint64_t nowMs);

private:
    static constexpr uint64_t kTypingMs = 30000;
    static constexpr uint64_t kMusicGraceMs = 5000;

    bool typed_ = false;
    bool heard_ = false;
    uint64_t lastKey_ = 0;
    uint64_t lastMusic_ = 0;
};
```

- [ ] **Step 4: Create `src/core/state.cpp`**

```cpp
#include "state.h"

State StateMachine::update(const Inputs& in, uint64_t nowMs) {
    if (in.keyPressed) {
        typed_ = true;
        lastKey_ = nowMs;
    }
    if (in.musicPlaying) {
        heard_ = true;
        lastMusic_ = nowMs;
    }
    if (in.gameRunning) return State::Game;
    if (heard_ && nowMs - lastMusic_ < kMusicGraceMs) return State::Music;
    if (typed_ && nowMs - lastKey_ < kTypingMs) return State::Typing;
    return State::Idle;
}
```

The grace is measured from the last moment music was heard: heard at 41000, still Music at 45999.

- [ ] **Step 5: Build.** Expected: `all tests passed`, `BUILD OK`.

- [ ] **Step 6: Commit**

```bash
cd ~/shadowx && git add src tests
git commit -m "Add the state machine

Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>"
```

---

### Task 5: Run loop with idle, typing and game

> **Changed 12-13 (user asked to save power and memory):** do not use the 30 ms `WaitForSingleObject` loop below. Sleep in `MsgWaitForMultipleObjects` (stop event + window messages) with a timeout of min(`machine.msUntilTimeout(now)`, 2000 ms slow check); 30 ms only while in music. Task 6: fixed arrays and `float` in the level maths, no allocation per tick.

**Files:**
- Create: `src/win/detect.h`, `src/win/detect.cpp`, `src/win/app.h`, `src/win/app.cpp`
- Modify: `src/main.cpp`, `games.txt`

**Interfaces:**
- Consumes: `StateMachine`, `show*`, `loadGames`, `Keyboard`, `ensureBackup`.
- Produces: `std::set<std::string> runningProcesses()` (lower-case exe names); `class KeyWatcher { bool start(std::function<void()> onShutdown); void setEnabled(bool); void pump(); bool takePress(); bool shuttingDown() const; }`; `int runApp(bool dryRun)`; `int stopApp()`.

- [ ] **Step 1: Create `src/win/detect.h`**

```cpp
#pragma once
#include <windows.h>

#include <functional>
#include <set>
#include <string>

std::set<std::string> runningProcesses();  // exe names, lower case

// Notes that a key was pressed. It never reads which one.
class KeyWatcher {
public:
    bool start(std::function<void()> onShutdown);
    void setEnabled(bool enabled);
    void pump();  // handle window messages
    bool takePress();
    bool shuttingDown() const { return shuttingDown_; }

private:
    static LRESULT CALLBACK proc(HWND window, UINT message, WPARAM w, LPARAM l);

    HWND window_ = nullptr;
    std::function<void()> onShutdown_;
    bool enabled_ = false;
    bool pressed_ = false;
    bool shuttingDown_ = false;
};
```

- [ ] **Step 2: Create `src/win/detect.cpp`**

```cpp
#include "detect.h"

#include <tlhelp32.h>

#include <cctype>

#pragma comment(lib, "user32.lib")

std::set<std::string> runningProcesses() {
    std::set<std::string> names;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return names;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)) {
        std::string name;
        for (const wchar_t* c = entry.szExeFile; *c; ++c) {
            // Game exe names are plain ASCII.
            name += *c < 128 ? static_cast<char>(std::tolower(static_cast<int>(*c))) : '?';
        }
        names.insert(name);
    }
    CloseHandle(snapshot);
    return names;
}

LRESULT CALLBACK KeyWatcher::proc(HWND window, UINT message, WPARAM w, LPARAM l) {
    auto* self = reinterpret_cast<KeyWatcher*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (self) {
        if (message == WM_INPUT) self->pressed_ = true;  // the key itself is never read
        if (message == WM_QUERYENDSESSION) return TRUE;
        if (message == WM_ENDSESSION && w) {
            self->shuttingDown_ = true;
            if (self->onShutdown_) self->onShutdown_();
            return 0;
        }
    }
    return DefWindowProcW(window, message, w, l);
}

bool KeyWatcher::start(std::function<void()> onShutdown) {
    onShutdown_ = std::move(onShutdown);
    WNDCLASSW cls{};
    cls.lpfnWndProc = proc;
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"ShadowXWatcher";
    RegisterClassW(&cls);
    // A hidden top-level window: message-only windows are not told about shutdown.
    window_ = CreateWindowExW(0, cls.lpszClassName, L"ShadowX", 0, 0, 0, 0, 0, nullptr, nullptr,
                              cls.hInstance, nullptr);
    if (!window_) return false;
    SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    return true;
}

void KeyWatcher::setEnabled(bool enabled) {
    if (enabled == enabled_) return;
    RAWINPUTDEVICE device{};
    device.usUsagePage = 0x01;
    device.usUsage = 0x06;  // keyboards
    device.dwFlags = enabled ? RIDEV_INPUTSINK : RIDEV_REMOVE;
    device.hwndTarget = enabled ? window_ : nullptr;
    if (RegisterRawInputDevices(&device, 1, sizeof(device))) enabled_ = enabled;
    if (!enabled) pressed_ = false;
}

void KeyWatcher::pump() {
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
}

bool KeyWatcher::takePress() {
    bool was = pressed_;
    pressed_ = false;
    return was;
}
```

- [ ] **Step 3: Create `src/win/app.h`**

```cpp
#pragma once

int runApp(bool dryRun);  // runs until `shadowx stop` or Windows shuts down
int stopApp();
```

- [ ] **Step 4: Create `src/win/app.cpp`**

```cpp
#include "app.h"

#include <windows.h>

#include <cstdio>

#include "../core/state.h"
#include "detect.h"
#include "looks.h"

namespace {

constexpr wchar_t kStopEvent[] = L"Local\\ShadowXStop";
constexpr wchar_t kRunMutex[] = L"Local\\ShadowXRun";

const char* stateName(State s) {
    switch (s) {
        case State::Game: return "game";
        case State::Music: return "music";
        case State::Typing: return "typing";
        default: return "idle";
    }
}

const Game* findGame(const std::vector<Game>& games, const std::set<std::string>& running) {
    for (const Game& game : games) {
        if (running.count(game.exe)) return &game;
    }
    return nullptr;
}

bool apply(Keyboard& kb, State state, const Game* game) {
    if (state == State::Game && game) return showGame(kb, *game);
    if (state == State::Music) return showMusic(kb);
    if (state == State::Typing) return showTyping(kb);
    return showIdle(kb);
}

// A program with no window has no console, so send messages to a log file.
void logToFileIfHidden() {
    if (GetStdHandle(STD_OUTPUT_HANDLE) != nullptr) return;
    FILE* ignored = nullptr;
    _wfreopen_s(&ignored, (dataDir() + L"shadowx.log").c_str(), L"w", stdout);
}

}  // namespace

int runApp(bool dryRun) {
    CreateMutexW(nullptr, TRUE, kRunMutex);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        std::printf("already running\n");
        return 1;
    }
    HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, kStopEvent);
    logToFileIfHidden();
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    Keyboard kb(dryRun);
    const std::vector<Game> games = loadGames();
    StateMachine machine;
    KeyWatcher keys;
    if (!keys.start([&kb] { showIdle(kb); })) return 1;

    State shown = State::Idle;
    const Game* shownGame = nullptr;
    const Game* game = nullptr;
    bool applied = false;
    bool music = false;
    bool warned = false;
    uint64_t nextSlowCheck = 0;

    while (WaitForSingleObject(stop, 30) == WAIT_TIMEOUT && !keys.shuttingDown()) {
        keys.pump();
        const uint64_t now = GetTickCount64();

        if (now >= nextSlowCheck) {
            nextSlowCheck = now + 500;
            const std::set<std::string> running = runningProcesses();
            game = findGame(games, running);
            if (!warned && running.count("iot_driver_v190.exe")) {
                std::printf("warning: EPOMAKER Driver is running, quit it from the tray\n");
                warned = true;
            }
            // Reconnect after an unplug; the new connection gets the current look.
            if (!kb.alive() || !kb.connected()) {
                if (kb.open() && ensureBackup(kb)) applied = false;
                else kb.close();
            }
        }

        keys.setEnabled(game == nullptr);
        const State state = machine.update({game != nullptr, music, keys.takePress()}, now);

        if (!kb.connected()) continue;
        if (!applied || state != shown || (state == State::Game && game != shownGame)) {
            std::printf("state: %s%s%s\n", stateName(state), game ? " - " : "",
                        game ? game->name.c_str() : "");
            applied = apply(kb, state, game);
            shown = state;
            shownGame = game;
        }
    }

    if (!keys.shuttingDown() && kb.connected()) showIdle(kb);
    return 0;
}

int stopApp() {
    HANDLE stop = OpenEventW(EVENT_MODIFY_STATE, FALSE, kStopEvent);
    if (!stop) {
        std::printf("not running\n");
        return 0;
    }
    SetEvent(stop);
    CloseHandle(stop);
    Sleep(1000);
    std::printf("stopped\n");
    return 0;
}
```

- [ ] **Step 5: Wire up `run` and `stop` in `src/main.cpp`**

Add `#include "win/app.h"`. Add these two lines just before `Keyboard kb(dryRun);`:

```cpp
    if (command == "run") return runApp(dryRun);
    if (command == "stop") return stopApp();
```

Change the usage line to:

```cpp
    std::printf("usage: shadowx [--dry-run] run | stop | read | restore | set <look> | levels <mode>\n");
```

- [ ] **Step 6: Build.** Expected: `BUILD OK`.

- [ ] **Step 7: Dry run**

Run in the background: `"$SX/shadowx.exe" --dry-run run`. Type a few keys, wait 31 s, then `"$SX/shadowx.exe" stop`.
Expected output: `state: idle`, `state: typing`, `state: idle`, each with its `dry-run:` bytes.

- [ ] **Step 8: Real run, user checks**

`"$SX/shadowx.exe" run` with EPOMAKER Driver closed. Check: idle look; a key press gives ripple; 30 s later idle; unplug and replug restores the look; `stop` leaves the idle look.

- [ ] **Step 9: Check games**

For each game the user wants: start it, confirm the `state: game - <name>` line appears and the red keys match its controls screen. If the line does not appear, run `cmd.exe /c tasklist` while the game is open and put the real exe name in `games.txt`. `javaw.exe` also matches other Java programs; remove that line if it causes false triggers. Rebuild to copy `games.txt`.

- [ ] **Step 10: Commit**

```bash
cd ~/shadowx && git add src games.txt
git commit -m "Run loop: idle, typing and game looks

Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>"
```

---

### Task 6: Music

**Files:**
- Create: `src/core/levels.h`, `src/core/levels.cpp`, `tests/test_levels.cpp`, `src/win/audio.h`, `src/win/audio.cpp`
- Modify: `tests/test_main.cpp`, `src/core/settings.h`, `src/win/app.cpp`

**Interfaces:**
- Consumes: `proto::Levels32`, `Keyboard::sendLevels`, the run loop.
- Produces: `class LevelMaker { proto::Levels32 next(const std::vector<float>& window); static constexpr size_t kWindow = 2048; }`; `class MusicMeter { bool playing(const std::vector<std::string>& exeNames); }`; `class Loopback { bool start(); void stop(); bool running() const; void read(std::vector<float>& window); }`.

The level maths copies the EPOMAKER app: a 2048-point spectrum as Web Audio computes it (Blackman window, 0.4 smoothing, −100..−30 dB mapped to 0..255), then bins 27..58 scaled to 0..6.

- [ ] **Step 1: Write the failing test `tests/test_levels.cpp`**

```cpp
#include <cmath>

#include "../src/core/levels.h"
#include "check.h"

void testLevels() {
    LevelMaker maker;
    std::vector<float> window(LevelMaker::kWindow, 0.0f);
    CHECK(maker.next(window) == proto::Levels32{});  // silence

    for (size_t i = 0; i < window.size(); ++i) {
        window[i] = static_cast<float>(std::sin(2.0 * 3.14159265358979 * 40.0 * i / window.size()));
    }
    proto::Levels32 levels = maker.next(window);
    CHECK(levels[13] == 6);  // bin 40 is bar 40 - 27
    CHECK(levels[0] == 0);
    CHECK(levels[31] == 0);
}
```

Add `void testLevels();` and `testLevels();` to `tests/test_main.cpp`.

- [ ] **Step 2: Build to see it fail.** Expected: `levels.h` not found.

- [ ] **Step 3: Create `src/core/levels.h`**

```cpp
#pragma once
#include <array>
#include <cstddef>
#include <vector>

#include "protocol.h"

// Turns the latest slice of sound into the 32 bars the keyboard's music effect draws.
class LevelMaker {
public:
    static constexpr size_t kWindow = 2048;
    proto::Levels32 next(const std::vector<float>& window);  // window.size() == kWindow

private:
    std::array<double, kWindow / 2> smoothed_{};
};
```

- [ ] **Step 4: Create `src/core/levels.cpp`**

```cpp
#include "levels.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace {

constexpr double kPi = 3.14159265358979323846;

// Standard radix-2 FFT, in place. The size must be a power of two.
void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t length = 2; length <= n; length <<= 1) {
        const std::complex<double> step = std::polar(1.0, -2.0 * kPi / length);
        for (size_t start = 0; start < n; start += length) {
            std::complex<double> w = 1.0;
            for (size_t k = 0; k < length / 2; ++k) {
                const std::complex<double> u = a[start + k];
                const std::complex<double> v = a[start + k + length / 2] * w;
                a[start + k] = u + v;
                a[start + k + length / 2] = u - v;
                w *= step;
            }
        }
    }
}

}  // namespace

proto::Levels32 LevelMaker::next(const std::vector<float>& window) {
    std::vector<std::complex<double>> data(kWindow);
    for (size_t i = 0; i < kWindow; ++i) {
        const double x = static_cast<double>(i) / kWindow;
        const double blackman = 0.42 - 0.5 * std::cos(2 * kPi * x) + 0.08 * std::cos(4 * kPi * x);
        data[i] = window[i] * blackman;
    }
    fft(data);

    std::array<int, 100> loud{};  // 0..255 per frequency bin
    for (size_t k = 0; k < smoothed_.size(); ++k) {
        smoothed_[k] = 0.4 * smoothed_[k] + 0.6 * (std::abs(data[k]) / kWindow);
        if (k < loud.size() && smoothed_[k] > 0) {
            const double db = 20.0 * std::log10(smoothed_[k]);
            loud[k] = static_cast<int>(std::clamp((db + 100.0) * 255.0 / 70.0, 0.0, 255.0));
        }
    }

    const int floorLevel = *std::min_element(loud.begin() + 20, loud.begin() + 40);
    int peak = 0;
    for (int v : loud) peak = std::max(peak, v - floorLevel);

    proto::Levels32 bars{};
    if (peak <= 0) return bars;
    for (size_t i = 0; i < bars.size(); ++i) {
        const double scaled = (loud[27 + i] - floorLevel) * 6.0 / peak;
        bars[i] = static_cast<uint8_t>(std::clamp(std::lround(scaled), 0L, 6L));
    }
    return bars;
}
```

- [ ] **Step 5: Build.** Expected: `all tests passed`, `BUILD OK`.

- [ ] **Step 6: Create `src/win/audio.h`**

```cpp
#pragma once
#include <audioclient.h>
#include <windows.h>
#include <wrl/client.h>

#include <string>
#include <vector>

// Is one of these programs making sound on the default output?
class MusicMeter {
public:
    bool playing(const std::vector<std::string>& exeNames);  // names in lower case
};

// Records what the default output is playing.
class Loopback {
public:
    bool start();
    void stop();
    bool running() const { return capture_ != nullptr; }
    void read(std::vector<float>& window);  // keeps the newest window.size() mono samples

private:
    Microsoft::WRL::ComPtr<IAudioClient> client_;
    Microsoft::WRL::ComPtr<IAudioCaptureClient> capture_;
    int channels_ = 0;
};
```

- [ ] **Step 7: Create `src/win/audio.cpp`**

```cpp
#include "audio.h"

#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>

#include <algorithm>
#include <cctype>
#include <cstdio>

#pragma comment(lib, "ole32.lib")

using Microsoft::WRL::ComPtr;

namespace {

ComPtr<IMMDevice> defaultOutput() {
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> device;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                   IID_PPV_ARGS(&enumerator)))) {
        enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
    }
    return device;
}

std::string exeName(DWORD processId) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return "";
    wchar_t path[MAX_PATH];
    DWORD size = MAX_PATH;
    std::string name;
    if (QueryFullProcessImageNameW(process, 0, path, &size)) {
        std::wstring full(path, size);
        for (wchar_t c : full.substr(full.find_last_of(L'\\') + 1)) {
            name += c < 128 ? static_cast<char>(std::tolower(static_cast<int>(c))) : '?';
        }
    }
    CloseHandle(process);
    return name;
}

}  // namespace

bool MusicMeter::playing(const std::vector<std::string>& exeNames) {
    ComPtr<IMMDevice> device = defaultOutput();
    ComPtr<IAudioSessionManager2> manager;
    ComPtr<IAudioSessionEnumerator> sessions;
    if (!device ||
        FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                reinterpret_cast<void**>(manager.GetAddressOf()))) ||
        FAILED(manager->GetSessionEnumerator(&sessions))) {
        return false;
    }
    int count = 0;
    sessions->GetCount(&count);
    for (int i = 0; i < count; ++i) {
        ComPtr<IAudioSessionControl> control;
        ComPtr<IAudioSessionControl2> control2;
        ComPtr<IAudioMeterInformation> meter;
        DWORD processId = 0;
        float peak = 0;
        if (FAILED(sessions->GetSession(i, &control)) || FAILED(control.As(&control2)) ||
            FAILED(control.As(&meter))) {
            continue;
        }
        control2->GetProcessId(&processId);
        if (std::find(exeNames.begin(), exeNames.end(), exeName(processId)) == exeNames.end()) continue;
        if (SUCCEEDED(meter->GetPeakValue(&peak)) && peak > 0.0005f) return true;
    }
    return false;
}

bool Loopback::start() {
    stop();
    ComPtr<IMMDevice> device = defaultOutput();
    WAVEFORMATEX* format = nullptr;
    if (!device ||
        FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                reinterpret_cast<void**>(client_.GetAddressOf()))) ||
        FAILED(client_->GetMixFormat(&format))) {
        return false;
    }
    channels_ = format->nChannels;
    const bool isFloat = format->wBitsPerSample == 32;  // the shared mixer uses 32-bit float
    HRESULT result = E_FAIL;
    if (isFloat) {
        result = client_->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK,
                                     10000000, 0, format, nullptr);  // 1 s buffer
    }
    CoTaskMemFree(format);
    if (FAILED(result) || FAILED(client_->GetService(IID_PPV_ARGS(&capture_))) ||
        FAILED(client_->Start())) {
        std::printf("could not record the PC's sound\n");
        stop();
        return false;
    }
    return true;
}

void Loopback::stop() {
    if (client_) client_->Stop();
    capture_.Reset();
    client_.Reset();
}

void Loopback::read(std::vector<float>& window) {
    if (!capture_) return;
    std::vector<float> fresh;
    UINT32 packet = 0;
    HRESULT result = capture_->GetNextPacketSize(&packet);
    while (SUCCEEDED(result) && packet > 0) {
        BYTE* data = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        if (FAILED(capture_->GetBuffer(&data, &frames, &flags, nullptr, nullptr))) break;
        const float* samples = reinterpret_cast<const float*>(data);
        for (UINT32 f = 0; f < frames; ++f) {
            float sum = 0;
            if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT)) {
                for (int c = 0; c < channels_; ++c) sum += samples[f * channels_ + c];
            }
            fresh.push_back(sum / channels_);
        }
        capture_->ReleaseBuffer(frames);
        result = capture_->GetNextPacketSize(&packet);
    }
    if (FAILED(result)) {  // the output device changed or vanished
        stop();
        return;
    }
    if (fresh.empty()) {  // nothing is playing
        std::fill(window.begin(), window.end(), 0.0f);
    } else if (fresh.size() >= window.size()) {
        std::copy(fresh.end() - window.size(), fresh.end(), window.begin());
    } else {
        std::move(window.begin() + fresh.size(), window.end(), window.begin());
        std::copy(fresh.begin(), fresh.end(), window.end() - fresh.size());
    }
}
```

- [ ] **Step 8: Add the player names to `src/core/settings.h`**

Add `#include <string>` and `#include <vector>` at the top, and inside `namespace settings`:

```cpp
// Feishin plays either itself or through mpv, depending on its player setting.
inline const std::vector<std::string> kMusicApps{"feishin.exe", "mpv.exe"};
```

- [ ] **Step 9: Add music to the run loop in `src/win/app.cpp`**

Add includes:

```cpp
#include "../core/levels.h"
#include "../core/settings.h"
#include "audio.h"
```

After `if (!keys.start([&kb] { showIdle(kb); })) return 1;` add:

```cpp
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;
    MusicMeter meter;
    Loopback loopback;
    LevelMaker maker;
    std::vector<float> window(LevelMaker::kWindow, 0.0f);
    proto::Levels32 lastBars{};
```

Inside `if (now >= nextSlowCheck) {`, after the line `game = findGame(games, running);`, add:

```cpp
            music = meter.playing(settings::kMusicApps);
```

After the closing brace of the `if (!applied || ...)` block, still inside the `while`, add:

```cpp
        if (state == State::Music) {
            if (!loopback.running()) loopback.start();
            loopback.read(window);
            const proto::Levels32 bars = maker.next(window);
            if (!dryRun && bars != lastBars && kb.sendLevels(bars)) lastBars = bars;
        } else {
            loopback.stop();
            lastBars = {};
        }
```

If `loopback.start()` fails it is retried on the next pass; if that floods the log, the cause is a non-float mix format and needs handling.

- [ ] **Step 10: Build, then user checks**

`"$SX/shadowx.exe" run`. Play in Feishin: purple music effect follows the sound. Typing does not change it. Pause: after about 5 s it leaves music. A video in a browser alone does not start music mode.
If `state: music` never appears while Feishin plays, check which process owns the sound (Volume mixer) and update `kMusicApps`.

- [ ] **Step 11: Commit**

```bash
cd ~/shadowx && git add src tests
git commit -m "Music mode: detect Feishin and feed the music effect

Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>"
```

---

### Task 7: Start at login and README

**Files:**
- Create: `install.bat`, `uninstall.bat`, `README.md`

- [ ] **Step 1: Create `install.bat`**

```bat
@echo off
reg add "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v ShadowX /t REG_SZ /d "\"%LOCALAPPDATA%\ShadowX\shadowxw.exe\" run" /f || exit /b 1
start "" "%LOCALAPPDATA%\ShadowX\shadowxw.exe" run
echo Installed. ShadowX starts when you log in.
```

- [ ] **Step 2: Create `uninstall.bat`**

```bat
@echo off
reg delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v ShadowX /f
"%LOCALAPPDATA%\ShadowX\shadowx.exe" stop
```

- [ ] **Step 3: Create `README.md`**

```markdown
# Shadow-X lighting

Changes the EPOMAKER Shadow-X's lighting to match what the PC is doing:
game, music (Feishin), typing or idle.

Quit EPOMAKER Driver before using it. Both talk to the keyboard.

| To | Do |
|---|---|
| Build | `build.bat` |
| Start at login | `install.bat` |
| Remove | `uninstall.bat` |
| Stop now | `%LOCALAPPDATA%\ShadowX\shadowx.exe stop` |
| Put back the old lighting | `shadowx.exe restore` |
| Change games and red keys | edit `games.txt`, rebuild |
| Change colours or speeds | edit `src/core/settings.h`, rebuild |

Stop the program before rebuilding. Log when started at login:
`%LOCALAPPDATA%\ShadowX\shadowx.log`.
```

- [ ] **Step 4: Run `install.bat`, then user restarts or logs out and in**

Expected: the keyboard shows the idle look after login, typing gives ripple, no window appears. EPOMAKER Driver must not auto-start; if it does, the log shows the warning and the user turns off its auto-start.

- [ ] **Step 5: Commit**

```bash
cd ~/shadowx && git add install.bat uninstall.bat README.md
git commit -m "Start at login and document

Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>"
```
