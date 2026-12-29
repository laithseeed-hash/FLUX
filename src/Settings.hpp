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
};

inline constexpr Setting SETTINGS[] = {
    {0, "slot", "Macro slot", 1, 1, 10, 1},
    {0, "speed", "Game speed %", 100, 10, 300, 10},
    {0, "block", "Block taps on playback", 1, 0, 1, 1},
    {0, "autosave", "Save on level complete", 1, 0, 1, 1},
    {1, "particles", "Click particles", 1, 0, 1, 1},
    {1, "amount", "Particle amount", 10, 2, 30, 2},
    {1, "size", "Particle size", 5, 2, 14, 1},
    {1, "spread", "Particle spread", 40, 10, 100, 10},
    {1, "ring", "Click shockwave", 1, 0, 1, 1},
    {1, "lowlag", "Low lag (no effects)", 0, 0, 1, 1},
    {2, "badge", "REC / PLAY badge", 1, 0, 1, 1},
    {2, "pulse", "Badge pulse", 1, 0, 1, 1},
    {2, "cps", "CPS counter", 1, 0, 1, 1},
    {2, "total", "Click counter", 0, 0, 1, 1},
    {2, "inputs", "Macro input count", 0, 0, 1, 1},
    {2, "opacity", "HUD opacity %", 80, 20, 100, 10},
    {3, "theme", "Color theme", 0, 0, 5, 1},
    {3, "rainbow", "Rainbow mode", 0, 0, 1, 1},
    {3, "floatsize", "Floating button size %", 100, 60, 160, 10},
    {3, "anim", "Menu animations", 1, 0, 1, 1},
    {4, "sound", "Click sound", 0, 0, 1, 1},
    {4, "volume", "Click volume %", 50, 10, 100, 10},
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
