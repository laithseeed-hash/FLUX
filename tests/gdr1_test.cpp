// g++ -std=c++23 -I<folder containing nlohmann/json.hpp> tests/gdr1_test.cpp
#include <cassert>
#include <cstdio>
#include "../src/Gdr1.hpp"
using json = nlohmann::json;

int main() {
    json doc = {{"framerate", 240.0}, {"level", {{"name", "Old"}, {"id", 1}}},
        {"inputs", {{{"frame", 9}, {"btn", 1}, {"2p", false}, {"down", false}},
                    {{"frame", 4}, {"btn", 1}, {"2p", false}, {"down", true}}}}};
    std::string error;
    auto text = doc.dump();
    for (auto const& bytes : {json::to_msgpack(doc), std::vector<uint8_t>(text.begin(), text.end())}) {
        auto m = flux::fromGdr1(bytes, error);
        assert(m && m->level == "Old" && m->inputs.size() == 2);
        assert(m->inputs[0].tick == 4 && m->inputs[0].down && m->inputs[0].player1);
    }
    doc["framerate"] = 360.0;
    assert(!flux::fromGdr1(json::to_msgpack(doc), error));
    doc["framerate"] = 240.0;
    doc["inputs"][0]["btn"] = "x";
    assert(!flux::fromGdr1(json::to_msgpack(doc), error));
    assert(!flux::fromGdr1({'n', 'o'}, error));
    std::puts("gdr1 tests passed");
}
