#pragma once
#include <audioclient.h>
#include <windows.h>
#include <wrl/client.h>

#include <array>

#include "../core/levels.h"

// The process of a music player (settings.h) that is making sound, or 0 if none is.
DWORD playingMusicProcess();

// Records the sound of one process and the processes it started, keeping only the newest slice.
class Loopback {
public:
    bool start(DWORD processId);
    void stop();
    bool running() const { return capture_ != nullptr; }
    DWORD target() const { return target_; }  // the process being recorded
    void read(std::array<float, LevelMaker::kWindow>& window);  // newest samples, oldest first

private:
    Microsoft::WRL::ComPtr<IAudioClient> client_;
    Microsoft::WRL::ComPtr<IAudioCaptureClient> capture_;
    std::array<float, LevelMaker::kWindow> ring_{};  // circular buffer of mono samples
    size_t next_ = 0;                                // where the next sample goes
    DWORD target_ = 0;
};
