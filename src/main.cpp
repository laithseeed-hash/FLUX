#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/modify/CCScheduler.hpp>

#include <filesystem>

#include "Macro.hpp"
#include "Settings.hpp"
#include "Effects.hpp"

using namespace geode::prelude;

namespace {

enum class Mode { Idle, Recording, Playing };

struct Bot {
    Mode mode = Mode::Idle;
    flux::Macro macro;
    size_t next = 0;
    uint32_t stepTick = 0;
    bool inStep = false;
    bool injecting = false;
    bool resetting = false;
} bot;

void notify(std::string const& text) {
    Notification::create(text)->show();
}

std::filesystem::path macroPath(GJGameLevel* level) {
    std::string key = std::to_string(level->m_levelID.value());
    if (level->m_levelID.value() <= 0) {
        key = "local-";
        for (char c : std::string(level->m_levelName)) {
            key += std::isalnum(static_cast<unsigned char>(c)) ? c : '_';
        }
    }
    int slot = flux::get("slot");
    if (slot > 1) key += "-s" + std::to_string(slot);
    return Mod::get()->getSaveDir() / (key + ".flux");
}

void save(PlayLayer* pl) {
    if (bot.macro.inputs.empty()) return notify("FLUX: nothing to save");
    auto res = file::writeStringSafe(macroPath(pl->m_level), bot.macro.serialize());
    notify(res.isOk() ? "FLUX: macro saved" : "FLUX: save FAILED");
}

bool load(PlayLayer* pl) {
    auto res = file::readString(macroPath(pl->m_level));
    if (res.isErr()) return false;
    auto macro = flux::Macro::parse(res.unwrap());
    if (!macro || macro->inputs.empty()) return false;
    bot.macro = std::move(*macro);
    return true;
}

}

class $modify(GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        bool ours = PlayLayer::get() && static_cast<GJBaseGameLayer*>(PlayLayer::get()) == this;
        if (ours && !bot.resetting) {
            // Ignore real taps during playback so they can't desync it.
            if (bot.mode == Mode::Playing && !bot.injecting && flux::get("block")) return;
            if (bot.mode == Mode::Recording) {
                uint32_t tick = bot.inStep ? bot.stepTick : m_gameState.m_currentProgress;
                bot.macro.add({tick, button, isPlayer1, down});
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (ours && down && !bot.resetting) flux::onClick(this, isPlayer1);
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        bool ours = PlayLayer::get() && static_cast<GJBaseGameLayer*>(PlayLayer::get()) == this;
        if (!ours) return GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

        bot.stepTick = m_gameState.m_currentProgress;
        bot.inStep = true;
        if (bot.mode == Mode::Playing) {
            auto const& inputs = bot.macro.inputs;
            bot.injecting = true;
            while (bot.next < inputs.size() && inputs[bot.next].tick <= bot.stepTick) {
                auto const in = inputs[bot.next++];
                this->handleButton(in.down, in.button, in.player1);
            }
            bot.injecting = false;
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        bot.inStep = false;
    }
};

class $modify(PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        bot = {};
        flux::clicks().clear();
        flux::totalClicks = 0;
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        this->addChild(flux::Hud::create([] {
            return bot.mode == Mode::Recording ? 1 : bot.mode == Mode::Playing ? 2 : 0;
        }, [] { return static_cast<int>(bot.macro.inputs.size()); }), 1000);
        return true;
    }

    void resetLevel() {
        bot.resetting = true;
        PlayLayer::resetLevel();
        bot.resetting = false;

        // Checkpoints restore the tick counter, so this covers practice mode too.
        uint32_t tick = m_gameState.m_currentProgress;
        if (bot.mode == Mode::Recording) bot.macro.rewind(tick);
        if (bot.mode == Mode::Playing) bot.next = bot.macro.seek(tick);
    }

    void levelComplete() {
        if (bot.mode == Mode::Recording && flux::get("autosave")) save(this);
        bot.mode = Mode::Idle;
        PlayLayer::levelComplete();
    }

    void onQuit() {
        bot = {};
        PlayLayer::onQuit();
    }
};

#include "Menu.inl"

class $modify(CCScheduler) {
    void update(float dt) {
        auto pl = PlayLayer::get();
        if (pl && !pl->m_isPaused) dt *= flux::get("speed") / 100.f;
        CCScheduler::update(dt);
    }
};
