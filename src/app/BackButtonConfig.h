#pragma once
#include <cstdint>
#include <string>

// Built-in actions a back paddle can be mapped to.
// Values are stable — persisted as DWORDs in the registry.
// Entries 0-11 match the original ordering so existing settings are preserved.
enum class BackButtonAction : uint8_t {
    // Row 1 — face buttons
    A = 0, B, X, Y,
    // Row 2 — bumpers / triggers (Steam nomenclature: L1, L2, R1, R2)
    LB, RB, LT, RT,
    // Row 3 — d-pad
    DPadUp, DPadDown, DPadLeft, DPadRight,
    // Row 4 — stick clicks, menu buttons, mouse buttons, and "none" (paddle does nothing)
    LeftMouseButton, RightMouseButton,
    None,
    Menu, View,
    L3, R3,
    // Row 5 — system actions. Appended, so a profile naming it reads back as
    // None (see Unpack) on a build that predates it rather than as some other
    // action that happened to take the value.
    TouchKeyboard,
    // The virtual pad's system buttons. Appended for the same reason.
    Guide, TouchpadClick,
    COUNT
};

// String IDs match the JS input catalog (used in JSON messages to/from WebView2).
inline const char* BackButtonActionId(BackButtonAction a) {
    static const char* ids[] = {
        "A","B","X","Y",
        "LB","RB","LT","RT",
        "Up","Down","Left","Right",
        "leftMouse","rightMouse",
        "none","menu","view","L3","R3",
        "touchKeyboard",
        "guide","touchpadClick"
    };
    auto i = static_cast<size_t>(a);
    return i < static_cast<size_t>(BackButtonAction::COUNT) ? ids[i] : "none";
}

inline BackButtonAction BackButtonActionFromId(const std::string& id) {
    if (id == "A")          return BackButtonAction::A;
    if (id == "B")          return BackButtonAction::B;
    if (id == "X")          return BackButtonAction::X;
    if (id == "Y")          return BackButtonAction::Y;
    if (id == "LB")         return BackButtonAction::LB;
    if (id == "RB")         return BackButtonAction::RB;
    if (id == "LT")         return BackButtonAction::LT;
    if (id == "RT")         return BackButtonAction::RT;
    if (id == "Up")         return BackButtonAction::DPadUp;
    if (id == "Down")       return BackButtonAction::DPadDown;
    if (id == "Left")       return BackButtonAction::DPadLeft;
    if (id == "Right")      return BackButtonAction::DPadRight;
    if (id == "leftMouse")  return BackButtonAction::LeftMouseButton;
    if (id == "rightMouse") return BackButtonAction::RightMouseButton;
    if (id == "menu")       return BackButtonAction::Menu;
    if (id == "view")       return BackButtonAction::View;
    if (id == "L3")         return BackButtonAction::L3;
    if (id == "R3")         return BackButtonAction::R3;
    if (id == "touchKeyboard") return BackButtonAction::TouchKeyboard;
    if (id == "guide")      return BackButtonAction::Guide;
    if (id == "touchpadClick") return BackButtonAction::TouchpadClick;
    return BackButtonAction::None;
}

// A paddle binding: either one of the built-in actions above, or a value drawn
// from a space too large to enumerate (a keyboard virtual-key code, an extended
// mouse button).
//
// Persisted as a single DWORD, (mods << 24) | (kind << 16) | code. Every value
// written by builds that stored a bare BackButtonAction is 0-18, so its kind
// bits are already zero and it decodes as Kind::Action; every value written
// before modifiers existed has zero in the top byte and decodes as a plain
// key — old settings load unchanged with no migration step.
struct BackButtonBinding {
    enum class Kind : uint8_t {
        Action      = 0,  // code is a BackButtonAction
        Key         = 1,  // code is a Windows virtual-key code
        MouseButton = 2,  // code is a MouseButtonCode
    };

    // Extended mouse buttons. Left and right live in BackButtonAction instead,
    // where they were first persisted.
    enum class MouseButtonCode : uint16_t { Middle = 0, X1 = 1, X2 = 2, COUNT };

