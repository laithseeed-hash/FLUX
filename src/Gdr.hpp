#pragma once
// Converts to and from the shared .gdr2 replay format (maxnut/GDReplayFormat).
#include <algorithm>
#include <cmath>
#include <span>
#include <gdr/gdr.hpp>
#include "Macro.hpp"

namespace flux {

struct GdrReplay : gdr::Replay<GdrReplay, gdr::Input<>> {
    GdrReplay() : Replay("FLUX", 1) {}
};

inline std::optional<Macro> fromGdr(std::span<uint8_t> data, std::string& error) {
    auto result = GdrReplay::importData(data);
    if (result.isErr()) {
        error = "not a readable .gdr2 replay";
        return std::nullopt;
    }
    GdrReplay replay = result.unwrap();
    // Converting tick rates would silently change timing, so refuse instead.
    if (std::abs(replay.framerate - 240.0) > .01) {
        error = "recorded at " + std::to_string(std::lround(replay.framerate)) + " TPS, FLUX needs 240";
        return std::nullopt;
    }
    Macro macro;
    macro.level = replay.levelInfo.name;
    std::replace(macro.level.begin(), macro.level.end(), '\n', ' ');
    std::stable_sort(replay.inputs.begin(), replay.inputs.end(),
        [](auto const& a, auto const& b) { return a.frame < b.frame; });
    for (auto const& in : replay.inputs) {
        if (in.button < 1 || in.button > 3) {
            error = "uses a button FLUX does not know";
            return std::nullopt;
        }
        macro.add({static_cast<uint32_t>(in.frame), in.button, !in.player2, in.down});
    }
    if (macro.inputs.empty()) {
        error = "has no inputs";
        return std::nullopt;
    }
    return macro;
}

inline std::optional<std::vector<uint8_t>> toGdr(Macro const& macro) {
    GdrReplay replay;
    replay.levelInfo.name = macro.level;
    // The format only stores which button was pressed for platformer replays.
    replay.platformer = std::any_of(macro.inputs.begin(), macro.inputs.end(),
        [](Input const& in) { return in.button != 1; });
    replay.duration = macro.inputs.empty() ? 0.f : macro.inputs.back().tick / 240.f;
    for (auto const& in : macro.inputs) {
        replay.inputs.emplace_back(in.tick, static_cast<uint8_t>(in.button), !in.player1, in.down);
    }
    auto result = replay.exportData();
    if (result.isErr()) return std::nullopt;
    return result.unwrap();
}

}
