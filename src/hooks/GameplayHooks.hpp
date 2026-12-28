
#pragma once

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include "../ui/MainPanel.hpp"

using namespace geode::prelude;

class $modify(FluxMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init())
            return false;

        auto panel = flux::MainPanel::create();

        if (panel) {
            this->addChild(panel, 100);
        }

        return true;
    }
};
