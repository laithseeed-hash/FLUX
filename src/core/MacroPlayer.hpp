
#pragma once

#include "MacroEvent.hpp"

#include <vector>
#include <cstdint>
#include <cstddef>

namespace flux {

class MacroPlayer {
public:
    void load(const std::vector<MacroEvent>& events) {
        m_events = events;
        m_position = 0;
        m_playing = false;
    }

    void start() {
        m_position = 0;
        m_playing = !m_events.empty();
    }

    void pause() {
        m_playing = false;
    }

    void stop() {
        m_playing = false;
        m_position = 0;
    }

    bool isPlaying() const {
        return m_playing;
    }

    bool hasNext() const {
        return m_position < m_events.size();
    }

    const MacroEvent* next() {
        if (!m_playing || !hasNext())
            return nullptr;

        return &m_events[m_position++];
    }

    size_t getPosition() const {
        return m_position;
    }

private:
    std::vector<MacroEvent> m_events;
    size_t m_position = 0;
    bool m_playing = false;
};

}
