#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/OverlayManager.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <asp/fs.hpp>
#include <algorithm>
#include <set>
#include <Geode/modify/CCScheduler.hpp>

#include <ctime>
#include <optional>

#include "Macro.hpp"
#include "Gdr.hpp"
#include "Gdr1.hpp"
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
    bool unsaved = false;
    int slot = 1; // locked in when recording starts
    bool warned = false;
    bool tainted = false;
    bool noclipped = false; // this attempt used noclip, so it can never count
    cocos2d::CCPoint at[2]; // player positions when this physics step began
    int steps = 0;          // frame-step requests waiting
    int liveTicks = 0, hitTicks = 0, deaths = 0; // noclip accuracy
    bool touching = false, wasTouching = false;
    bool autoHeld = false;
    bool mirroring = false;
    size_t nextPoint = 0;
    std::vector<flux::Input> repressed; // presses the game re-applies during a reset
} bot;

// Movement values the game's own checkpoints can lose.
struct PlayerState {
    double yVelocity = 0, xVelocity = 0;
    float rotationSpeed = 0, rotation = 0;
    bool onGround = false;
};

PlayerState capture(PlayerObject* p) {
    if (!p) return {};
    return {p->m_yVelocity, p->m_platformerXVelocity, p->m_rotationSpeed, p->getRotation(), p->m_isOnGround};
}

void restore(PlayerObject* p, PlayerState const& s) {
    if (!p) return;
    p->m_yVelocity = s.yVelocity;
    p->m_platformerXVelocity = s.xVelocity;
    p->m_rotationSpeed = s.rotationSpeed;
    p->setRotation(s.rotation);
    p->m_isOnGround = s.onGround;
}

void notify(std::string const& text) {
    Notification::create(text)->show();
}

asp::fs::Path macroPath(GJGameLevel* level, int slot, bool legacy = false) {
    std::string key = std::to_string(level->m_levelID.value());
    if (level->m_levelID.value() <= 0) {
        key = "local-";
        for (char c : std::string(level->m_levelName)) {
            key += std::isalnum(static_cast<unsigned char>(c)) ? c : '_';
        }
        if (!legacy) key += fmt::format("-{:016x}", flux::fingerprint(std::string(level->m_levelString)));
    }
    if (slot > 1) key += "-s" + std::to_string(slot);
    return Mod::get()->getSaveDir() / (key + ".flux");
}

bool pending() {
    return bot.unsaved && !bot.macro.inputs.empty();
}

asp::fs::Path recoveryPath() {
    return Mod::get()->getSaveDir() / std::string("recovery.flux");
}

void writeRecovery(PlayLayer* pl) {
    if (!pending()) return;
    auto copy = bot.macro;
    copy.name = "Recovery";
    copy.level = std::string(pl->m_level->m_levelName);
    copy.date = static_cast<long long>(std::time(nullptr));
    if (file::writeStringSafe(recoveryPath(), copy.serialize()).isErr()) {
        log::warn("Could not write the recovery file");
    }
}

// Falls back to the name-only file older versions wrote for your own levels.
std::optional<std::string> readText(PlayLayer* pl, int slot) {
    auto res = file::readString(macroPath(pl->m_level, slot));
    if (res.isOk()) return res.unwrap();
    if (pl->m_level->m_levelID.value() <= 0) {
        auto old = file::readString(macroPath(pl->m_level, slot, true));
        if (old.isOk()) return old.unwrap();
    }
    return std::nullopt;
}

bool occupied(PlayLayer* pl, int slot) {
    return readText(pl, slot).has_value();
}

std::optional<flux::Macro> readSlot(PlayLayer* pl, int slot) {
    auto text = readText(pl, slot);
    if (!text) return std::nullopt;
    return flux::Macro::parse(*text);
}

