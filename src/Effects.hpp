#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <deque>
#include <functional>
#include "Macro.hpp"
#include "Settings.hpp"

namespace flux {

using Clock = std::chrono::steady_clock;

inline std::deque<Clock::time_point>& clicks() {
    static std::deque<Clock::time_point> value;
    return value;
}
inline int totalClicks = 0;
class Sparks;
inline Sparks* activeSparks = nullptr;

// Every particle lives in one fixed pool drawn by one node.
class Sparks : public cocos2d::CCNode {
    struct Particle { float x, y, vx, vy, life, size; };
    std::array<Particle, 150> m_pool{};
    size_t m_next = 0;
    bool m_active = false;
    cocos2d::CCDrawNode* m_draw = nullptr; // made by create() so the game sets it up

public:
    static Sparks* create() {
        auto ret = new Sparks();
        ret->init();
        ret->autorelease();
        ret->m_draw = cocos2d::CCDrawNode::create();
        ret->addChild(ret->m_draw);
        ret->scheduleUpdate();
        return ret;
    }
    ~Sparks() { if (activeSparks == this) activeSparks = nullptr; }

    void emit(cocos2d::CCPoint at, int count, float spread, float size) {
        for (int i = 0; i < count; ++i) {
            float angle = 6.2832f * i / count + static_cast<float>(CCRANDOM_0_1());
            float speed = spread * (1.f + static_cast<float>(CCRANDOM_0_1()) * 1.5f);
            m_pool[m_next] = {at.x, at.y, std::cos(angle) * speed * 2.f, std::sin(angle) * speed * 2.f, .4f, size};
            m_next = (m_next + 1) % m_pool.size();
        }
        m_active = true;
    }

    void update(float dt) override {
        if (!m_active) return;
        m_draw->clear();
        m_active = false;
        auto c = accent();
        float drag = std::max(0.f, 1.f - 4.f * dt);
        for (auto& p : m_pool) {
            if (p.life <= 0.f) continue;
            p.life -= dt;
            p.x += p.vx * dt;
            p.y += p.vy * dt;
            p.vx *= drag;
            p.vy *= drag;
            float t = std::max(0.f, p.life / .4f);
            m_draw->drawDot({p.x, p.y}, p.size * .5f * t, {c.r / 255.f, c.g / 255.f, c.b / 255.f, t});
            m_active = true;
        }
    }
};

inline void burst(cocos2d::CCNode* parent, cocos2d::CCPoint at, int count, float spread, float size) {
    if (!activeSparks || activeSparks->getParent() != parent) {
        activeSparks = Sparks::create();
        parent->addChild(activeSparks, 999);
    }
    activeSparks->emit(at, count, spread, size);
}

inline void onClick(GJBaseGameLayer* layer, bool player1) {
    clicks().push_back(Clock::now());
    ++totalClicks;
    if (get("sound")) {
        FMODAudioEngine::sharedEngine()->playEffect("playSound_01.ogg", 1.f, 0.f, get("volume") / 100.f);
    }
    auto player = player1 ? layer->m_player1 : layer->m_player2;
    auto parent = layer->m_objectLayer;
    if (get("lowlag") || !player || !parent) return;
    auto at = player->getPosition();
    if (get("particles")) burst(parent, at, get("amount"), get("spread"), get("size"));
    // Shockwave: a tight, evenly spread outer ring of tiny sparks.
    if (get("ring")) burst(parent, at, 16, get("spread") * 1.6f, 2.f);
}

class Hud : public cocos2d::CCNode {
    std::function<int()> m_mode, m_inputs;
    std::function<std::pair<uint32_t, uint32_t>()> m_ticks; // now, macro length
    cocos2d::CCLayerColor* m_bar = nullptr;
    std::string m_badgeText;
    std::function<std::string()> m_extra;
    std::string m_extraText;
    cocos2d::CCLabelBMFont* m_badge = nullptr;
    cocos2d::CCLabelBMFont* m_stats = nullptr;
    float m_time = 0.f;
    int m_shownMode = -1, m_cps = -1, m_total = -1, m_count = -1, m_speed = -1, m_noclip = -1;

public:
    static Hud* create(std::function<int()> mode, std::function<int()> inputs,
                       std::function<std::pair<uint32_t, uint32_t>()> ticks,
                       std::function<std::string()> extra) {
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
        ret->m_stats = make(30.f, .3f);
        ret->m_ticks = std::move(ticks);
        ret->m_extra = std::move(extra);
        ret->m_bar = CCLayerColor::create({255, 255, 255, 255}, 0.f, 3.f);
        ret->m_bar->setPosition({8.f, size.height - 28.f});
        ret->addChild(ret->m_bar);
        ret->scheduleUpdate();
        return ret;
    }

    void update(float dt) override {
        m_time += dt;
        auto now = Clock::now();
        while (!clicks().empty() && now - clicks().front() > std::chrono::seconds(1)) clicks().pop_front();
        int mode = m_mode();
        float alpha = get("opacity") * 2.55f;

        auto [at, length] = m_ticks();
        bool timed = get("progress");
        std::string badge = mode == 1 ? "REC" : mode == 2 ? "PLAY" : "";
        if (mode && timed) badge += " " + Macro::clock(at);
        if (mode == 2 && timed) badge += " / " + Macro::clock(length);
        if (badge != m_badgeText) {
            m_badgeText = badge;
            m_badge->setString(badge.c_str());
        }
        bool bar = mode == 2 && length > 0 && timed && get("badge");
        m_bar->setVisible(bar);
        if (bar) {
            m_bar->setContentSize({110.f * std::min(1.f, static_cast<float>(at) / length), 3.f});
            m_bar->setColor(accent());
            m_bar->setOpacity(static_cast<GLubyte>(alpha));
        }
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
        int speed = get("speed");
        int noclip = get("noclip");
        std::string extra = m_extra();
        if (extra != m_extraText || cps != m_cps || total != m_total || count != m_count || speed != m_speed || noclip != m_noclip) {
            m_extraText = extra;
            m_speed = speed;
            m_noclip = noclip;
            m_cps = cps; m_total = total; m_count = count;
            std::string text;
            if (noclip) text += "NOCLIP - not counted\n";
            if (speed != 100) text += "SPEED " + std::to_string(speed) + "%\n";
            if (cps >= 0) text += "CPS " + std::to_string(cps) + "\n";
            if (total >= 0) text += "Clicks " + std::to_string(total) + "\n";
            if (count >= 0) text += "Inputs " + std::to_string(count) + "\n";
            text += extra;
            m_stats->setString(text.c_str());
        }
        m_stats->setColor(accent());
        m_stats->setOpacity(static_cast<GLubyte>(alpha));
    }
};

}
