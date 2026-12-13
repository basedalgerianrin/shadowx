#pragma once
#include <windows.h>

#include <functional>
#include <vector>

#include "../core/games.h"

struct Scan {
    const Game* game;   // first game in games.txt order that is running, or nullptr
    bool vendorDriver;  // EPOMAKER's driver is running
};

// Walks the process list once, without building a copy of it.
Scan scanProcesses(const std::vector<Game>& games);

// Is any key down right now? Only the yes/no leaves this function.
bool anyKeyHeld();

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
