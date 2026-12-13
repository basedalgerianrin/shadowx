#include "levels.h"

#include <algorithm>
#include <cmath>

// The maths copies the EPOMAKER app, which uses Web Audio: a 2048-point spectrum (Blackman
// window, 0.4 smoothing, -100..-30 dB mapped to 0..255), then bins 27..58 scaled to 0..6.

namespace {

constexpr float kPi = 3.14159265f;

// Standard radix-2 FFT, in place. The size must be a power of two.
template <size_t N>
void fft(std::array<std::complex<float>, N>& a) {
    for (size_t i = 1, j = 0; i < N; ++i) {
        size_t bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t length = 2; length <= N; length <<= 1) {
        const std::complex<float> step = std::polar(1.0f, -2.0f * kPi / length);
        for (size_t start = 0; start < N; start += length) {
            std::complex<float> w = 1.0f;
            for (size_t k = 0; k < length / 2; ++k) {
                const std::complex<float> u = a[start + k];
                const std::complex<float> v = a[start + k + length / 2] * w;
                a[start + k] = u + v;
                a[start + k + length / 2] = u - v;
                w *= step;
            }
        }
    }
}

}  // namespace

LevelMaker::LevelMaker() {
    for (size_t i = 0; i < kWindow; ++i) {
        const float x = static_cast<float>(i) / kWindow;
        fade_[i] = 0.42f - 0.5f * std::cos(2 * kPi * x) + 0.08f * std::cos(4 * kPi * x);
    }
}

proto::Levels32 LevelMaker::next(const std::array<float, kWindow>& window) {
    for (size_t i = 0; i < kWindow; ++i) data_[i] = window[i] * fade_[i];
    fft(data_);

    std::array<int, kBins> loud{};  // 0..255 per frequency bin
    for (size_t k = 0; k < kBins; ++k) {
        smoothed_[k] = 0.4f * smoothed_[k] + 0.6f * (std::abs(data_[k]) / kWindow);
        if (smoothed_[k] > 0) {
            const float db = 20.0f * std::log10(smoothed_[k]);
            loud[k] = static_cast<int>(std::clamp((db + 100.0f) * 255.0f / 70.0f, 0.0f, 255.0f));
        }
    }

    const int floorLevel = *std::min_element(loud.begin() + 20, loud.begin() + 40);
    const int peak = *std::max_element(loud.begin(), loud.end()) - floorLevel;

    proto::Levels32 bars{};
    if (peak <= 0) return bars;
    for (size_t i = 0; i < bars.size(); ++i) {
        const float scaled = (loud[27 + i] - floorLevel) * 6.0f / peak;
        bars[i] = static_cast<uint8_t>(std::clamp(std::lround(scaled), 0L, 6L));
    }
    return bars;
}
