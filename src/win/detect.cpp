#include "detect.h"

#include <tlhelp32.h>

#include <string>

#pragma comment(lib, "user32.lib")

namespace {

// Game exe names are plain ASCII.
bool sameName(const wchar_t* process, const std::string& exe) {
    size_t i = 0;
    for (; process[i] && i < exe.size(); ++i) {
        wchar_t c = process[i];
        if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
        if (c != static_cast<unsigned char>(exe[i])) return false;
    }
    return !process[i] && i == exe.size();
}

}  // namespace

bool anyKeyHeld() {
    for (int key = VK_BACK; key <= 0xFE; ++key) {  // starting at VK_BACK skips mouse buttons
        if (GetAsyncKeyState(key) & 0x8000) return true;
    }
    return false;
}

Scan scanProcesses(const std::vector<Game>& games) {
    Scan scan{nullptr, false};
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return scan;

    size_t best = games.size();
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)) {
        if (sameName(entry.szExeFile, "iot_driver_v190.exe")) scan.vendorDriver = true;
        for (size_t i = 0; i < best; ++i) {
            if (sameName(entry.szExeFile, games[i].exe)) best = i;
        }
    }
    CloseHandle(snapshot);
    if (best < games.size()) scan.game = &games[best];
    return scan;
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