    // Held alongside a Kind::Key binding, so a paddle can send Ctrl+Alt+K
    // rather than one key. Meaningless on the other kinds and ignored there.
    //
    // Windows is in this set even though it cannot be captured by pressing it:
    // the Start menu opens on the way, before any page sees the key. It is
    // set from its toggle in the picker instead, which is the whole reason
    // modifiers are a separate field rather than more virtual-key codes.
    enum Modifier : uint8_t {
        ModNone  = 0,
        ModCtrl  = 1 << 0,
        ModAlt   = 1 << 1,
        ModShift = 1 << 2,
        ModWin   = 1 << 3,
        ModAll   = ModCtrl | ModAlt | ModShift | ModWin,
    };

    Kind     kind = Kind::Action;
    uint16_t code = static_cast<uint16_t>(BackButtonAction::None);
    uint8_t  mods = ModNone;

    static BackButtonBinding FromAction(BackButtonAction a) {
        return { Kind::Action, static_cast<uint16_t>(a) };
    }
    static BackButtonBinding FromKey(uint16_t vk, uint8_t modifiers = ModNone) {
        return { Kind::Key, vk, static_cast<uint8_t>(modifiers & ModAll) };
    }
    static BackButtonBinding FromMouseButton(MouseButtonCode b) {
        return { Kind::MouseButton, static_cast<uint16_t>(b) };
    }

    bool HasModifiers() const { return kind == Kind::Key && mods != ModNone; }

    bool IsAction() const { return kind == Kind::Action; }

    // The built-in action this binding names, or None when it is a key or an
    // extended mouse button. Callers that only understand actions can switch on
    // this directly — anything they cannot represent reads as "do nothing".
    BackButtonAction AsAction() const {
        return kind == Kind::Action ? static_cast<BackButtonAction>(code)
                                    : BackButtonAction::None;
    }
    bool IsAction(BackButtonAction a) const {
        return kind == Kind::Action && code == static_cast<uint16_t>(a);
    }

    bool operator==(const BackButtonBinding& o) const {
        return kind == o.kind && code == o.code && mods == o.mods;
    }
    bool operator!=(const BackButtonBinding& o) const { return !(*this == o); }

    uint32_t Pack() const {
        return (static_cast<uint32_t>(mods) << 24)
             | (static_cast<uint32_t>(kind) << 16)
             | code;
    }

    // Anything unrecognised — a corrupt value, or one written by a future build
    // that knows kinds we do not — degrades to None rather than being applied.
    static BackButtonBinding Unpack(uint32_t packed) {
        const auto kind = static_cast<Kind>((packed >> 16) & 0xFF);
        const auto code = static_cast<uint16_t>(packed & 0xFFFF);
        // Unknown modifier bits are dropped rather than rejecting the whole
        // binding: the key it names is still exactly what the user chose.
        const auto mods = static_cast<uint8_t>((packed >> 24) & ModAll);
        switch (kind) {
        case Kind::Action:
            return code < static_cast<uint16_t>(BackButtonAction::COUNT)
                 ? BackButtonBinding{ Kind::Action, code }
                 : BackButtonBinding{};
        case Kind::Key:
            return code != 0 ? BackButtonBinding{ Kind::Key, code, mods }
                             : BackButtonBinding{};
        case Kind::MouseButton:
            return code < static_cast<uint16_t>(MouseButtonCode::COUNT)
                 ? BackButtonBinding{ Kind::MouseButton, code }
                 : BackButtonBinding{};
        }
        return {};
    }

    // Wire format for the WebView2 UI. Built-in actions keep their bare ids
    // ("A", "leftMouse", "none"); the open-ended kinds are prefixed. Staying
    // with flat strings keeps the hand-rolled JSON reader in RemapWindow usable.
    std::string Id() const {
        switch (kind) {
        case Kind::Key:
            // Modifiers ride in the same number they occupy in the packed
            // form, so an unmodified key produces exactly the string earlier
            // builds did and profiles written by them still read back.
            return "key:" + std::to_string((static_cast<uint32_t>(mods) << 16) | code);
        case Kind::MouseButton:
            switch (static_cast<MouseButtonCode>(code)) {
            case MouseButtonCode::Middle: return "mouse:middle";
            case MouseButtonCode::X1:     return "mouse:x1";
            case MouseButtonCode::X2:     return "mouse:x2";
            default:                      return "none";
            }
        case Kind::Action:
        default:
            return BackButtonActionId(AsAction());
        }
    }

