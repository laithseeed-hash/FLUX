// Included by main.cpp: the FLUX menu and the floating button.
namespace {

bool menuOpen = false;
using Box = cocos2d::extension::CCScale9Sprite;

Box* box(CCNode* parent, float w, float h, ccColor3B color, GLubyte opacity, CCPoint pos, int z = 0) {
    float s = std::min(.25f, h / 80.f); // keeps the rounded corners undistorted
    auto node = Box::create("square02b_001.png");
    node->setContentSize({w / s, h / s});
    node->setScale(s);
    node->setColor(color);
    node->setOpacity(opacity);
    node->setPosition(pos);
    parent->addChild(node, z);
    return node;
}

CCLabelBMFont* text(CCNode* parent, char const* str, float scale, CCPoint pos, int z = 1) {
    auto node = CCLabelBMFont::create(str, "bigFont.fnt");
    node->setScale(scale);
    node->setPosition(pos);
    parent->addChild(node, z);
    return node;
}

ccColor4F rgba(ccColor3B c, float a = 1.f) {
    return {c.r / 255.f, c.g / 255.f, c.b / 255.f, a};
}

bool differs(ccColor3B a, ccColor3B b) {
    return a.r != b.r || a.g != b.g || a.b != b.b;
}

constexpr ccColor3B OFF_COLOR{70, 74, 96};

}

class FluxMenu : public Popup {
protected:
    struct Row {
        int setting;
        Box* track = nullptr;
        CCDrawNode* knob = nullptr;
        Slider* slider = nullptr;
        CCLabelBMFont* value = nullptr;
    };
    Ref<PauseLayer> m_pause;
    int m_fluxTab = 0;
    int m_list = 0; // page within the current section or search
    std::string m_query;
    TextInput* m_searchBox = nullptr;
    CCMenuItemSpriteExtra* m_prev = nullptr;
    CCMenuItemSpriteExtra* m_next = nullptr;
    CCLabelBMFont* m_pageLabel = nullptr;
    bool m_leaving = false;
    std::vector<CCNode*> m_page;
    std::vector<Row> m_rows;
    TextInput* m_name = nullptr;
    CCLabelBMFont* m_info = nullptr;
    Box* m_border = nullptr;
    CCLabelBMFont* m_logo = nullptr;
    CCLayerColor* m_underline = nullptr;
    ccColor3B m_color{0, 0, 0};

    bool init(PauseLayer* pause) {
        if (!Popup::init(440.f, 270.f)) return false;
        m_pause = pause;
        m_bgSprite->setVisible(false);
        box(m_mainLayer, 446.f, 276.f, {0, 0, 0}, 110, {224.f, 131.f}, -4);
        m_border = box(m_mainLayer, 443.f, 273.f, {255, 255, 255}, 255, {220.f, 135.f}, -3);
        box(m_mainLayer, 439.f, 269.f, {17, 19, 32}, 255, {220.f, 135.f}, -2);
        box(m_mainLayer, 92.f, 216.f, {255, 255, 255}, 10, {52.f, 112.f}, -1);
        m_logo = text(m_mainLayer, "FLUX", .65f, {62.f, 248.f});

        char const* tabs[] = {"Macro", "Effects", "HUD", "Menu", "Sound"};
        for (int i = 0; i < 5; ++i) {
            this->pill(tabs[i], 78.f, 30.f, {40, 43, 66}, {54.f, 200.f - i * 38.f}, menu_selector(FluxMenu::onTab), i);
        }
        m_underline = CCLayerColor::create({255, 255, 255, 255}, 3.f, 30.f);
        m_underline->setPosition({9.f, 185.f});
        m_mainLayer->addChild(m_underline, 2);

        m_searchBox = TextInput::create(220.f, "Search all settings");
        m_searchBox->setCommonFilter(CommonFilter::Name);
        m_searchBox->setMaxCharCount(20);
        m_searchBox->setScale(.7f);
        m_searchBox->setPosition({340.f, 246.f});
        m_searchBox->setCallback([this](std::string const& value) {
            m_query = lower(value);
            m_list = 0;
            this->build();
        });
        m_mainLayer->addChild(m_searchBox, 1);

        // Page buttons are permanent, so they are never removed inside their own tap.
        m_prev = this->pill("<", 34.f, 26.f, {40, 43, 66}, {224.f, 34.f}, menu_selector(FluxMenu::onPage), -1);
        m_next = this->pill(">", 34.f, 26.f, {40, 43, 66}, {312.f, 34.f}, menu_selector(FluxMenu::onPage), 1);
        m_pageLabel = text(m_mainLayer, "", .35f, {268.f, 34.f});

        menuOpen = true;
        this->build();
        this->scheduleUpdate();
        this->update(0.f);
        float scale = flux::get("uiscale") / 100.f;
        m_mainLayer->setScale(flux::get("anim") ? scale * .8f : scale);
        if (flux::get("anim")) {
            m_mainLayer->runAction(CCEaseBackOut::create(CCScaleTo::create(.25f, scale)));
        }
        return true;
    }

