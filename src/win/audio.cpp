#include "audio.h"

#include <audioclientactivationparams.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <wrl/implements.h>

#include <algorithm>
#include <cstdio>
#include <cwchar>

#include "../core/settings.h"

#pragma comment(lib, "mmdevapi.lib")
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

constexpr WORD kChannels = 2;
constexpr DWORD kSampleRate = 48000;

// Windows calls this back when the recording device is ready. FtmBase lets it be called from
// any thread.
class Activation
    : public Microsoft::WRL::RuntimeClass<
          Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, Microsoft::WRL::FtmBase,
          IActivateAudioInterfaceCompletionHandler> {
public:
    HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    ~Activation() { CloseHandle(done); }
    STDMETHODIMP ActivateCompleted(IActivateAudioInterfaceAsyncOperation*) override {
        SetEvent(done);
        return S_OK;
    }
};

// A recorder that hears only this process and its children (Windows 10 2004 or later).
ComPtr<IAudioClient> processRecorder(DWORD processId) {
    AUDIOCLIENT_ACTIVATION_PARAMS params{};
    params.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
    params.ProcessLoopbackParams.TargetProcessId = processId;
    params.ProcessLoopbackParams.ProcessLoopbackMode =
        PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
    PROPVARIANT argument{};
    argument.vt = VT_BLOB;
    argument.blob.cbSize = sizeof(params);
    argument.blob.pBlobData = reinterpret_cast<BYTE*>(&params);

    ComPtr<Activation> activation = Microsoft::WRL::Make<Activation>();
    ComPtr<IActivateAudioInterfaceAsyncOperation> operation;
    ComPtr<IUnknown> unknown;
    ComPtr<IAudioClient> client;
    HRESULT result = E_FAIL;
    if (SUCCEEDED(ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK,
                                              __uuidof(IAudioClient), &argument, activation.Get(),
                                              &operation)) &&
        WaitForSingleObject(activation->done, 1000) == WAIT_OBJECT_0 &&
        SUCCEEDED(operation->GetActivateResult(&result, &unknown)) && SUCCEEDED(result)) {
        unknown.As(&client);
    }
    return client;
}

}  // namespace

DWORD playingMusicProcess() {
    ComPtr<IMMDevice> device = defaultOutput();
    ComPtr<IAudioSessionManager2> manager;
    ComPtr<IAudioSessionEnumerator> sessions;
    if (!device ||
        FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                reinterpret_cast<void**>(manager.GetAddressOf()))) ||
        FAILED(manager->GetSessionEnumerator(&sessions))) {
        return 0;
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
            return processId;
        }
    }
    return 0;
}

bool Loopback::start(DWORD processId) {
    stop();
    target_ = processId;
    // This recorder has no format of its own, so we ask for the one we want.
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    format.nChannels = kChannels;
    format.nSamplesPerSec = kSampleRate;
    format.wBitsPerSample = 32;
    format.nBlockAlign = kChannels * sizeof(float);
    format.nAvgBytesPerSec = kSampleRate * format.nBlockAlign;

    client_ = processRecorder(processId);
    if (!client_ ||
        FAILED(client_->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                   AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM,
                                   2000000, 0, &format, nullptr)) ||  // 0.2 s buffer
        FAILED(client_->GetService(IID_PPV_ARGS(&capture_))) || FAILED(client_->Start())) {
        std::printf("could not record the music player's sound\n");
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
                for (int c = 0; c < kChannels; ++c) sum += samples[f * kChannels + c];
            }
            ring_[next_] = sum / kChannels;
            next_ = (next_ + 1) % ring_.size();
        }
        heard = heard || frames > 0;
        capture_->ReleaseBuffer(frames);
        result = capture_->GetNextPacketSize(&packet);
    }
    if (FAILED(result)) {  // the recording broke; the next tick restarts it
        stop();
        return;
    }
    if (!heard) ring_.fill(0.0f);  // nothing is playing
    std::rotate_copy(ring_.begin(), ring_.begin() + next_, ring_.end(), window.begin());
}