void writeSlot(PlayLayer* pl, int slot) {
    // A new recording keeps the name already given to this slot.
    auto old = readSlot(pl, slot);
    if (bot.macro.name.empty() && old) bot.macro.name = old->name;
    bot.macro.favorite = old && old->favorite;
    if (bot.macro.folder.empty() && old) bot.macro.folder = old->folder;
    bot.macro.level = std::string(pl->m_level->m_levelName);
    bot.macro.date = static_cast<long long>(std::time(nullptr));
    auto res = file::writeStringSafe(macroPath(pl->m_level, slot), bot.macro.serialize());
    if (res.isErr()) return notify("FLUX: save FAILED");
    if (bot.unsaved) (void)asp::fs::removeFile(recoveryPath()); // the recording is safe now
    bot.unsaved = false;
    notify("FLUX: saved to slot " + std::to_string(slot));
}

// Menu saves ask before replacing. Automatic saves use an empty slot instead.
void save(PlayLayer* pl, bool canAsk) {
    if (bot.macro.inputs.empty()) return notify("FLUX: nothing to save");
    int slot = bot.mode == Mode::Recording ? bot.slot : flux::get("slot");
    if (!occupied(pl, slot)) return writeSlot(pl, slot);
    if (canAsk) {
        createQuickPopup("FLUX", "Replace the macro in slot " + std::to_string(slot) + "?",
            "Keep", "Replace", [slot](FLAlertLayer*, bool yes) {
                if (auto current = PlayLayer::get(); current && yes) writeSlot(current, slot);
            });
        return;
    }
    for (int n = 1; n <= 10; ++n) {
        if (!occupied(pl, n)) return writeSlot(pl, n);
    }
    notify("FLUX: all slots are full, not saved");
}

enum class Load { Ok, Empty, Damaged };

Load load(PlayLayer* pl) {
    auto text = readText(pl, flux::get("slot"));
    if (!text) return Load::Empty;
    auto macro = flux::Macro::parse(*text);
    if (!macro || macro->inputs.empty()) return Load::Damaged;
    bot.macro = std::move(*macro);
    bot.unsaved = false;
    return Load::Ok;
}

}

