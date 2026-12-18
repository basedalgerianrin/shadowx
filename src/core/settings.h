#pragma once
#include "protocol.h"

// Everything you might want to tune. Rebuild after changing.
namespace settings {

constexpr proto::Rgb kIdleColour{179, 65, 255};
constexpr proto::Rgb kEffectColour{165, 60, 255};

//                              mode speed bright option flags colour
constexpr proto::Led kIdle{11, 2, 2, 0, 7, kIdleColour};       // Caispring Surging
constexpr proto::Led kTyping{5, 2, 4, 0, 7, kEffectColour};    // ripple
constexpr proto::Led kMusic{22, 4, 4, 0, 4, kEffectColour};    // music, levels sent by us
constexpr proto::Led kPicture{13, 3, 4, 0, 0, {0, 200, 200}};  // User Picture; option picks the slot

// Changing the look while a key is down can leave that key stuck, so wait for this much quiet.
constexpr uint64_t kSwitchQuietMs = 300;

// Feishin plays either itself or through mpv, depending on its player setting.
constexpr const wchar_t* kMusicApps[]{L"feishin.exe", L"mpv.exe"};

}  // namespace settings
