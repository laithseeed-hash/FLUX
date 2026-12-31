// g++ -std=c++23 -I<GDReplayFormat>/include tests/gdr_test.cpp
#include <cassert>
#include <cstdio>
#include "../src/Gdr.hpp"

int main() {
    flux::Macro m;
    m.level = "Test";
    m.add({5, 1, true, true});
    m.add({7, 1, false, true});   // second player, interleaved
    m.add({9, 1, true, false});
    m.add({12, 3, false, false});
    m.add({70000, 2, true, true});
    auto bytes = flux::toGdr(m);
    assert(bytes);
    std::string error;
    auto back = flux::fromGdr(*bytes, error);
    assert(back && back->level == "Test" && back->inputs.size() == 5);
    for (size_t i = 0; i < 5; ++i) {
        auto const& a = m.inputs[i];
        auto const& b = back->inputs[i];
        assert(a.tick == b.tick && a.button == b.button && a.player1 == b.player1 && a.down == b.down);
    }
    flux::Macro classic; // jump only
    classic.add({1, 1, true, true});
    classic.add({3, 1, true, false});
    auto plain = *flux::toGdr(classic);
    auto other = flux::fromGdr(plain, error);
    assert(other && other->inputs.size() == 2 && other->inputs[1].tick == 3);
    std::vector<uint8_t> junk{'n', 'o', 'p', 'e'};
    assert(!flux::fromGdr(junk, error));
    std::puts("gdr tests passed");
}
