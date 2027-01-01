#pragma once
// Reads the older .gdr replay format: msgpack or JSON with the same keys.
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include "Macro.hpp"

namespace flux {

inline std::optional<Macro> fromGdr1(std::vector<uint8_t> const& data, std::string& error) {
    using json = nlohmann::json;
    auto fail = [&](char const* why) -> std::optional<Macro> {
        error = why;
        return std::nullopt;
    };
    json doc = json::from_msgpack(data, true, false);
    if (doc.is_discarded() || !doc.is_object()) doc = json::parse(data, nullptr, false);
    if (doc.is_discarded() || !doc.is_object() || !doc.contains("inputs") || !doc["inputs"].is_array()) {
        return fail("not a readable .gdr replay");
    }
    // Converting tick rates would silently change timing, so refuse instead.
    if (doc.contains("framerate")
        && (!doc["framerate"].is_number() || std::abs(doc["framerate"].get<double>() - 240.0) > .01)) {
        return fail("was not recorded at 240 TPS");
    }
    Macro macro;
    for (auto const& in : doc["inputs"]) {
        if (!in.is_object() || !in.contains("frame") || !in["frame"].is_number_integer()
            || !in.contains("btn") || !in["btn"].is_number_integer()
            || !in.contains("2p") || !in["2p"].is_boolean()
            || !in.contains("down") || !in["down"].is_boolean()) {
            return fail("has a broken input");
        }
        auto frame = in["frame"].get<long long>();
        int button = in["btn"].get<int>();
        if (frame < 0 || frame > 0xffffffffll || button < 1 || button > 3) return fail("has a broken input");
        macro.add({static_cast<uint32_t>(frame), button, !in["2p"].get<bool>(), in["down"].get<bool>()});
    }
    if (macro.inputs.empty()) return fail("has no inputs");
    std::stable_sort(macro.inputs.begin(), macro.inputs.end(),
        [](Input const& a, Input const& b) { return a.tick < b.tick; });
    if (doc.contains("level") && doc["level"].is_object() && doc["level"].contains("name")
        && doc["level"]["name"].is_string()) {
        macro.level = doc["level"]["name"].get<std::string>();
        std::replace(macro.level.begin(), macro.level.end(), '\n', ' ');
    }
    return macro;
}

}
