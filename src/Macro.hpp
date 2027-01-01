#pragma once
// Pure macro logic with no game dependencies, so it can be unit tested.
#include <algorithm>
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

// Both players' positions at the start of one tick.
struct Point { uint32_t tick; float x1, y1, x2, y2; };

class Macro {
public:
    std::vector<Point> path; // empty unless recorded with frame fixes
    std::string level; // level it was recorded on
    std::string folder; // library folder, empty = none
    bool favorite = false;
    uint64_t seed = 0; // random seed locked while recording, 0 = none
    std::vector<Input> inputs;
    std::string name;
    long long date = 0; // unix seconds, 0 = unknown (old files)

    void add(Input in) { inputs.push_back(in); }

    uint32_t duration() const { return inputs.empty() ? 0 : inputs.back().tick; }

    bool twoPlayer() const {
        return std::any_of(inputs.begin(), inputs.end(), [](Input const& in) { return !in.player1; });
    }

    bool sameInputs(Macro const& other) const {
        return std::equal(inputs.begin(), inputs.end(), other.inputs.begin(), other.inputs.end(),
            [](Input const& a, Input const& b) {
                return a.tick == b.tick && a.button == b.button && a.player1 == b.player1 && a.down == b.down;
            });
    }

    // Keeps this macro before `tick` and continues with `other` from there.
    void splice(Macro const& other, uint32_t tick) {
        rewind(tick);
        for (auto const& in : other.heldAt(tick)) add(in);
        for (auto const& in : other.inputs) if (in.tick >= tick) add(in);
        for (auto const& p : other.path) if (p.tick >= tick) path.push_back(p);
    }

    // Most presses inside any one second.
    int peakCps() const {
        std::vector<uint32_t> presses;
        size_t first = 0, best = 0;
        for (auto const& in : inputs) {
            if (!in.down) continue;
            presses.push_back(in.tick);
            while (in.tick - presses[first] >= 240) ++first;
            best = std::max(best, presses.size() - first);
        }
        return static_cast<int>(best);
    }

    // Ticks as m:ss, at 240 ticks per second.
    static std::string clock(uint32_t ticks) {
        uint32_t s = ticks / 240;
        return std::to_string(s / 60) + (s % 60 < 10 ? ":0" : ":") + std::to_string(s % 60);
    }

    struct Press { size_t down; int up; }; // indices into inputs; up < 0 = never released

    std::vector<Press> presses() const {
        std::vector<Press> out;
        std::map<std::pair<int, bool>, size_t> open;
        for (size_t i = 0; i < inputs.size(); ++i) {
            std::pair<int, bool> key{inputs[i].button, inputs[i].player1};
            if (inputs[i].down) {
                open[key] = out.size();
                out.push_back({i, -1});
            } else if (auto it = open.find(key); it != open.end()) {
                out[it->second].up = static_cast<int>(i);
                open.erase(it);
            }
        }
        return out;
    }

    // Moves a press's start and end by some ticks. Returns the new index of its
    // press input, or -1 (and changes nothing) if it would overlap the same key.
    int shift(size_t down, int dStart, int dEnd) {
        int up = -1;
        for (auto const& p : presses()) if (p.down == down) up = p.up;
        auto const first = inputs[down];
        long long start = static_cast<long long>(first.tick) + dStart;
        long long end = up >= 0 ? static_cast<long long>(inputs[up].tick) + dEnd : start;
        if (start < 0 || (up >= 0 && end <= start)) return -1;
        for (size_t i = 0; i < inputs.size(); ++i) {
            auto const& o = inputs[i];
            if (i == down || static_cast<int>(i) == up) continue;
            if (o.button != first.button || o.player1 != first.player1) continue;
            if (i < down ? start <= o.tick : end >= o.tick) return -1;
        }
        forgetPositions(static_cast<uint32_t>(std::min<long long>(first.tick, start)));
        inputs[down].tick = static_cast<uint32_t>(start);
        if (up >= 0) inputs[up].tick = static_cast<uint32_t>(end);
        std::stable_sort(inputs.begin(), inputs.end(), [](Input const& a, Input const& b) { return a.tick < b.tick; });
        for (size_t i = 0; i < inputs.size(); ++i) {
            auto const& o = inputs[i];
            if (o.tick == start && o.down && o.button == first.button && o.player1 == first.player1) return static_cast<int>(i);
        }
        return -1;
    }

