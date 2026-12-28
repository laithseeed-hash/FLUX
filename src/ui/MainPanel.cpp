
#include "MainPanel.hpp"

using namespace geode::prelude;

namespace flux {

MainPanel* MainPanel::create() {
    auto ret = new MainPanel();

    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }

    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool MainPanel::init() {
    if (!CCLayer::init())
        return false;

    auto winSize = CCDirector::sharedDirector()->getWinSize();

    setPosition({
        winSize.width / 2 - 180.f,
        winSize.height / 2 - 95.f
    });

    auto background = CCLayerColor::create(
        {24, 22, 38, 245},
        360.f,
        190.f
    );

    addChild(background);

    auto title = CCLabelBMFont::create(
        "FLUX",
        "bigFont.fnt"
    );

    title->setPosition({180.f, 162.f});
    title->setScale(0.8f);
    background->addChild(title);

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    background->addChild(menu);

    auto addButton = [&](const char* text, float x, float y,
                         SEL_MenuHandler callback) {
        auto sprite = ButtonSprite::create(
            text, 90, true, "goldFont.fnt",
            "GJ_button_01.png", 30.f, 0.7f
        );

        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, callback
        );

        button->setPosition({x, y});
        menu->addChild(button);
    };

    addButton("RECORD", 90.f, 105.f,
              menu_selector(MainPanel::onRecord));

    addButton("PLAY", 270.f, 105.f,
              menu_selector(MainPanel::onPlay));

    addButton("PAUSE", 90.f, 50.f,
              menu_selector(MainPanel::onPause));

    addButton("STOP", 270.f, 50.f,
              menu_selector(MainPanel::onStop));

    return true;
}

void MainPanel::onRecord(CCObject*) {
    log::info("FLUX: Record pressed");
}

void MainPanel::onPlay(CCObject*) {
    log::info("FLUX: Play pressed");
}

void MainPanel::onPause(CCObject*) {
    log::info("FLUX: Pause pressed");
}

void MainPanel::onStop(CCObject*) {
    log::info("FLUX: Stop pressed");
}

void MainPanel::onSettings(CCObject*) {
    log::info("FLUX: Settings pressed");
}

void MainPanel::onHide(CCObject*) {
    setVisible(false);
}

}
