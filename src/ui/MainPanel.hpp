
#pragma once

#include <Geode/Geode.hpp>

namespace flux {

class MainPanel : public cocos2d::CCLayer {
public:
    static MainPanel* create();

    bool init() override;

    void onRecord(cocos2d::CCObject* sender);
    void onPlay(cocos2d::CCObject* sender);
    void onPause(cocos2d::CCObject* sender);
    void onStop(cocos2d::CCObject* sender);
    void onSettings(cocos2d::CCObject* sender);
    void onHide(cocos2d::CCObject* sender);
};

}
