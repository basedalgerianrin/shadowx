#pragma once
#include <cstdint>

enum class State { Idle, Typing, Music, Game };

struct Inputs {
    bool gameRunning;
    bool musicPlaying;
    bool keyPressed;  // since the last update
};

// Decides which look to show. Highest wins: Game, Music, Typing, Idle.
class StateMachine {
public:
    static constexpr uint64_t kNoTimeout = UINT64_MAX;

    State update(const Inputs& in, uint64_t nowMs);

    // How long until a timeout can change the state, so the caller can sleep that long.
    uint64_t msUntilTimeout(uint64_t nowMs) const;

private:
    static constexpr uint64_t kTypingMs = 15000;
    static constexpr uint64_t kMusicGraceMs = 5000;

    uint64_t typingUntil_ = 0;  // times in the past mean "not active"
    uint64_t musicUntil_ = 0;
};