    static BackButtonBinding FromId(const std::string& id) {
        if (id.rfind("key:", 0) == 0) {
            uint32_t value = 0;
            for (size_t i = 4; i < id.size(); ++i) {
                if (id[i] < '0' || id[i] > '9') return {};
                value = value * 10 + static_cast<uint32_t>(id[i] - '0');
                if (value > 0xFFFFFF) return {};  // room for the modifier byte
            }
            const auto vk = static_cast<uint16_t>(value & 0xFFFF);
            const auto mods = static_cast<uint8_t>((value >> 16) & ModAll);
            return vk != 0 ? FromKey(vk, mods) : BackButtonBinding{};
        }
        if (id == "mouse:middle") return FromMouseButton(MouseButtonCode::Middle);
        if (id == "mouse:x1")     return FromMouseButton(MouseButtonCode::X1);
        if (id == "mouse:x2")     return FromMouseButton(MouseButtonCode::X2);
        return FromAction(BackButtonActionFromId(id));
    }
};

// The controller's own buttons — everything a game already sees through the
// virtual pad — made rebindable alongside the paddles. Each one carries an
// ordinary binding, and the default is the button itself (A sends A, the
// Steam button sends Guide), so a profile that never touches these behaves
// exactly as every build before them did.
//
// The triggers are here too, as a digital "pulled" input: left on their
// default they stay plain analog passthrough, and rebound they stop reaching
// the game as a trigger and press their binding instead once pulled past
// kMainTriggerPressPercent.
//
// Order is stable: it is the order the rows are dispatched in, and the index
// the read loop records what each one is holding under.
enum class MainButton : uint8_t {
    A = 0, B, X, Y,
    LB, RB,
    LT, RT,
    DPadUp, DPadDown, DPadLeft, DPadRight,
    Menu, View,
    L3, R3,
    Steam,
    COUNT
};
inline constexpr size_t kMainButtonCount = static_cast<size_t>(MainButton::COUNT);

// Where a rebound trigger counts as pulled, and where it lets go again. The
// gap keeps a finger resting near the line from chattering the binding.
inline constexpr uint32_t kMainTriggerPressPercent   = 30;
inline constexpr uint32_t kMainTriggerReleasePercent = 20;

struct MainButtonInfo {
    const char*      wireId;     // key on the settings page's wire, e.g. "btnA"
    const wchar_t*   regName;    // registry value name, e.g. L"BtnA"
    BackButtonAction identity;   // what the button sends by default
};

inline const MainButtonInfo& MainButtonInfoOf(MainButton b) {
    static const MainButtonInfo info[kMainButtonCount] = {
        { "btnA",     L"BtnA",     BackButtonAction::A },
        { "btnB",     L"BtnB",     BackButtonAction::B },
        { "btnX",     L"BtnX",     BackButtonAction::X },
        { "btnY",     L"BtnY",     BackButtonAction::Y },
        { "btnLB",    L"BtnLB",    BackButtonAction::LB },
        { "btnRB",    L"BtnRB",    BackButtonAction::RB },
        { "btnLT",    L"BtnLT",    BackButtonAction::LT },
        { "btnRT",    L"BtnRT",    BackButtonAction::RT },
        { "btnUp",    L"BtnUp",    BackButtonAction::DPadUp },
        { "btnDown",  L"BtnDown",  BackButtonAction::DPadDown },
        { "btnLeft",  L"BtnLeft",  BackButtonAction::DPadLeft },
        { "btnRight", L"BtnRight", BackButtonAction::DPadRight },
        { "btnMenu",  L"BtnMenu",  BackButtonAction::Menu },
        { "btnView",  L"BtnView",  BackButtonAction::View },
        { "btnL3",    L"BtnL3",    BackButtonAction::L3 },
        { "btnR3",    L"BtnR3",    BackButtonAction::R3 },
        { "btnSteam", L"BtnSteam", BackButtonAction::Guide },
    };
    const auto i = static_cast<size_t>(b);
    return info[i < kMainButtonCount ? i : 0];
}

