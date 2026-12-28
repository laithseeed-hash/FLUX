
#pragma once

#include "MacroEvent.hpp"

#include <vector>
#include <cstdint>

namespace flux {

class MacroRecorder {
public:
    void start() {
        m_events.clear();
        m_recording = true;
    }

    void stop() {
        m_recording = false;
    }

    void record(InputType player, bool pressed, uint64_t timestamp) {
        if (!m_recording)
            return;

        m_events.push_back({
            timestamp,
            player,
            pressed
        });
    }

    bool isRecording() const {
        return m_recording;
    }

    const std::vector<MacroEvent>& getEvents() const {
        return m_events;
    }

    void clear() {
        m_events.clear();
        m_recording = false;
    }

private:
    bool m_recording = false;
    std::vector<MacroEvent> m_events;
};

}
