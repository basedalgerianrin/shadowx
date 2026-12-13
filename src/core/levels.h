#pragma once
#include <array>
#include <complex>
#include <cstddef>

#include "protocol.h"

// Turns the latest slice of sound into the 32 bars the keyboard's music effect draws.
// All its memory is inside the object, so nothing is allocated while music plays.
class LevelMaker {
public:
    static constexpr size_t kWindow = 2048;

    LevelMaker();
    proto::Levels32 next(const std::array<float, kWindow>& window);

private:
    static constexpr size_t kBins = 100;  // the only frequencies the bars look at

    std::array<float, kWindow> fade_;  // Blackman window, computed once
    std::array<std::complex<float>, kWindow> data_;
    std::array<float, kBins> smoothed_{};
};
