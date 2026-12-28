
#pragma once

#include "MacroEvent.hpp"

#include <vector>
#include <string>
#include <utility>

namespace flux {

struct SavedMacro {
    std::string name;
    std::vector<MacroEvent> events;
};

class MacroManager {
public:
    void save(std::string name, const std::vector<MacroEvent>& events) {
        m_macros.push_back({std::move(name), events});
    }

    void erase(size_t index) {
        if (index < m_macros.size())
            m_macros.erase(m_macros.begin() + index);
    }

    const std::vector<SavedMacro>& getMacros() const {
        return m_macros;
    }

    void clear() {
        m_macros.clear();
    }

private:
    std::vector<SavedMacro> m_macros;
};

}
