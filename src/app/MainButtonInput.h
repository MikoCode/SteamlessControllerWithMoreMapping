#pragma once
#include <cstddef>
#include <cstdint>
#include "BackButtonConfig.h"
#include "TrackpadConfig.h"
#include "steam/SteamController.h"

// Reading the controller's own buttons (MainButton) out of a state report.
// Shared by the virtual pad, which delivers the gamepad bindings, and the read
// loop, which delivers key and mouse bindings, so the two cannot disagree about
// what is held.

// Whether a digital main button is down in this report. The triggers are not
// bits — see MainButtonHeld for them.
inline bool MainButtonBit(const uint8_t* buf, size_t n, MainButton b) {
    using SC = SteamController;
    auto bit = [&](size_t idx, uint8_t mask) { return n > idx && (buf[idx] & mask) != 0; };
    switch (b) {
    case MainButton::A:         return bit(2, SC::BTN_A);
    case MainButton::B:         return bit(2, SC::BTN_B);
    case MainButton::X:         return bit(2, SC::BTN_X);
    case MainButton::Y:         return bit(2, SC::BTN_Y);
    case MainButton::LB:        return bit(4, SC::BTN_LB);
    case MainButton::RB:        return bit(3, SC::BTN_RB);
    case MainButton::DPadUp:    return bit(3, SC::BTN_DPAD_UP);
    case MainButton::DPadDown:  return bit(3, SC::BTN_DPAD_DN);
    case MainButton::DPadLeft:  return bit(3, SC::BTN_DPAD_LT);
    case MainButton::DPadRight: return bit(3, SC::BTN_DPAD_RT);
    case MainButton::Menu:      return bit(2, SC::BTN_MENU);
    case MainButton::View:      return bit(3, SC::BTN_VIEW);
    case MainButton::L3:        return bit(3, SC::BTN_LS);
    case MainButton::R3:        return bit(2, SC::BTN_RS);
    case MainButton::Steam:     return bit(4, SC::BTN_STEAM);
    case MainButton::LT:
    case MainButton::RT:
    default:                    return false;
    }
}

// Whether a main button is held this frame, triggers included. A trigger only
// counts as a held button once it has been rebound; on its default it is plain
// analog and never reported here.
inline bool MainButtonHeld(const uint8_t* buf, size_t n, MainButton b,
                           const PadDigital& resolved) {
    if (b == MainButton::LT) return resolved.leftTriggerPulled;
    if (b == MainButton::RT) return resolved.rightTriggerPulled;
    return MainButtonBit(buf, n, b);
}

// A rebound trigger's digital press, with hysteresis. Lets go the moment the
// trigger goes back to its default, so nothing it was holding is stranded.
class MainTriggerPull {
public:
    bool Update(int raw, bool remapped) {
        if (!remapped) { held_ = false; return false; }
        const int pressAt   = static_cast<int>(static_cast<int64_t>(kTriggerRawMax) * kMainTriggerPressPercent / 100);
        const int releaseAt = static_cast<int>(static_cast<int64_t>(kTriggerRawMax) * kMainTriggerReleasePercent / 100);
        if (!held_ && raw >= pressAt)       held_ = true;
        else if (held_ && raw <= releaseAt) held_ = false;
        return held_;
    }
    void Reset() { held_ = false; }

private:
    bool held_ = false;
};
