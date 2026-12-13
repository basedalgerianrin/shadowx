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

std::wstring dataDir();           // folder of the running exe, ends with '\'
bool ensureBackup(Keyboard& kb);  // saves the current lighting once, before any write
