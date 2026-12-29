#pragma once
// Pure macro logic with no game dependencies, so it can be unit tested.
#include <cctype>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace flux {

struct Input {
    uint32_t tick = 0;
    int button = 1;       // 1 = jump, 2 = left, 3 = right
    bool player1 = true;
    bool down = false;
    bool placed = false;  // whether x/y hold the player's position
    float x = 0.f, y = 0.f;

    bool driftedFrom(float px, float py, float limit = 5.f) const {
        return placed && (std::abs(px - x) > limit || std::abs(py - y) > limit);
    }
};

// FNV-1a: stable across builds, used to tell same-named levels apart.
inline uint64_t fingerprint(std::string const& data) {
    uint64_t hash = 14695981039346656037ull;
    for (unsigned char c : data) hash = (hash ^ c) * 1099511628211ull;
    return hash;
}

class Macro {
public:
    std::string level; // level it was recorded on
    bool favorite = false;
    std::vector<Input> inputs;
    std::string name;
    long long date = 0; // unix seconds, 0 = unknown (old files)

    void add(Input in) { inputs.push_back(in); }

    // Drop everything from `tick` onwards (death / checkpoint respawn) and
    // release any button the remaining inputs would leave stuck down.
    void rewind(uint32_t tick) {
        while (!inputs.empty() && inputs.back().tick >= tick) inputs.pop_back();
        std::map<std::pair<int, bool>, bool> held;
        for (auto const& in : inputs) held[{in.button, in.player1}] = in.down;
        for (auto const& [key, down] : held) {
            if (down) inputs.push_back({tick, key.first, key.second, false});
        }
    }

    // Index of the first input at or after `tick`.
    size_t seek(uint32_t tick) const {
        size_t i = 0;
        while (i < inputs.size() && inputs[i].tick < tick) ++i;
        return i;
    }

    std::string serialize() const {
        std::ostringstream out;
        out.precision(9);
        out << "FLUX2\nname " << name << "\ndate " << date << '\n';
        if (!level.empty()) out << "level " << level << '\n';
        if (favorite) out << "fav 1\n";
        for (auto const& in : inputs) {
            out << in.tick << ' ' << in.button << ' ' << in.player1 << ' ' << in.down;
            if (in.placed) out << ' ' << in.x << ' ' << in.y;
            out << '\n';
        }
        return out.str();
    }

    static std::optional<Macro> parse(std::string const& data) {
        std::istringstream in(data);
        std::string line;
        if (!std::getline(in, line) || (line != "FLUX1" && line != "FLUX2")) return std::nullopt;
        Macro macro;
        if (line == "FLUX2") {
            if (!std::getline(in, line) || line.rfind("name ", 0) != 0) return std::nullopt;
            macro.name = line.substr(5);
            std::string tag;
            if (!std::getline(in, line)) return std::nullopt;
            std::istringstream row(line);
            if (!(row >> tag >> macro.date) || tag != "date") return std::nullopt;
        }
        // Optional header lines start with a letter; inputs start with a digit.
        while (std::isalpha(in.peek())) {
            std::getline(in, line);
            if (line.rfind("level ", 0) == 0) macro.level = line.substr(6);
            else if (line == "fav 1") macro.favorite = true;
            else return std::nullopt;
        }
        uint32_t last = 0;
        while (std::getline(in, line)) {
            std::istringstream row(line);
            Input i;
            if (!(row >> i.tick >> i.button >> i.player1 >> i.down)) return std::nullopt;
            if (i.tick < last || i.button < 1 || i.button > 3) return std::nullopt;
            last = i.tick;
            float x = 0.f, y = 0.f;
            if (row >> x >> y) { i.placed = true; i.x = x; i.y = y; }
            macro.add(i);
        }
        return macro;
    }
};

}
