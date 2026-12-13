#include "audio.h"

#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>

#include <algorithm>
#include <cstdio>
#include <cwchar>

#include "../core/settings.h"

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

bool isMusicApp(DWORD processId) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return false;
    wchar_t path[MAX_PATH];
    DWORD size = MAX_PATH;
    bool match = false;
    if (QueryFullProcessImageNameW(process, 0, path, &size)) {
        const wchar_t* slash = std::wcsrchr(path, L'\\');
        const wchar_t* name = slash ? slash + 1 : path;
        for (const wchar_t* app : settings::kMusicApps) match = match || _wcsicmp(name, app) == 0;
    }
    CloseHandle(process);
    return match;
}

}  // namespace

bool musicPlaying() {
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
        if (isMusicApp(processId) && SUCCEEDED(meter->GetPeakValue(&peak)) && peak > 0.0005f) {
            return true;
        }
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
        stop();
        return false;
    }
    channels_ = format->nChannels;
    const bool isFloat = format->wBitsPerSample == 32;  // the shared mixer uses 32-bit float
    HRESULT result = E_FAIL;
    if (isFloat) {
        result = client_->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK,
                                     2000000, 0, format, nullptr);  // 0.2 s buffer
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
    ring_.fill(0.0f);
}

void Loopback::read(std::array<float, LevelMaker::kWindow>& window) {
    if (!capture_) return;
    bool heard = false;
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
            ring_[next_] = sum / channels_;
            next_ = (next_ + 1) % ring_.size();
        }
        heard = heard || frames > 0;
        capture_->ReleaseBuffer(frames);
        result = capture_->GetNextPacketSize(&packet);
    }
    if (FAILED(result)) {  // the output device changed or vanished
        stop();
        return;
    }
    if (!heard) ring_.fill(0.0f);  // nothing is playing
    std::rotate_copy(ring_.begin(), ring_.begin() + next_, ring_.end(), window.begin());
}
