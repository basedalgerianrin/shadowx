#pragma once
#include <audioclient.h>
#include <windows.h>
#include <wrl/client.h>

#include <array>

#include "../core/levels.h"

// Is one of the music players in settings.h making sound on the default output?
bool musicPlaying();

// Records what the default output is playing, keeping only the newest slice.
class Loopback {
public:
    bool start();
    void stop();
    bool running() const { return capture_ != nullptr; }
    void read(std::array<float, LevelMaker::kWindow>& window);  // newest samples, oldest first

private:
    Microsoft::WRL::ComPtr<IAudioClient> client_;
    Microsoft::WRL::ComPtr<IAudioCaptureClient> capture_;
    std::array<float, LevelMaker::kWindow> ring_{};  // circular buffer of mono samples
    size_t next_ = 0;                                // where the next sample goes
    int channels_ = 0;
};
