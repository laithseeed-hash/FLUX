#pragma once
// Pure macro logic with no game dependencies, so it can be unit tested.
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
};

class Macro {
public:
    std::vector<Input> inputs;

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
        out << "FLUX1\n";
        for (auto const& in : inputs) {
            out << in.tick << ' ' << in.button << ' ' << in.player1 << ' ' << in.down << '\n';
        }
        return out.str();
    }

    static std::optional<Macro> parse(std::string const& data) {
        std::istringstream in(data);
        std::string line;
        if (!std::getline(in, line) || line != "FLUX1") return std::nullopt;
        Macro macro;
        uint32_t last = 0;
        while (std::getline(in, line)) {
            std::istringstream row(line);
            Input i;
            if (!(row >> i.tick >> i.button >> i.player1 >> i.down)) return std::nullopt;
            if (i.tick < last || i.button < 1 || i.button > 3) return std::nullopt;
            last = i.tick;
            macro.add(i);
        }
        return macro;
    }
};

}