inline BackButtonBinding DefaultMainBinding(MainButton b) {
    return BackButtonBinding::FromAction(MainButtonInfoOf(b).identity);
}

struct MainButtonConfig {
    BackButtonBinding binding[kMainButtonCount] = {
        DefaultMainBinding(MainButton::A),      DefaultMainBinding(MainButton::B),
        DefaultMainBinding(MainButton::X),      DefaultMainBinding(MainButton::Y),
        DefaultMainBinding(MainButton::LB),     DefaultMainBinding(MainButton::RB),
        DefaultMainBinding(MainButton::LT),     DefaultMainBinding(MainButton::RT),
        DefaultMainBinding(MainButton::DPadUp), DefaultMainBinding(MainButton::DPadDown),
        DefaultMainBinding(MainButton::DPadLeft), DefaultMainBinding(MainButton::DPadRight),
        DefaultMainBinding(MainButton::Menu),   DefaultMainBinding(MainButton::View),
        DefaultMainBinding(MainButton::L3),     DefaultMainBinding(MainButton::R3),
        DefaultMainBinding(MainButton::Steam),
    };

    const BackButtonBinding& operator[](MainButton b) const {
        return binding[static_cast<size_t>(b)];
    }
    BackButtonBinding& operator[](MainButton b) {
        return binding[static_cast<size_t>(b)];
    }

    // A trigger left on its default stays analog; anything else replaces it.
    bool TriggerRemapped(MainButton t) const {
        return (*this)[t] != DefaultMainBinding(t);
    }

    bool operator==(const MainButtonConfig& o) const {
        for (size_t i = 0; i < kMainButtonCount; ++i)
            if (binding[i] != o.binding[i]) return false;
        return true;
    }
    bool operator!=(const MainButtonConfig& o) const { return !(*this == o); }
};

// Registry round trip, shared by the default profile (TrayApp) and the game
// profiles (GameProfiles) so the value names cannot drift apart. A value that
// is absent — every profile written before these existed — reads back as the
// button itself.
template <class ReadDw>
inline MainButtonConfig ReadMainButtons(ReadDw&& readDw) {
    MainButtonConfig c;
    for (size_t i = 0; i < kMainButtonCount; ++i) {
        const auto b = static_cast<MainButton>(i);
        c.binding[i] = BackButtonBinding::Unpack(
            readDw(MainButtonInfoOf(b).regName, DefaultMainBinding(b).Pack()));
    }
    return c;
}

template <class WriteDw>
inline void WriteMainButtons(const MainButtonConfig& c, WriteDw&& writeDw) {
    for (size_t i = 0; i < kMainButtonCount; ++i)
        writeDw(MainButtonInfoOf(static_cast<MainButton>(i)).regName, c.binding[i].Pack());
}

struct BackButtonConfig {
    // Default: the upper paddles left-click the mouse (this used to be the
    // "Back Buttons as Mouse Click" tray toggle), the lower paddles are unbound.
    BackButtonBinding l4 = BackButtonBinding::FromAction(BackButtonAction::LeftMouseButton);
    BackButtonBinding l5 = BackButtonBinding::FromAction(BackButtonAction::None);
    BackButtonBinding r4 = BackButtonBinding::FromAction(BackButtonAction::LeftMouseButton);
    BackButtonBinding r5 = BackButtonBinding::FromAction(BackButtonAction::None);
    // The "..." button between the trackpads. Not a paddle, but it is the same
    // kind of thing — one physical button bound to one output — so it lives
    // with them. Unbound by default: nothing here used to read it.
    BackButtonBinding qam = BackButtonBinding::FromAction(BackButtonAction::None);
};
