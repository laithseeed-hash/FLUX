#pragma once
#include <Geode/Geode.hpp>
#include <array>

namespace flux {

// max == 1 means an on/off toggle, anything larger is a - / + stepper.
struct Setting {
    int tab;
    char const* key;
    char const* name;
    int def, min, max, step;
    char const* desc;
};

inline constexpr Setting SETTINGS[] = {
    {0, "slot", "Macro slot", 1, 1, 10, 1, "Which saved macro to use"},
    {0, "speed", "Game speed %", 100, 10, 300, 10, "Slows or speeds the game"},
    {0, "block", "Block taps on playback", 1, 0, 1, 1, "Ignore your taps while replaying"},
    {0, "autosave", "Save on level complete", 1, 0, 1, 1, "Uses an empty slot if this one is full"},
    {1, "particles", "Click particles", 1, 0, 1, 1, "Sparks at the player on each tap"},
    {1, "amount", "Particle amount", 10, 2, 30, 2, "Sparks per tap"},
    {1, "size", "Particle size", 5, 2, 14, 1, "How big each spark is"},
    {1, "spread", "Particle spread", 40, 10, 100, 10, "How far sparks fly"},
    {1, "ring", "Click shockwave", 1, 0, 1, 1, "Ring burst on each tap"},
    {1, "lowlag", "Low lag (no effects)", 0, 0, 1, 1, "Turns tap effects off"},
    {2, "badge", "REC / PLAY badge", 1, 0, 1, 1, "Shows REC or PLAY while active"},
    {2, "pulse", "Badge pulse", 1, 0, 1, 1, "Makes the badge breathe"},
    {2, "cps", "CPS counter", 1, 0, 1, 1, "Clicks in the last second"},
    {2, "total", "Click counter", 0, 0, 1, 1, "Clicks this attempt"},
    {2, "inputs", "Macro input count", 0, 0, 1, 1, "Inputs in the current macro"},
    {2, "opacity", "HUD opacity %", 80, 20, 100, 10, "How solid the on-screen text is"},
    {3, "theme", "Color theme", 0, 0, 5, 1, "Six accent colors"},
    {3, "rainbow", "Rainbow mode", 0, 0, 1, 1, "Cycles the accent color"},
    {3, "floatsize", "Floating button size %", 100, 60, 160, 10, "Size of the floating button"},
    {3, "anim", "Menu animations", 1, 0, 1, 1, "Menu slides and pop-ins"},
    {3, "uiscale", "Menu size %", 100, 80, 115, 5, "Applies when the menu reopens"},
    {3, "fab_game", "Button in levels", 1, 0, 1, 1, "Always shown on the pause screen"},
    {3, "fab_menu", "Button in menus", 1, 0, 1, 1, "Main menu, level pages and editor"},
    {3, "fab_alpha", "Button opacity %", 90, 30, 100, 10, "How solid the button is"},
    {3, "fab_lock", "Lock button", 0, 0, 1, 1, "Stops accidental dragging"},
    {4, "sound", "Click sound", 0, 0, 1, 1, "Plays a sound on each tap"},
    {4, "volume", "Click volume %", 50, 10, 100, 10, "How loud the click is"},
};

// Cached so per-frame code never touches the save file's JSON.
inline auto& values() {
    static auto cache = [] {
        std::array<int, std::size(SETTINGS)> out{};
        for (size_t i = 0; i < out.size(); ++i) {
            auto const& s = SETTINGS[i];
            out[i] = std::clamp(geode::Mod::get()->getSavedValue<int>(s.key, s.def), s.min, s.max);
        }
        return out;
    }();
    return cache;
}

inline int get(std::string_view key) {
    for (size_t i = 0; i < std::size(SETTINGS); ++i) {
        if (key == SETTINGS[i].key) return values()[i];
    }
    return 0;
}

inline void set(Setting const& s, int value) {
    value = std::clamp(value, s.min, s.max);
    values()[&s - SETTINGS] = value;
    geode::Mod::get()->setSavedValue<int>(s.key, value);
}

inline cocos2d::ccColor3B accent() {
    if (get("rainbow")) {
        static auto const start = std::chrono::steady_clock::now();
        float t = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count() * 2.f;
        auto wave = [t](float shift) { return static_cast<GLubyte>(150 + 105 * std::sin(t + shift)); };
        return {wave(0.f), wave(2.1f), wave(4.2f)};
    }
    static cocos2d::ccColor3B const themes[] = {
        {0, 230, 255}, {190, 90, 255}, {60, 255, 130},
        {255, 70, 100}, {255, 190, 40}, {255, 255, 255},
    };
    return themes[get("theme")];
}

}
