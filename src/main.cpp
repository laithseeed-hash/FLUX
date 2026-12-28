#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/file.hpp>

#include <filesystem>

#include "Macro.hpp"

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
            if (bot.mode == Mode::Playing && !bot.injecting) return;
            if (bot.mode == Mode::Recording) {
                uint32_t tick = bot.inStep ? bot.stepTick : m_gameState.m_currentProgress;
                bot.macro.add({tick, button, isPlayer1, down});
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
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
        return PlayLayer::init(level, dontCreateObjects);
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
        if (bot.mode == Mode::Recording) save(this);
        bot.mode = Mode::Idle;
        PlayLayer::levelComplete();
    }

    void onQuit() {
        bot = {};
        PlayLayer::onQuit();
    }
};

class FluxPopup : public Popup {
protected:
    PauseLayer* m_pause = nullptr;

    bool init(PauseLayer* pause) {
        if (!Popup::init(280.f, 150.f)) return false;
        m_pause = pause;
        this->setTitle("FLUX");
        this->addButton("Record", 55.f, menu_selector(FluxPopup::onRecord));
        this->addButton("Play", 140.f, menu_selector(FluxPopup::onPlay));
        this->addButton("Stop", 225.f, menu_selector(FluxPopup::onStop));
        return true;
    }

    void addButton(char const* text, float x, SEL_MenuHandler callback) {
        auto button = CCMenuItemSpriteExtra::create(ButtonSprite::create(text), this, callback);
        button->setPosition({x, 60.f});
        m_buttonMenu->addChild(button);
    }

    // Close the menu, unpause and restart the level so ticks start from zero.
    void begin(Mode mode) {
        auto pl = PlayLayer::get();
        auto pause = m_pause;
        this->onClose(nullptr);
        pause->onResume(nullptr);
        bot.mode = mode;
        bot.next = 0;
        pl->resetLevelFromStart();
    }

    void onRecord(CCObject*) {
        if (!PlayLayer::get()) return;
        bot.macro = {};
        this->begin(Mode::Recording);
    }

    void onPlay(CCObject*) {
        auto pl = PlayLayer::get();
        if (!pl) return;
        if (!load(pl)) return notify("FLUX: no saved macro for this level");
        this->begin(Mode::Playing);
    }

    void onStop(CCObject*) {
        auto pl = PlayLayer::get();
        if (pl && bot.mode == Mode::Recording) save(pl);
        bot.mode = Mode::Idle;
        this->onClose(nullptr);
    }

public:
    static FluxPopup* create(PauseLayer* pause) {
        auto ret = new FluxPopup();
        if (ret->init(pause)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(FluxPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        if (!PlayLayer::get()) return;

        auto button = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("FLUX"), this, menu_selector(FluxPauseLayer::onFlux)
        );
        auto menu = CCMenu::create();
        menu->setID("flux-menu"_spr);
        menu->setPosition({45.f, 30.f});
        menu->addChild(button);
        this->addChild(menu, 10);
    }

    void onFlux(CCObject*) {
        FluxPopup::create(this)->show();
    }
};
