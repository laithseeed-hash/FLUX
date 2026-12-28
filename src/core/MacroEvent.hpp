
#pragma once

#include <cstdint>

namespace flux {

enum class InputType : uint8_t {
    Player1,
    Player2
};

struct MacroEvent {
    uint64_t timestamp = 0;
    InputType player = InputType::Player1;
    bool pressed = false;
};

}