class $modify(GJBaseGameLayer) {
    // Frame step: hold the level still until a step is asked for.
    void update(float dt) {
        auto pl = PlayLayer::get();
        bool frozen = pl && static_cast<GJBaseGameLayer*>(pl) == this && flux::get("framestep")
            && !pl->m_hasCompletedLevel && m_player1 && !m_player1->m_isDead;
        if (!frozen) return GJBaseGameLayer::update(dt);
        bot.noclipped = true; // stepped runs never count
        if (bot.steps <= 0) return;
        --bot.steps;
        // One tick is 1/240 s; rounding can need a second call to get there.
        auto before = m_gameState.m_currentProgress;
        for (int i = 0; i < 3 && m_gameState.m_currentProgress == before; ++i) {
            GJBaseGameLayer::update(1.f / 240.f);
        }
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        bool ours = PlayLayer::get() && static_cast<GJBaseGameLayer*>(PlayLayer::get()) == this;
        if (ours && !bot.resetting) {
            // Ignore real taps during playback so they can't desync it.
            if (bot.mode == Mode::Playing && !bot.injecting && flux::get("block")) return;
            if (bot.mode == Mode::Recording) {
                uint32_t tick = bot.inStep ? bot.stepTick : m_gameState.m_currentProgress;
                auto player = isPlayer1 ? m_player1 : m_player2;
                flux::Input input{tick, button, isPlayer1, down};
                if (player) {
                    auto at = bot.inStep ? bot.at[isPlayer1 ? 0 : 1] : player->getPosition();
                    input.placed = true;
                    input.x = at.x;
                    input.y = at.y;
                }
                bot.macro.add(input);
                bot.unsaved = true;
            }
        }
        if (ours && bot.resetting && bot.mode == Mode::Recording) {
            std::erase_if(bot.repressed, [&](auto const& in) { return in.button == button && in.player1 == isPlayer1; });
            if (down) bot.repressed.push_back({0, button, isPlayer1, true});
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (ours && down && !bot.resetting) flux::onClick(this, isPlayer1);
        if (ours && !bot.mirroring && !bot.resetting && bot.mode != Mode::Playing
            && m_level && m_level->m_twoPlayerMode && flux::get("mirror")) {
            bot.mirroring = true;
            this->handleButton(down, button, !isPlayer1);
            bot.mirroring = false;
        }
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        bool ours = PlayLayer::get() && static_cast<GJBaseGameLayer*>(PlayLayer::get()) == this;
        if (!ours) return GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

        bot.stepTick = m_gameState.m_currentProgress;
        if (bot.mode == Mode::Playing || flux::get("speed") != 100) bot.tainted = true;
        if (flux::get("noclip")) bot.noclipped = true;
        bot.inStep = true;
        if (m_player1) bot.at[0] = m_player1->getPosition();
        if (m_player2) bot.at[1] = m_player2->getPosition();

        if (flux::get("framefix") && m_player1 && m_player2) {
            auto& path = bot.macro.path;
            if (bot.mode == Mode::Recording && (path.empty() || path.back().tick < bot.stepTick)) {
                path.push_back({bot.stepTick, bot.at[0].x, bot.at[0].y, bot.at[1].x, bot.at[1].y});
            }
            if (bot.mode == Mode::Playing && !flux::get("offset")) {
                while (bot.nextPoint < path.size() && path[bot.nextPoint].tick < bot.stepTick) ++bot.nextPoint;
                if (bot.nextPoint < path.size() && path[bot.nextPoint].tick == bot.stepTick) {
                    auto const& p = path[bot.nextPoint];
                    m_player1->setPosition(cocos2d::CCPoint{p.x1, p.y1});
                    m_player2->setPosition(cocos2d::CCPoint{p.x2, p.y2});
                }
            }
        }

        // Count the previous tick for noclip accuracy.
        if (flux::get("noclip")) {
            ++bot.liveTicks;
            bot.hitTicks += bot.touching;
            bot.deaths += bot.touching && !bot.wasTouching;
        }
        bot.wasTouching = bot.touching;
        bot.touching = false;

        bool autoOn = flux::get("autoclick") && bot.mode != Mode::Playing;
        if (autoOn) bot.noclipped = true; // testing aid, never counts
        uint32_t gap = static_cast<uint32_t>(flux::get("autoevery"));
        bool hold = autoOn && bot.stepTick % gap < gap / 2;
        if (hold != bot.autoHeld) {
            bot.autoHeld = hold;
            this->handleButton(hold, 1, true);
        }
        if (bot.mode == Mode::Playing) {
            auto const& inputs = bot.macro.inputs;
            bot.injecting = true;
            long long offset = flux::get("offset");
            while (bot.next < inputs.size() && inputs[bot.next].tick + offset <= bot.stepTick) {
                auto const in = inputs[bot.next++];
                auto pos = bot.at[in.player1 ? 0 : 1];
                if (!bot.warned && in.tick == bot.stepTick && in.driftedFrom(pos.x, pos.y)) {
                    bot.warned = true;
                    notify("FLUX: playback drifted at input " + std::to_string(bot.next));
                }
                auto player = in.player1 ? m_player1 : m_player2;
                if (flux::get("inputfix") && !offset && in.placed && in.tick == bot.stepTick && player) {
                    player->setPosition(cocos2d::CCPoint{in.x, in.y});
                }
                this->handleButton(in.down, in.button, in.player1);
            }
            bot.injecting = false;
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        bot.inStep = false;
    }
};

class $modify(PlayLayer) {
    struct Fields {
        bool drewHitboxes = false;
        bool restarting = false;
        CCDrawNode* trail = nullptr;
        int trailSize = 0;
        std::map<CheckpointObject*, std::array<PlayerState, 2>> states;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        bot = {};
        flux::clicks().clear();
        flux::totalClicks = 0;
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        this->addChild(flux::Hud::create([] {
            return bot.mode == Mode::Recording ? 1 : bot.mode == Mode::Playing ? 2 : 0;
        }, [] { return static_cast<int>(bot.macro.inputs.size()); }, [] {
            auto pl = PlayLayer::get();
            uint32_t at = pl ? pl->m_gameState.m_currentProgress : 0;
            return std::pair<uint32_t, uint32_t>{at, bot.macro.duration()};
        }, [] {
            std::string text;
            auto pl = PlayLayer::get();
            if (pl && flux::get("frame")) {
                text += "Tick " + std::to_string(pl->m_gameState.m_currentProgress) + "\n";
            }
            if (flux::get("noclip") && flux::get("accuracy") && bot.liveTicks > 0) {
                double clean = 100.0 * (bot.liveTicks - bot.hitTicks) / bot.liveTicks;
                text += fmt::format("Accuracy {:.1f}%  Deaths {}\n", clean, bot.deaths);
            }
            return text;
        }), 1000);
        return true;
    }

    void resetLevel() {
        m_fields->restarting = false;
        if (m_fields->trail) {
            m_fields->trail->clear();
            m_fields->trailSize = 0;
        }
        bot.repressed.clear();
        bot.nextPoint = 0;
        bot.autoHeld = false;
        bot.touching = bot.wasTouching = false;
        bot.resetting = true;
        PlayLayer::resetLevel();
        bot.resetting = false;
        bot.warned = false;

        // Checkpoints restore the tick counter, so this covers practice mode too.
        uint32_t tick = m_gameState.m_currentProgress;
        if (tick == 0 && bot.mode != Mode::Idle && flux::get("seedlock")) {
            if (!bot.macro.seed && bot.mode == Mode::Recording) {
                bot.macro.seed = static_cast<uint64_t>(std::time(nullptr));
            }
            if (bot.macro.seed) GameToolbox::fast_srand(bot.macro.seed);
        }
        if (tick == 0) bot.liveTicks = bot.hitTicks = bot.deaths = 0;
        if (tick == 0) bot.tainted = bot.noclipped = false; // checkpoints keep the marks
        if (bot.mode == Mode::Recording) {
            bot.macro.rewind(tick);
            // Still holding through the respawn: record the press again.
            for (auto in : bot.repressed) {
                in.tick = tick;
                bot.macro.add(in);
            }
        }
        if (bot.mode == Mode::Playing) {
            auto from = static_cast<uint32_t>(std::max(0ll, static_cast<long long>(tick) - flux::get("offset")));
            bot.next = bot.macro.seek(from);
            // A checkpoint inside a hold needs that button pressed again.
            bot.injecting = true;
            for (auto const& in : bot.macro.heldAt(from)) this->handleButton(true, in.button, in.player1);
            bot.injecting = false;
        }
    }

    // Also runs when the app loses focus, just before Android might close it.
    void pauseGame(bool unfocused) {
        writeRecovery(this);
        PlayLayer::pauseGame(unfocused);
    }

    // Leaves an outline where the player's hitbox has been.
    void drawTrail() {
        bool on = flux::get("trail") && flux::get("hitbox") && m_player1 && m_objectLayer;
        if (!on && !m_fields->trail) return;
        if (!m_fields->trail) {
            m_fields->trail = CCDrawNode::create();
            m_objectLayer->addChild(m_fields->trail, 1000);
        }
        if (!on || ++m_fields->trailSize > 1500) {
            m_fields->trail->clear();
            m_fields->trailSize = 0;
            if (!on) return;
        }
        auto box = m_player1->getObjectRect();
        CCPoint corners[] = {{box.getMinX(), box.getMinY()}, {box.getMaxX(), box.getMinY()},
                             {box.getMaxX(), box.getMaxY()}, {box.getMinX(), box.getMaxY()}};
        m_fields->trail->drawPolygon(corners, 4, {0.f, 0.f, 0.f, 0.f}, .4f, {1.f, 1.f, 1.f, .45f});
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        this->drawTrail();
        bool show = flux::get("hitbox");
        if (!m_debugDrawNode || (!show && !m_fields->drewHitboxes)) return;
        m_fields->drewHitboxes = show;
        m_isDebugDrawEnabled = show;
        m_debugDrawNode->setVisible(show);
        if (show) {
            bot.noclipped = true; // same rule as noclip: never counts
            this->updateDebugDraw();
        } else {
            m_debugDrawNode->clear();
        }
    }

    void storeCheckpoint(CheckpointObject* checkpoint) {
        m_fields->states[checkpoint] = {capture(m_player1), capture(m_player2)};
        PlayLayer::storeCheckpoint(checkpoint);
    }

    void loadFromCheckpoint(CheckpointObject* checkpoint) {
        PlayLayer::loadFromCheckpoint(checkpoint);
        if (bot.mode == Mode::Idle || !flux::get("practicefix")) return;
        auto it = m_fields->states.find(checkpoint);
        if (it == m_fields->states.end()) return;
        restore(m_player1, it->second[0]);
        restore(m_player2, it->second[1]);
    }

    void levelComplete() {
        if (bot.mode == Mode::Playing && flux::get("loop")) {
            if (m_fields->restarting) return;
            m_fields->restarting = true;
            queueInMainThread([self = Ref<PlayLayer>(this)] {
                if (PlayLayer::get() == self.data()) self->resetLevelFromStart();
            });
            return;
        }
        if (bot.mode == Mode::Recording && flux::get("autosave")) save(this, false);
        bot.mode = Mode::Idle;
        bool safe = bot.noclipped || (bot.tainted && flux::get("safe"));
        bool testMode = m_isTestMode;
        if (safe) m_isTestMode = true; // the game saves nothing for test runs
        PlayLayer::levelComplete();
        m_isTestMode = testMode;
        if (safe) notify("FLUX: safe mode, run not counted");
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        // The anticheat spike must still "kill", or the game flags the attempt.
        if (object != m_anticheatSpike && flux::get("noclip")) {
            bot.noclipped = true;
            bot.touching = true;
            return;
        }
        bool testMode = m_isTestMode;
        if (bot.noclipped || (bot.tainted && flux::get("safe"))) m_isTestMode = true; // blocks new bests
        PlayLayer::destroyPlayer(player, object);
        m_isTestMode = testMode;
        if (flux::get("respawn") && object != m_anticheatSpike && player && player->m_isDead) {
            // Next frame, once the game has finished handling the death.
            queueInMainThread([self = Ref<PlayLayer>(this)] {
                auto pl = PlayLayer::get();
                if (pl == self.data() && pl->m_player1 && pl->m_player1->m_isDead) pl->resetLevel();
            });
        }
    }

    void onQuit() {
        if (pending()) save(this, false); // e.g. leaving from the end screen
        bot = {};
        PlayLayer::onQuit();
    }
};

#include "Menu.inl"

class $modify(PlayerObject) {
    void playDeathEffect() {
        if (!PlayLayer::get() || !flux::get("nodeath")) PlayerObject::playDeathEffect();
    }
    void playSpawnEffect() {
        if (!PlayLayer::get() || !flux::get("noflash")) PlayerObject::playSpawnEffect();
    }
};

class $modify(CCScheduler) {
    void update(float dt) {
        auto pl = PlayLayer::get();
        if (pl && !pl->m_isPaused) dt *= flux::get("speed") / 100.f;
        CCScheduler::update(dt);

        // Keep music and sounds at the same speed as the game.
        static float applied = 1.f;
        float pitch = pl && !pl->m_isPaused && flux::get("pitch") ? flux::get("speed") / 100.f : 1.f;
        if (pitch == applied) return;
        auto system = FMODAudioEngine::sharedEngine()->m_system;
        FMOD::ChannelGroup* master = nullptr;
        if (system && system->getMasterChannelGroup(&master) == FMOD_OK && master) {
            master->setPitch(pitch);
            applied = pitch;
        }
    }
};
