#include "state.h"

State StateMachine::update(const Inputs& in, uint64_t nowMs) {
    if (in.keyPressed) typingUntil_ = nowMs + kTypingMs;
    if (in.musicPlaying) musicUntil_ = nowMs + kMusicGraceMs;

    if (in.gameRunning) return State::Game;
    if (nowMs < musicUntil_) return State::Music;
    if (nowMs < typingUntil_) return State::Typing;
    return State::Idle;
}

uint64_t StateMachine::msUntilTimeout(uint64_t nowMs) const {
    if (nowMs < musicUntil_) return musicUntil_ - nowMs;
    if (nowMs < typingUntil_) return typingUntil_ - nowMs;
    return kNoTimeout;
}
