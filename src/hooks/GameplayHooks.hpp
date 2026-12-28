
#pragma once

#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include "../ui/MainPanel.hpp"

using namespace geode::prelude;

class $modify(FluxPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects))
            return false;

        auto sprite = CCSprite::createWithSpriteFrameName(
            "GJ_plusBtn_001.png"
        );

        if (!sprite)
            return true;

        auto button = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(FluxPlayLayer::onFluxButton)
        );

        if (button) {
            auto menu = CCMenu::create();
            menu->setID("flux-floating-menu");
            menu->setPosition({0.f, 0.f});

            button->setPosition({35.f, 35.f});
            button->setScale(0.75f);

            menu->addChild(button);
            this->addChild(menu, 1000);
        }

        return true;
    }

    void onFluxButton(CCObject*) {
        auto panel = flux::MainPanel::create();

        if (panel) {
            this->addChild(panel, 1001);
        }
    }
};