    // Adds a press. Returns its index, or -1 if that key is already held then.
    int insert(uint32_t start, uint32_t end, int button, bool player1) {
        if (end <= start) return -1;
        for (auto const& p : presses()) {
            auto const& o = inputs[p.down];
            if (o.button != button || o.player1 != player1) continue;
            bool endsBefore = p.up >= 0 && inputs[p.up].tick < start;
            if (!endsBefore && o.tick <= end) return -1;
        }
        forgetPositions(start);
        auto later = [](uint32_t tick, Input const& in) { return tick < in.tick; };
        auto at = std::upper_bound(inputs.begin(), inputs.end(), start, later) - inputs.begin();
        inputs.insert(inputs.begin() + at, {start, button, player1, true});
        auto up = std::upper_bound(inputs.begin() + at + 1, inputs.end(), end, later);
        inputs.insert(up, {end, button, player1, false});
        return static_cast<int>(at);
    }

    void erase(size_t down) {
        int up = -1;
        for (auto const& p : presses()) if (p.down == down) up = p.up;
        forgetPositions(inputs[down].tick);
        if (up >= 0) inputs.erase(inputs.begin() + up);
        inputs.erase(inputs.begin() + down);
    }

    // After an edit the recorded path is stale, so drift checks skip it.
    void forgetPositions(uint32_t from) {
        while (!path.empty() && path.back().tick >= from) path.pop_back();
        for (auto& in : inputs) if (in.tick >= from) in.placed = false;
    }

    // Drop everything from `tick` onwards (death / checkpoint respawn) and
    // release any button the remaining inputs would leave stuck down.
    void rewind(uint32_t tick) {
        while (!path.empty() && path.back().tick >= tick) path.pop_back();
        while (!inputs.empty() && inputs.back().tick >= tick) inputs.pop_back();
        std::map<std::pair<int, bool>, bool> held;
        for (auto const& in : inputs) held[{in.button, in.player1}] = in.down;
        for (auto const& [key, down] : held) {
            if (down) inputs.push_back({tick, key.first, key.second, false});
        }
    }

    // Buttons already held going into `tick`, as presses at that tick.
    std::vector<Input> heldAt(uint32_t tick) const {
        std::map<std::pair<int, bool>, bool> held;
        for (auto const& in : inputs) {
            if (in.tick >= tick) break;
            held[{in.button, in.player1}] = in.down;
        }
        std::vector<Input> out;
        for (auto const& [key, down] : held) {
            if (down) out.push_back({tick, key.first, key.second, true});
        }
        return out;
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
        if (!folder.empty()) out << "folder " << folder << '\n';
        if (seed) out << "seed " << seed << '\n';
        for (auto const& in : inputs) {
            out << in.tick << ' ' << in.button << ' ' << in.player1 << ' ' << in.down;
            if (in.placed) out << ' ' << in.x << ' ' << in.y;
            out << '\n';
        }
        for (auto const& p : path) {
            out << "p " << p.tick << ' ' << p.x1 << ' ' << p.y1 << ' ' << p.x2 << ' ' << p.y2 << '\n';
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
            else if (line.rfind("folder ", 0) == 0) macro.folder = line.substr(7);
            else if (line.rfind("seed ", 0) == 0) {
                std::istringstream row(line.substr(5));
                if (!(row >> macro.seed)) return std::nullopt;
            }
            else return std::nullopt;
        }
        uint32_t last = 0;
        while (std::getline(in, line)) {
            std::istringstream row(line);
            if (line.rfind("p ", 0) == 0) {
                Point p{};
                row.ignore(2);
                if (!(row >> p.tick >> p.x1 >> p.y1 >> p.x2 >> p.y2)) return std::nullopt;
                if (!macro.path.empty() && p.tick <= macro.path.back().tick) return std::nullopt;
                macro.path.push_back(p);
                continue;
            }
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