    static std::string lower(std::string value) {
        for (auto& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return value;
    }

    ~FluxMenu() { menuOpen = false; }

    CCMenuItemSpriteExtra* pill(char const* str, float w, float h, ccColor3B color, CCPoint pos, SEL_MenuHandler cb, int tag) {
        auto node = CCNode::create();
        node->setContentSize({w, h});
        box(node, w, h, color, 255, {w / 2, h / 2});
        text(node, str, .35f, {w / 2, h / 2 + 1.f});
        auto item = CCMenuItemSpriteExtra::create(node, this, cb);
        item->setPosition(pos);
        item->setTag(tag);
        m_buttonMenu->addChild(item);
        return item;
    }

    // Adds a node to the current page and slides it in.
    void enter(CCNode* node) {
        m_page.push_back(node);
        if (!flux::get("anim")) return;
        auto home = node->getPosition();
        node->setPosition({home.x + 18.f, home.y});
        node->runAction(CCEaseSineOut::create(CCMoveTo::create(.18f, home)));
    }

    void build() {
        for (auto node : m_page) node->removeFromParent();
        m_page.clear();
        m_rows.clear();
        m_name = nullptr;
        m_info = nullptr;

        std::vector<int> found;
        for (int i = 0; i < static_cast<int>(std::size(flux::SETTINGS)); ++i) {
            auto const& s = flux::SETTINGS[i];
            bool match = m_query.empty()
                ? s.tab == m_fluxTab
                : lower(std::string(s.name) + " " + s.desc).find(m_query) != std::string::npos;
            if (match) found.push_back(i);
        }
        int count = static_cast<int>(found.size());
        int pages = std::max(1, (count + 3) / 4);
        m_list = std::clamp(m_list, 0, pages - 1);
        m_prev->setVisible(pages > 1);
        m_next->setVisible(pages > 1);
        m_pageLabel->setString(pages > 1 ? (std::to_string(m_list + 1) + " / " + std::to_string(pages)).c_str() : "");

        float y = 200.f;
        for (int n = m_list * 4; n < std::min(count, m_list * 4 + 4); ++n) {
            auto const& s = flux::SETTINGS[found[n]];
            this->enter(box(m_mainLayer, 328.f, 32.f, {255, 255, 255}, 14, {268.f, y}));
            auto name = text(m_mainLayer, s.name, .32f, {112.f, y + 6.f});
            name->setAnchorPoint({0.f, .5f});
            this->enter(name);
            auto desc = CCLabelBMFont::create(s.desc, "chatFont.fnt");
            desc->setAnchorPoint({0.f, .5f});
            desc->limitLabelWidth(180.f, .45f, .2f);
            desc->setOpacity(150);
            desc->setPosition({112.f, y - 8.f});
            m_mainLayer->addChild(desc, 1);
            this->enter(desc);
            Row row{found[n]};
            if (s.max == 1) {
                auto node = CCNode::create();
                node->setContentSize({40.f, 22.f});
                row.track = box(node, 40.f, 22.f, OFF_COLOR, 255, {20.f, 11.f});
                row.knob = CCDrawNode::create();
                row.knob->drawDot({0.f, 0.f}, 8.f, {1.f, 1.f, 1.f, 1.f});
                row.knob->setPosition({flux::get(s.key) ? 29.f : 11.f, 11.f});
                node->addChild(row.knob, 1);
                auto item = CCMenuItemSpriteExtra::create(node, this, menu_selector(FluxMenu::onToggle));
                item->setPosition({404.f, y});
                item->setTag(static_cast<int>(m_rows.size()));
                m_buttonMenu->addChild(item);
                this->enter(item);
            } else {
                row.slider = Slider::create(this, menu_selector(FluxMenu::onSlider), .42f);
                row.slider->setValue(static_cast<float>(flux::get(s.key) - s.min) / (s.max - s.min));
                row.slider->setPosition({346.f, y});
                m_mainLayer->addChild(row.slider, 1);
                this->enter(row.slider);
                row.value = text(m_mainLayer, std::to_string(flux::get(s.key)).c_str(), .3f, {416.f, y});
                this->enter(row.value);
            }
            m_rows.push_back(row);
            y -= 36.f;
        }
        if (!count) this->enter(text(m_mainLayer, "No settings found", .4f, {268.f, 150.f}));

        if (m_query.empty() && m_fluxTab == 0) {
            m_name = TextInput::create(180.f, "Name this macro");
            m_name->setCommonFilter(CommonFilter::Name);
            m_name->setMaxCharCount(24);
            m_name->setScale(.7f);
            m_name->setPosition({170.f, 62.f});
            m_name->setCallback([this](std::string const& value) { this->rename(value); });
            m_mainLayer->addChild(m_name, 1);
            this->enter(m_name);
            m_info = text(m_mainLayer, "", .28f, {336.f, 62.f});
            this->enter(m_info);
            this->showSlot();
            this->enter(this->pill("Record", 76.f, 30.f, {200, 55, 75}, {144.f, 28.f}, menu_selector(FluxMenu::onRecord), 0));
            this->enter(this->pill("Play", 76.f, 30.f, {40, 150, 95}, {227.f, 28.f}, menu_selector(FluxMenu::onPlay), 0));
            this->enter(this->pill("Stop", 76.f, 30.f, OFF_COLOR, {310.f, 28.f}, menu_selector(FluxMenu::onStop), 0));
            this->enter(this->pill("Save", 76.f, 30.f, {55, 100, 190}, {393.f, 28.f}, menu_selector(FluxMenu::onSave), 0));
        }
        m_color = {0, 0, 0}; // forces a recolor
    }

    void update(float) override {
        auto c = flux::accent();
        if (!differs(c, m_color)) return;
        m_color = c;
        m_border->setColor(c);
        m_logo->setColor(c);
        m_underline->setColor(c);
        for (auto const& row : m_rows) {
            if (row.track) row.track->setColor(flux::get(flux::SETTINGS[row.setting].key) ? c : OFF_COLOR);
        }
    }

    void showSlot() {
        auto pl = PlayLayer::get();
        if (!pl || !m_name) return;
        auto macro = readSlot(pl, flux::get("slot"));
        m_name->setString(macro ? macro->name : "");
        std::string info = "Empty slot";
        if (macro) {
            info = std::to_string(macro->inputs.size()) + " inputs";
            if (macro->date > 0) {
                auto when = static_cast<std::time_t>(macro->date);
                char day[16] = {};
                if (auto local = std::localtime(&when)) std::strftime(day, sizeof(day), "%Y-%m-%d", local);
                info = std::string(day) + "  |  " + info;
            }
        }
        m_info->setString(info.c_str());
    }

    void rename(std::string const& value) {
        auto pl = PlayLayer::get();
        if (!pl) return;
        int slot = flux::get("slot");
        auto macro = readSlot(pl, slot);
        if (!macro) return; // nothing saved here yet
        macro->name = value;
        if (file::writeStringSafe(macroPath(pl->m_level, slot), macro->serialize()).isErr()) {
            return notify("FLUX: rename failed");
        }
        if (bot.macro.date == macro->date) bot.macro.name = value;
    }

    void onTab(CCObject* sender) {
        if (m_leaving || (sender->getTag() == m_fluxTab && m_query.empty())) return;
        m_fluxTab = sender->getTag();
        m_list = 0;
        m_query.clear();
        m_searchBox->setString("");
        m_underline->stopAllActions();
        m_underline->runAction(CCEaseSineOut::create(CCMoveTo::create(.18f, {9.f, 185.f - m_fluxTab * 38.f})));
        this->build();
    }

    void onPage(CCObject* sender) {
        if (m_leaving) return;
        m_list += sender->getTag();
        this->build();
    }

    void onToggle(CCObject* sender) {
        auto const& row = m_rows[sender->getTag()];
        auto const& s = flux::SETTINGS[row.setting];
        int value = !flux::get(s.key);
        flux::set(s, value);
        row.knob->stopAllActions();
        row.knob->runAction(CCEaseSineOut::create(CCMoveTo::create(.15f, {value ? 29.f : 11.f, 11.f})));
        m_color = {0, 0, 0};
    }

    void onSlider(CCObject* sender) {
        for (auto const& row : m_rows) {
            if (!row.slider || static_cast<CCObject*>(row.slider->getThumb()) != sender) continue;
            auto const& s = flux::SETTINGS[row.setting];
            int steps = static_cast<int>(std::lround(row.slider->getValue() * (s.max - s.min) / s.step));
            flux::set(s, s.min + steps * s.step);
            row.value->setString(std::to_string(flux::get(s.key)).c_str());
            if (std::string_view(s.key) == "slot") this->showSlot();
        }
    }

    void onClose(CCObject* sender) override {
        if (m_leaving) return;
        if (!flux::get("anim")) return Popup::onClose(sender);
        m_leaving = true;
        m_mainLayer->stopAllActions();
        m_mainLayer->runAction(CCSequence::create(
            CCEaseBackIn::create(CCScaleTo::create(.18f, m_mainLayer->getScale() * .7f)),
            CCCallFunc::create(this, callfunc_selector(FluxMenu::finish)),
            nullptr
        ));
    }
    void finish() { Popup::onClose(nullptr); }

    // Asks first if `next` would throw away an unsaved recording.
    bool blocked(void (FluxMenu::*next)(CCObject*)) {
        if (!pending()) return false;
        createQuickPopup("FLUX", "Discard the unsaved recording?", "Cancel", "Discard",
            [self = Ref<FluxMenu>(this), next](FLAlertLayer*, bool yes) {
                if (!yes) return;
                bot.unsaved = false;
                (self.data()->*next)(nullptr);
            });
        return true;
    }

    void begin(Mode mode) {
        auto pl = PlayLayer::get();
        Ref<PauseLayer> pause = m_pause;
        Popup::onClose(nullptr); // instant, so nothing covers gameplay
        pause->onResume(nullptr);
        bot.mode = mode;
        bot.next = 0;
        bot.slot = flux::get("slot");
        if (Loader::get()->isModLoaded("syzzi.click_between_frames")) {
            notify("FLUX: turn off Click Between Frames");
        }
        flux::totalClicks = 0;
        pl->resetLevelFromStart();
    }
    void onRecord(CCObject*) {
        if (m_leaving || !PlayLayer::get() || this->blocked(&FluxMenu::onRecord)) return;
        bot.macro = {};
        this->begin(Mode::Recording);
    }
    void onPlay(CCObject*) {
        auto pl = PlayLayer::get();
        if (m_leaving || !pl || this->blocked(&FluxMenu::onPlay)) return;
        auto result = load(pl);
        if (result != Load::Ok) {
            return notify(result == Load::Empty ? "FLUX: this slot is empty" : "FLUX: that macro file is damaged");
        }
        this->begin(Mode::Playing);
    }
    void onSave(CCObject*) {
        if (auto pl = PlayLayer::get()) save(pl, true);
    }
    void onStop(CCObject*) {
        if (m_leaving) return;
        auto pl = PlayLayer::get();
        bool recording = bot.mode == Mode::Recording;
        Popup::onClose(nullptr);
        if (pl && recording) save(pl, true);
        bot.mode = Mode::Idle;
    }

public:
    static FluxMenu* create(PauseLayer* pause) {
        auto ret = new FluxMenu();
        if (ret->init(pause)) {
            ret->autorelease();
            ret->m_noElasticity = true;
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class FloatingButton : public CCLayer {
    PauseLayer* m_pause = nullptr;
    CCNode* m_root = nullptr;
    CCDrawNode* m_halo = nullptr;
    CCDrawNode* m_body = nullptr;
    CCDrawNode* m_icon = nullptr;
    CCPoint m_start, m_grab, m_target;
    ccColor3B m_color{0, 0, 0};
    int m_mode = -1;
    bool m_moved = false, m_pressed = false;
    float m_scale = 0.f, m_time = 0.f;

    void paint(ccColor3B c, int mode) {
        ccColor3B state = mode == 1 ? ccColor3B{255, 60, 80} : c;
        m_halo->clear();
        m_halo->drawDot({0.f, 0.f}, 27.f, rgba(state, .22f));
        m_body->clear();
        m_body->drawDot({0.f, 0.f}, 23.f, rgba(state));
        m_body->drawDot({0.f, 0.f}, 20.f, {.07f, .08f, .13f, 1.f});
        m_body->drawDot({-5.f, 7.f}, 8.f, {1.f, 1.f, 1.f, .08f});
        m_icon->clear();
        auto fill = rgba(state);
        if (mode == 1) {
            m_icon->drawDot({0.f, 0.f}, 8.f, fill);
        } else if (mode == 2) {
            CCPoint v[] = {{-5.f, -9.f}, {10.f, 0.f}, {-5.f, 9.f}};
            m_icon->drawPolygon(v, 3, fill, 0.f, fill);
        } else {
            CCPoint v[] = {{0.f, -11.f}, {9.f, 0.f}, {0.f, 11.f}, {-9.f, 0.f}};
            m_icon->drawPolygon(v, 4, fill, 0.f, fill);
        }
    }

    CCPoint clamped(CCPoint p) {
        auto size = CCDirector::sharedDirector()->getWinSize();
        return {std::clamp(p.x, 28.f, size.width - 28.f), std::clamp(p.y, 28.f, size.height - 28.f)};
    }

    void setup(PauseLayer* pause) {
        m_pause = pause;
        m_root = CCNode::create();
        this->addChild(m_root);
        auto shadow = CCDrawNode::create();
        shadow->drawDot({2.f, -4.f}, 24.f, {0.f, 0.f, 0.f, .4f});
        m_halo = CCDrawNode::create();
        m_body = CCDrawNode::create();
        m_icon = CCDrawNode::create();
        for (auto node : {shadow, m_halo, m_body, m_icon}) m_root->addChild(node);
        m_target = this->clamped({
            static_cast<float>(Mod::get()->getSavedValue<int>("float-x", 45)),
            static_cast<float>(Mod::get()->getSavedValue<int>("float-y", 45))
        });
        m_root->setPosition(m_target);
        m_root->setScale(0.f);
        this->setTouchEnabled(true);
        this->scheduleUpdate();
    }

public:
    static FloatingButton* create(PauseLayer* pause) {
        auto ret = new FloatingButton();
        ret->init();
        ret->autorelease();
        ret->setup(pause);
        return ret;
    }

    void update(float dt) override {
        m_time += dt;
        float ease = 1.f - std::exp(-22.f * dt); // frame-rate independent smoothing
        int mode = static_cast<int>(bot.mode);
        auto c = flux::accent();
        if (mode != m_mode || differs(c, m_color)) {
            if (mode != m_mode) {
                m_icon->stopAllActions();
                m_icon->setScale(.3f);
                m_icon->runAction(CCEaseBackOut::create(CCScaleTo::create(.25f, 1.f)));
            }
            m_mode = mode;
            m_color = c;
            this->paint(c, mode);
        }
        float goal = flux::get("floatsize") / 100.f * (m_pressed ? .86f : 1.f);
        m_scale += (goal - m_scale) * ease;
        m_root->setScale(m_scale);
        m_halo->setScale(mode == 0 ? 1.f : 1.f + .08f * std::sin(m_time * 5.f));
        auto pos = m_root->getPosition();
        m_root->setPosition({pos.x + (m_target.x - pos.x) * ease, pos.y + (m_target.y - pos.y) * ease});
    }

    void registerWithTouchDispatcher() override {
        CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this, -600, true);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        auto local = this->convertTouchToNodeSpace(touch);
        if (menuOpen || m_pressed || ccpDistance(local, m_root->getPosition()) > 28.f * m_scale) return false;
        m_start = local;
        m_grab = CCPoint{m_root->getPositionX() - local.x, m_root->getPositionY() - local.y};
        m_target = m_root->getPosition();
        m_moved = false;
        m_pressed = true;
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        auto local = this->convertTouchToNodeSpace(touch);
        if (ccpDistance(m_start, local) > 8.f) m_moved = true;
        if (m_moved) m_target = this->clamped({local.x + m_grab.x, local.y + m_grab.y});
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        m_pressed = false;
        if (!m_moved) return FluxMenu::create(m_pause)->show();
        // Glide to the nearest side so the button stays out of the way.
        float width = CCDirector::sharedDirector()->getWinSize().width;
        m_target.x = m_target.x < width / 2 ? 28.f : width - 28.f;
        Mod::get()->setSavedValue<int>("float-x", static_cast<int>(m_target.x));
        Mod::get()->setSavedValue<int>("float-y", static_cast<int>(m_target.y));
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override { m_pressed = false; }
};

class $modify(PauseLayer) {
    void onQuit(CCObject* sender) {
        if (!pending()) return PauseLayer::onQuit(sender);
        createQuickPopup("FLUX", "Leave and lose the unsaved recording?", "Stay", "Leave",
            [self = Ref<PauseLayer>(this)](FLAlertLayer*, bool leave) {
                if (!leave) return;
                bot.unsaved = false;
                self->onQuit(nullptr);
            });
    }

    void customSetup() {
        PauseLayer::customSetup();
        if (PlayLayer::get()) this->addChild(FloatingButton::create(this), 10);
    }
};
