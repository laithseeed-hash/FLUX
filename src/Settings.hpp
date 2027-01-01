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
    {1, "nodeath", "Hide death effect", 0, 0, 1, 1, "No explosion when you die"},
    {1, "noflash", "Hide respawn flash", 0, 0, 1, 1, "No flash when you respawn"},
    {1, "lowlag", "Low lag (no effects)", 0, 0, 1, 1, "Turns tap effects off"},
    {2, "badge", "REC / PLAY badge", 1, 0, 1, 1, "Shows REC or PLAY while active"},
    {2, "pulse", "Badge pulse", 1, 0, 1, 1, "Makes the badge breathe"},
    {2, "cps", "CPS counter", 1, 0, 1, 1, "Clicks in the last second"},
    {2, "total", "Click counter", 0, 0, 1, 1, "Clicks this attempt"},
    {2, "inputs", "Macro input count", 0, 0, 1, 1, "Inputs in the current macro"},
    {2, "progress", "Time and progress", 1, 0, 1, 1, "Timer and playback bar"},
    {2, "accuracy", "Noclip accuracy", 1, 0, 1, 1, "Accuracy and deaths in noclip"},
    {2, "frame", "Tick counter", 0, 0, 1, 1, "Current physics tick"},
    {2, "opacity", "HUD opacity %", 80, 20, 100, 10, "How solid the on-screen text is"},
    {3, "theme", "Color theme", 0, 0, 11, 1, "Last one uses your own colors"},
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
    {4, "safe", "Safe mode", 1, 0, 1, 1, "No progress on replays or speed hack"},
    {4, "noclip", "Noclip (testing)", 0, 0, 1, 1, "No deaths. These runs never count"},
    {4, "pitch", "Audio follows speed", 1, 0, 1, 1, "Music matches the game speed"},
    {4, "hitbox", "Show hitboxes", 0, 0, 1, 1, "Practice aid. These runs never count"},
    {4, "framestep", "Frame step (beta)", 0, 0, 1, 1, "Freeze and advance tick by tick"},
    {4, "practicefix", "Practice fix", 1, 0, 1, 1, "Restores speed at checkpoints"},
    {4, "seedlock", "Lock random seed", 1, 0, 1, 1, "Same random triggers on replay"},
    {4, "loop", "Loop playback", 0, 0, 1, 1, "Restarts when a replay finishes"},
    {4, "inputfix", "Input fixes", 0, 0, 1, 1, "Snaps to recorded spot on presses"},
    {4, "offset", "Playback offset", 0, -10, 10, 1, "Shifts the replay by ticks"},
    {4, "autoclick", "Auto clicker", 0, 0, 1, 1, "Testing. These runs never count"},
    {4, "autoevery", "Auto click gap", 24, 4, 120, 4, "Ticks between clicks"},
    {4, "mirror", "Mirror inputs", 0, 0, 1, 1, "2-player levels: one tap, both move"},
    {4, "framefix", "Frame fixes", 0, 0, 1, 1, "Records and restores every tick"},
    {4, "respawn", "Instant respawn", 0, 0, 1, 1, "Skips the wait after dying"},
    {4, "trail", "Hitbox trail", 0, 0, 1, 1, "Needs Show hitboxes"},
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

struct Theme { char const* name; cocos2d::ccColor3B accent, panel; };

inline constexpr Theme THEMES[] = {
    {"Cyber", {0, 230, 255}, {17, 19, 32}},      {"Violet", {190, 90, 255}, {26, 18, 40}},
    {"Emerald", {60, 255, 130}, {12, 30, 24}},   {"Crimson", {255, 70, 100}, {36, 14, 20}},
    {"Amber", {255, 190, 40}, {34, 26, 14}},     {"Mono", {255, 255, 255}, {22, 22, 22}},
    {"Midnight", {100, 140, 255}, {8, 10, 24}},  {"Ocean", {40, 200, 200}, {8, 30, 42}},
    {"Aurora", {130, 255, 210}, {20, 20, 44}},   {"Rose", {255, 140, 190}, {38, 20, 32}},
    {"Sunset", {255, 130, 60}, {40, 18, 30}},    {"Custom", {0, 230, 255}, {17, 19, 32}},
};

// Custom colors are saved as one 0xRRGGBB number each.
inline cocos2d::ccColor3B savedColor(char const* key, cocos2d::ccColor3B fallback) {
    int packed = geode::Mod::get()->getSavedValue<int>(key, (fallback.r << 16) | (fallback.g << 8) | fallback.b);
    return {static_cast<GLubyte>(packed >> 16), static_cast<GLubyte>(packed >> 8), static_cast<GLubyte>(packed)};
}

inline void saveColor(char const* key, cocos2d::ccColor3B c) {
    geode::Mod::get()->setSavedValue<int>(key, (c.r << 16) | (c.g << 8) | c.b);
}

// The theme's own accent, ignoring rainbow mode.
inline cocos2d::ccColor3B themeAccent() {
    int theme = get("theme");
    return theme == 11 ? savedColor("custom-accent", THEMES[11].accent) : THEMES[theme].accent;
}

inline cocos2d::ccColor3B accent() {
    if (get("rainbow")) {
        static auto const start = std::chrono::steady_clock::now();
        float t = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count() * 2.f;
        auto wave = [t](float shift) { return static_cast<GLubyte>(150 + 105 * std::sin(t + shift)); };
        return {wave(0.f), wave(2.1f), wave(4.2f)};
    }
    return themeAccent();
}

inline cocos2d::ccColor3B panel() {
    int theme = get("theme");
    return theme == 11 ? savedColor("custom-panel", THEMES[11].panel) : THEMES[theme].panel;
}

// What the menu shows next to a slider.
inline std::string shown(Setting const& s) {
    int value = get(s.key);
    return std::string_view(s.key) == "theme" ? std::string(THEMES[value].name) : std::to_string(value);
}

}
