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
    Macro h; // hold across a checkpoint
    h.add({10, 1, true, true});
    h.add({50, 1, true, false});
    assert(h.heldAt(30).size() == 1 && h.heldAt(30)[0].tick == 30 && h.heldAt(30)[0].down);
    assert(h.heldAt(10).empty() && h.heldAt(60).empty());
    assert(Macro::clock(0) == "0:00" && Macro::clock(240 * 65) == "1:05");
    Macro d;
    d.add({480, 1, true, true});
    Macro d2 = d;
    assert(d.duration() == 480 && !d.twoPlayer() && d.sameInputs(d2));
    d2.add({500, 1, false, true});
    assert(d2.twoPlayer() && !d.sameInputs(d2));
    Macro fast;
    for (uint32_t t : {0u, 100u, 200u, 239u, 240u, 900u}) fast.add({t, 1, true, true});
    assert(fast.peakCps() == 4 && Macro{}.peakCps() == 0);
    Macro first, second;
    first.add({10, 1, true, true});
    first.add({20, 1, true, false});
    first.path = {{5, 1.f, 2.f, 3.f, 4.f}, {50, 1.f, 2.f, 3.f, 4.f}};
    second.add({30, 1, true, true});
    second.add({60, 1, true, false});
    second.path = {{45, 9.f, 9.f, 9.f, 9.f}};
    first.splice(second, 40);
    assert(first.inputs.size() == 4 && first.inputs[2].tick == 40 && first.inputs[2].down);
    assert(first.path.size() == 2 && first.path[1].x1 == 9.f);
    auto spliced = Macro::parse(first.serialize());
    assert(spliced && spliced->inputs.size() == 4 && spliced->path.size() == 2);
    assert(!Macro::parse("garbage"));
    auto old = Macro::parse("FLUX1\n3 1 1 1\n");
    assert(old && old->name.empty() && !old->inputs[0].placed);
    Macro named;
    named.name = "My best run";
    named.date = 1798500000;
    named.level = "My Level";
    named.favorite = true;
    named.folder = "Hard demons";
    named.seed = 18446744073709551000ull;
    assert(flux::fingerprint("abc") != flux::fingerprint("abd"));
    named.add({4, 1, true, true, true, 1234.5f, 105.25f});
    auto back = Macro::parse(named.serialize());
    assert(back && back->name == named.name && back->date == named.date);
    assert(back->folder == "Hard demons" && back->level == "My Level" && back->favorite && back->seed == named.seed);
    assert(!back->inputs[0].driftedFrom(1236.f, 105.f));
    assert(back->inputs[0].driftedFrom(1260.f, 105.f));
    assert(!Macro::parse("FLUX1\n9 1 1 1\n3 1 1 0\n"));
    assert(!Macro::parse("FLUX1\n1 7 1 1\n"));
    Macro e;
    e.add({10, 1, true, true, true});
    e.add({20, 1, true, false, true});
    e.add({30, 1, true, true, true});
    e.add({40, 1, true, false, true});
    assert(e.presses().size() == 2 && e.presses()[1].up == 3);
    assert(e.shift(0, 0, 10) == -1 && e.inputs[1].tick == 20); // would touch the next press
    assert(e.shift(2, -15, 0) == -1);
    assert(e.shift(2, -5, 0) == 2 && e.inputs[2].tick == 25 && e.inputs[0].placed && !e.inputs[2].placed);
    e.erase(0);
    assert(e.inputs.size() == 2 && e.inputs[0].tick == 25);
    assert(Macro::parse(e.serialize()));
    assert(e.insert(30, 50, 1, true) == -1);          // inside the existing press
    assert(e.insert(5, 12, 1, true) == 0 && e.presses().size() == 2);
    assert(e.insert(100, 112, 1, false) == 4);
    assert(Macro::parse(e.serialize()));
    std::puts("all tests passed");
}
