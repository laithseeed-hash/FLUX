// Included by main.cpp: the tabbed menu and the draggable floating button.
namespace { bool menuOpen = false; }

class FluxMenu : public Popup {
protected:
    Ref<PauseLayer> m_pause;
    int m_tab = 0;
    std::vector<CCNode*> m_page;
    cocos2d::extension::CCScale9Sprite* m_panel = nullptr;

    bool init(PauseLayer* pause) {
        if (!Popup::init(400.f, 260.f)) return false;
        m_pause = pause;
        m_bgSprite->setVisible(false);
        m_panel = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
        m_panel->setContentSize({400.f, 260.f});
        m_panel->setPosition({200.f, 130.f});
        m_mainLayer->addChild(m_panel, -1);
        this->setTitle("FLUX", "bigFont.fnt", .8f);
        menuOpen = true;
        this->refresh();
        this->scheduleUpdate();
        if (flux::get("anim")) {
            m_mainLayer->setScale(.6f);
            m_mainLayer->runAction(CCEaseBackOut::create(CCScaleTo::create(.3f, 1.f)));
        }
        return true;
    }

    ~FluxMenu() { menuOpen = false; }

    void update(float) override {
        auto c = flux::accent();
        m_panel->setColor({static_cast<GLubyte>(c.r / 7), static_cast<GLubyte>(c.g / 7), static_cast<GLubyte>(c.b / 7 + 12)});
        m_title->setColor(c);
    }

    void button(char const* text, CCPoint pos, float scale, SEL_MenuHandler callback, int tag, bool lit = false) {
        auto sprite = ButtonSprite::create(text, "bigFont.fnt", lit ? "GJ_button_02.png" : "GJ_button_04.png", .8f);
        sprite->setScale(scale);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, callback);
        item->setPosition(pos);
        item->setTag(tag);
        m_buttonMenu->addChild(item);
        m_page.push_back(item);
    }

    void label(std::string const& text, CCPoint pos, float scale, bool left) {
        auto node = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        node->setScale(scale);
        if (left) node->setAnchorPoint({0.f, .5f});
        node->setPosition(pos);
        m_mainLayer->addChild(node);
        m_page.push_back(node);
    }

    void refresh() {
        for (auto node : m_page) node->removeFromParent();
        m_page.clear();
        char const* tabs[] = {"Macro", "Effects", "HUD", "Menu", "Sound"};
        for (int i = 0; i < 5; ++i) {
            this->button(tabs[i], {48.f + i * 76.f, 208.f}, .55f, menu_selector(FluxMenu::onTab), i, i == m_tab);
        }
        float y = 176.f;
        int index = 0;
        for (auto const& s : flux::SETTINGS) {
            int i = index++;
            if (s.tab != m_tab) continue;
            int value = flux::get(s.key);
            this->label(s.name, {24.f, y}, .35f, true);
            if (s.max == 1) {
                this->button(value ? "ON" : "OFF", {340.f, y}, .5f, menu_selector(FluxMenu::onPlus), i, value);
            } else {
                this->button("-", {295.f, y}, .5f, menu_selector(FluxMenu::onMinus), i);
                this->label(std::to_string(value), {335.f, y}, .4f, false);
                this->button("+", {375.f, y}, .5f, menu_selector(FluxMenu::onPlus), i);
            }
            y -= 23.f;
        }
        if (m_tab == 0) {
            this->button("Record", {75.f, 45.f}, .7f, menu_selector(FluxMenu::onRecord), 0);
            this->button("Play", {160.f, 45.f}, .7f, menu_selector(FluxMenu::onPlay), 0);
            this->button("Stop", {240.f, 45.f}, .7f, menu_selector(FluxMenu::onStop), 0);
            this->button("Save", {325.f, 45.f}, .7f, menu_selector(FluxMenu::onSave), 0);
        }
    }

    // Rebuild on the next frame so a button is never deleted inside its own tap.
    void later() {
        queueInMainThread([self = Ref<FluxMenu>(this)] { self->refresh(); });
    }
    void change(CCObject* sender, int direction) {
        auto const& s = flux::SETTINGS[sender->getTag()];
        flux::set(s, flux::get(s.key) + direction * s.step);
        this->later();
    }
    void onPlus(CCObject* sender) { this->change(sender, 1); }
    void onMinus(CCObject* sender) { this->change(sender, -1); }
    void onTab(CCObject* sender) {
        m_tab = sender->getTag();
        this->later();
    }

    void begin(Mode mode) {
        auto pl = PlayLayer::get();
        Ref<PauseLayer> pause = m_pause;
        this->onClose(nullptr);
        pause->onResume(nullptr);
        bot.mode = mode;
        bot.next = 0;
        flux::totalClicks = 0;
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
        if (!load(pl)) return notify("FLUX: this slot is empty");
        this->begin(Mode::Playing);
    }
    void onSave(CCObject*) {
        if (auto pl = PlayLayer::get()) save(pl);
    }
    void onStop(CCObject*) {
        auto pl = PlayLayer::get();
        if (pl && bot.mode == Mode::Recording) save(pl);
        bot.mode = Mode::Idle;
        this->onClose(nullptr);
    }

public:
    static FluxMenu* create(PauseLayer* pause) {
        auto ret = new FluxMenu();
        if (ret->init(pause)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class FloatingButton : public CCLayer {
    PauseLayer* m_pause = nullptr;
    CCSprite* m_icon = nullptr;
    CCPoint m_start;
    bool m_moved = false;

public:
    static FloatingButton* create(PauseLayer* pause) {
        auto ret = new FloatingButton();
        ret->init();
        ret->autorelease();
        ret->setup(pause);
        return ret;
    }

    void setup(PauseLayer* pause) {
        m_pause = pause;
        m_icon = CCSprite::createWithSpriteFrameName("GJ_playEditorBtn_001.png");
        m_icon->setPosition({
            static_cast<float>(Mod::get()->getSavedValue<int>("float-x", 45)),
            static_cast<float>(Mod::get()->getSavedValue<int>("float-y", 45))
        });
        this->addChild(m_icon);
        this->setTouchEnabled(true);
        this->scheduleUpdate();
    }

    void update(float) override {
        m_icon->setScale(.7f * flux::get("floatsize") / 100.f);
        m_icon->setColor(flux::accent());
    }

    void registerWithTouchDispatcher() override {
        CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this, -600, true);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        m_start = touch->getLocation();
        m_moved = false;
        return !menuOpen && m_icon->boundingBox().containsPoint(this->convertTouchToNodeSpace(touch));
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (ccpDistance(m_start, touch->getLocation()) > 8.f) m_moved = true;
        if (m_moved) m_icon->setPosition(this->convertTouchToNodeSpace(touch));
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        if (!m_moved) return FluxMenu::create(m_pause)->show();
        Mod::get()->setSavedValue<int>("float-x", static_cast<int>(m_icon->getPositionX()));
        Mod::get()->setSavedValue<int>("float-y", static_cast<int>(m_icon->getPositionY()));
    }
};

class $modify(PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        if (PlayLayer::get()) this->addChild(FloatingButton::create(this), 10);
    }
};
