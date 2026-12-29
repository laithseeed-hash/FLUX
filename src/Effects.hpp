#pragma once
#include <chrono>
#include <cmath>
#include <deque>
#include <functional>
#include "Settings.hpp"

namespace flux {

using Clock = std::chrono::steady_clock;

inline std::deque<Clock::time_point>& clicks() {
    static std::deque<Clock::time_point> value;
    return value;
}
inline int totalClicks = 0;
inline int liveParticles = 0;

// A small square that flies out, fades and removes itself.
class Spark : public cocos2d::CCLayerColor {
public:
    static Spark* create(cocos2d::ccColor3B c, float size) {
        auto ret = new Spark();
        ret->initWithColor({c.r, c.g, c.b, 255}, size, size);
        ret->ignoreAnchorPointForPosition(false);
        ret->setAnchorPoint({.5f, .5f});
        ret->autorelease();
        ++liveParticles;
        return ret;
    }
    ~Spark() { --liveParticles; }
};

inline void burst(cocos2d::CCNode* parent, cocos2d::CCPoint at, int count, float spread, float size) {
    using namespace cocos2d;
    for (int i = 0; i < count && liveParticles < 150; ++i) {
        float angle = 6.2832f * i / count + CCRANDOM_0_1();
        float dist = spread * (.4f + CCRANDOM_0_1() * .6f);
        auto spark = Spark::create(accent(), size);
        spark->setPosition(at);
        spark->runAction(CCSequence::create(
            CCSpawn::create(
                CCEaseOut::create(CCMoveBy::create(.4f, {std::cos(angle) * dist, std::sin(angle) * dist}), 2.f),
                CCFadeOut::create(.4f),
                CCScaleTo::create(.4f, .2f),
                nullptr
            ),
            CCRemoveSelf::create(),
            nullptr
        ));
        parent->addChild(spark, 999);
    }
}

inline void onClick(GJBaseGameLayer* layer, bool player1) {
    clicks().push_back(Clock::now());
    ++totalClicks;
    if (get("sound")) {
        FMODAudioEngine::sharedEngine()->playEffect("playSound_01.ogg", 1.f, 0.f, get("volume") / 100.f);
    }
    auto player = player1 ? layer->m_player1 : layer->m_player2;
    if (get("lowlag") || !player || !player->getParent()) return;
    auto at = player->getPosition();
    if (get("particles")) burst(player->getParent(), at, get("amount"), get("spread"), get("size"));
    // Shockwave: a tight, evenly spread outer ring of tiny sparks.
    if (get("ring")) burst(player->getParent(), at, 16, get("spread") * 1.6f, 2.f);
}

class Hud : public cocos2d::CCNode {
    std::function<int()> m_mode, m_inputs;
    cocos2d::CCLabelBMFont* m_badge = nullptr;
    cocos2d::CCLabelBMFont* m_stats = nullptr;
    float m_time = 0.f;
    int m_shownMode = -1, m_cps = -1, m_total = -1, m_count = -1;

public:
    static Hud* create(std::function<int()> mode, std::function<int()> inputs) {
        using namespace cocos2d;
        auto ret = new Hud();
        ret->init();
        ret->autorelease();
        ret->m_mode = std::move(mode);
        ret->m_inputs = std::move(inputs);
        auto size = CCDirector::sharedDirector()->getWinSize();
        auto make = [&](float y, float scale) {
            auto label = CCLabelBMFont::create("", "bigFont.fnt");
            label->setAnchorPoint({0.f, 1.f});
            label->setPosition({8.f, size.height - y});
            label->setScale(scale);
            ret->addChild(label);
            return label;
        };
        ret->m_badge = make(8.f, .45f);
        ret->m_stats = make(28.f, .3f);
        ret->scheduleUpdate();
        return ret;
    }

    void update(float dt) override {
        m_time += dt;
        auto now = Clock::now();
        while (!clicks().empty() && now - clicks().front() > std::chrono::seconds(1)) clicks().pop_front();
        int mode = m_mode();
        float alpha = get("opacity") * 2.55f;

        if (mode != m_shownMode) m_badge->setString(mode == 1 ? "REC" : mode == 2 ? "PLAY" : "");
        m_badge->setVisible(get("badge"));
        m_badge->setColor(mode == 1 ? cocos2d::ccColor3B{255, 60, 60} : accent());
        float wave = get("pulse") ? .7f + .3f * std::sin(m_time * 5.f) : 1.f;
        m_badge->setOpacity(static_cast<GLubyte>(alpha * wave));

        if (mode != m_shownMode) {
            m_shownMode = mode;
            m_badge->stopAllActions();
            m_badge->setScale(.2f);
            m_badge->runAction(cocos2d::CCEaseBackOut::create(cocos2d::CCScaleTo::create(.25f, .45f)));
        }
        // Rebuild the text only when a shown number changes (-2 means hidden).
        int cps = get("cps") ? static_cast<int>(clicks().size()) : -2;
        int total = get("total") ? totalClicks : -2;
        int count = get("inputs") ? m_inputs() : -2;
        if (cps != m_cps || total != m_total || count != m_count) {
            m_cps = cps; m_total = total; m_count = count;
            std::string text;
            if (cps >= 0) text += "CPS " + std::to_string(cps) + "\n";
            if (total >= 0) text += "Clicks " + std::to_string(total) + "\n";
            if (count >= 0) text += "Inputs " + std::to_string(count) + "\n";
            m_stats->setString(text.c_str());
        }
        m_stats->setColor(accent());
        m_stats->setOpacity(static_cast<GLubyte>(alpha));
    }
};

}
