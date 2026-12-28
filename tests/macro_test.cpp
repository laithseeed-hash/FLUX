#include <cassert>
#include <cstdio>
#include "../src/Macro.hpp"
using flux::Macro;

int main() {
    Macro m;
    m.add({5, 1, true, true});
    m.add({9, 1, true, false});
    m.add({20, 1, true, true});
    m.add({30, 1, true, false});
    auto copy = Macro::parse(m.serialize());
    assert(copy && copy->serialize() == m.serialize());
    assert(m.seek(0) == 0 && m.seek(9) == 1 && m.seek(99) == 4);
    m.rewind(25);               // died mid-hold: must add a release
    assert(m.inputs.size() == 4 && m.inputs.back().tick == 25 && !m.inputs.back().down);
    m.rewind(0);
    assert(m.inputs.empty());
    assert(!Macro::parse("garbage"));
    assert(!Macro::parse("FLUX1\n9 1 1 1\n3 1 1 0\n"));
    assert(!Macro::parse("FLUX1\n1 7 1 1\n"));
    std::puts("all tests passed");
}
