#include "../src/core/state.h"
#include "check.h"

void testState() {
    StateMachine m;
    CHECK(m.update({false, false, false}, 0) == State::Idle);
    CHECK(m.msUntilTimeout(0) == StateMachine::kNoTimeout);  // idle can sleep for good

    CHECK(m.update({false, false, true}, 1000) == State::Typing);
    CHECK(m.msUntilTimeout(1000) == 15000);
    CHECK(m.update({false, false, false}, 15999) == State::Typing);
    CHECK(m.update({false, false, false}, 16000) == State::Idle);

    CHECK(m.update({false, true, false}, 40000) == State::Music);
    CHECK(m.update({false, true, true}, 41000) == State::Music);    // typing does not interrupt
    CHECK(m.msUntilTimeout(43000) == 3000);                         // music grace left
    CHECK(m.update({false, false, false}, 45999) == State::Music);  // 5 s grace
    CHECK(m.update({false, false, false}, 46000) == State::Typing);  // typed at 41 s

    CHECK(m.update({true, true, false}, 50000) == State::Game);
    CHECK(m.update({false, false, false}, 200000) == State::Idle);
}
