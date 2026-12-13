#include "app.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>

#include "../core/settings.h"
#include "../core/state.h"
#include "audio.h"
#include "detect.h"
#include "looks.h"

namespace {

constexpr wchar_t kStopEvent[] = L"Local\\ShadowXStop";
constexpr wchar_t kRunMutex[] = L"Local\\ShadowXRun";
constexpr uint64_t kScanMs = 2000;  // how often to look for games, music and a lost keyboard
constexpr uint64_t kBarsMs = 30;    // how often the music bars are redrawn

const char* stateName(State s) {
    switch (s) {
        case State::Game: return "game";
        case State::Music: return "music";
        case State::Typing: return "typing";
        default: return "idle";
    }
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
    // Not _wfreopen_s: it stops anyone else opening the log while we run.
#pragma warning(suppress : 4996)
    if (_wfreopen((dataDir() + L"shadowx.log").c_str(), L"w", stdout)) {
        std::setvbuf(stdout, nullptr, _IONBF, 0);  // write each line at once
    }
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

    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;
    static LevelMaker maker;  // static: these buffers are too big for the stack
    static Loopback loopback;
    static std::array<float, LevelMaker::kWindow> window;
    proto::Levels32 lastBars{};
    bool music = false;
    DWORD musicProcess = 0;  // the player that was last heard
    uint64_t nextBars = 0;
    uint64_t nextRecordTry = 0;

    State shown = State::Idle;
    const Game* shownGame = nullptr;
    const Game* game = nullptr;
    bool applied = false;
    bool warned = false;
    uint64_t nextScan = 0;
    uint64_t lastKey = 0;

    while (!keys.shuttingDown()) {
        keys.pump();
        const uint64_t now = GetTickCount64();

        if (now >= nextScan) {
            nextScan = now + kScanMs;
            const Scan scan = scanProcesses(games);
            game = scan.game;
            const DWORD playing = playingMusicProcess();
            music = playing != 0;
            if (music) musicProcess = playing;
            if (!warned && scan.vendorDriver) {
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
        const bool pressed = keys.takePress();  // true for releases and repeats too
        if (pressed) lastKey = now;
        const State state = machine.update({game != nullptr, music, pressed}, now);

        const bool changed = !applied || state != shown || (state == State::Game && game != shownGame);
        const bool safe = changed && now - lastKey >= settings::kSwitchQuietMs && !anyKeyHeld();
        if (kb.connected() && safe) {
            std::printf("state: %s%s%s\n", stateName(state), game ? " - " : "",
                        game ? game->name.c_str() : "");
            applied = apply(kb, state, game);
            shown = state;
            shownGame = game;
        }

        // Sound is only recorded while the music look is on the keyboard.
        const bool drawing = state == State::Music && shown == State::Music && kb.connected();
        if (!drawing) {
            loopback.stop();
            lastBars = {};
        } else if (now >= nextBars) {
            nextBars = now + kBarsMs;
            if (loopback.running() && loopback.target() != musicProcess) loopback.stop();
            if (!loopback.running() && now >= nextRecordTry && !loopback.start(musicProcess)) {
                nextRecordTry = now + kScanMs;
            }
            loopback.read(window);
            const proto::Levels32 bars = maker.next(window);
            if (!dryRun && bars != lastBars && kb.sendLevels(bars)) lastBars = bars;
        }

        // Sleep until a key press or other message, the stop signal, or the next timer.
        const uint64_t after = GetTickCount64();
        const uint64_t scanIn = nextScan > after ? nextScan - after : 0;
        uint64_t wait = std::min(scanIn, machine.msUntilTimeout(after));
        if (changed && !safe) wait = std::min<uint64_t>(wait, 50);  // a change is waiting for quiet
        if (drawing) wait = std::min(wait, nextBars > after ? nextBars - after : 0);
        const DWORD sleepMs = static_cast<DWORD>(wait);
        if (MsgWaitForMultipleObjectsEx(1, &stop, sleepMs, QS_ALLINPUT, MWMO_INPUTAVAILABLE) ==
            WAIT_OBJECT_0) {
            break;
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
