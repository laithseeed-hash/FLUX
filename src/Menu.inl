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

namespace {

// Recording and playback actions shared by the menu and the floating panel.
void requestStart(Mode mode) {
    auto pl = PlayLayer::get();
    if (!pl) return notify("FLUX: open a level first");
    if (pl->m_hasCompletedLevel) return notify("FLUX: restart the level first");
    if (pending()) {
        createQuickPopup("FLUX", "Discard the unsaved recording?", "Cancel", "Discard",
            [mode](FLAlertLayer*, bool yes) {
                if (!yes) return;
                bot.unsaved = false;
                requestStart(mode);
            });
        return;
    }
    if (mode == Mode::Recording) {
        bot.macro = {};
    } else {
        auto result = load(pl);
        if (result != Load::Ok) {
            return notify(result == Load::Empty ? "FLUX: this slot is empty" : "FLUX: that macro file is damaged");
        }
    }
    if (pl->getParent()) {
        if (auto pause = pl->getParent()->getChildByType<PauseLayer>(0)) pause->onResume(nullptr);
    }
    bot.mode = mode;
    bot.next = 0;
    bot.slot = flux::get("slot");
    if (Loader::get()->isModLoaded("syzzi.click_between_frames")) {
        notify("FLUX: turn off Click Between Frames");
    }
    flux::totalClicks = 0;
    pl->resetLevelFromStart();
}

void stopBot() {
    auto pl = PlayLayer::get();
    if (pl && bot.mode == Mode::Recording) save(pl, true);
    bot.mode = Mode::Idle;
}

}

#include "Timeline.inl"

class FluxMenu : public Popup {
protected:
    struct Row {
        int setting;
        Box* track = nullptr;
        CCDrawNode* knob = nullptr;
        Slider* slider = nullptr;
        CCLabelBMFont* value = nullptr;
    };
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
    struct Entry { asp::fs::Path path; std::string file; flux::Macro macro; };
    std::vector<Entry> m_library;
    bool m_thisLevel = false;
    std::string m_folder; // shown folder, empty = all
    TextInput* m_name = nullptr;
    CCLabelBMFont* m_info = nullptr;
    Box* m_border = nullptr;
    Box* m_panel = nullptr;
    CCLabelBMFont* m_logo = nullptr;
    CCLayerColor* m_underline = nullptr;
    ccColor3B m_color{0, 0, 0};

    bool setupMenu() {
        if (!Popup::init(440.f, 270.f)) return false;
        m_bgSprite->setVisible(false);
        box(m_mainLayer, 446.f, 276.f, {0, 0, 0}, 110, {224.f, 131.f}, -4);
        m_border = box(m_mainLayer, 443.f, 273.f, {255, 255, 255}, 255, {220.f, 135.f}, -3);
        m_panel = box(m_mainLayer, 439.f, 269.f, flux::panel(), 255, {220.f, 135.f}, -2);
        box(m_mainLayer, 92.f, 216.f, {255, 255, 255}, 10, {52.f, 112.f}, -1);
        m_logo = text(m_mainLayer, "FLUX", .65f, {62.f, 248.f});

        char const* tabs[] = {"Macro", "Effects", "HUD", "Menu", "Extra", "Library"};
        for (int i = 0; i < 6; ++i) {
            this->pill(tabs[i], 78.f, 28.f, {40, 43, 66}, {54.f, 200.f - i * 33.f}, menu_selector(FluxMenu::onTab), i);
        }
        m_underline = CCLayerColor::create({255, 255, 255, 255}, 3.f, 28.f);
        m_underline->setPosition({9.f, 186.f});
        m_mainLayer->addChild(m_underline, 2);

        m_searchBox = TextInput::create(220.f, "Search");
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
        if (m_fluxTab == 5) return this->buildLibrary();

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
                row.value = text(m_mainLayer, flux::shown(s).c_str(), .3f, {416.f, y});
                row.value->limitLabelWidth(40.f, .3f, .1f);
                this->enter(row.value);
            }
            m_rows.push_back(row);
            y -= 36.f;
        }
        if (!count) this->enter(text(m_mainLayer, "No settings found", .4f, {268.f, 150.f}));

        if (m_query.empty() && m_fluxTab == 3) {
            this->enter(this->pill("Reset pos", 76.f, 26.f, OFF_COLOR, {144.f, 34.f}, menu_selector(FluxMenu::onResetButton), 0));
            this->enter(this->pill("Accent", 54.f, 26.f, OFF_COLOR, {362.f, 34.f}, menu_selector(FluxMenu::onColor), 0));
            this->enter(this->pill("Panel", 42.f, 26.f, OFF_COLOR, {412.f, 34.f}, menu_selector(FluxMenu::onColor), 1));
        }
        if (m_query.empty() && m_fluxTab == 4) {
            this->enter(this->pill("Backup", 76.f, 26.f, OFF_COLOR, {144.f, 34.f}, menu_selector(FluxMenu::onBackup), 0));
            this->enter(this->pill("Restore", 76.f, 26.f, OFF_COLOR, {388.f, 34.f}, menu_selector(FluxMenu::onRestore), 0));
        }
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
        m_panel->setColor(flux::panel());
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

    static void importReplays() {
        auto files = file::readDirectory(Mod::get()->getSaveDir());
        if (files.isErr()) return;
        for (auto const& path : files.unwrap()) {
            std::string full = path.string();
            size_t cut = full.ends_with(".gdr2") ? 5 : full.ends_with(".gdr") ? 4 : full.ends_with(".gdr.json") ? 9 : 0;
            if (!cut || file::readString(full + ".done").isOk()) continue;
            auto bytes = file::readBinary(path);
            if (bytes.isErr()) continue;
            auto data = bytes.unwrap();
            std::string error;
            auto macro = cut == 5 ? flux::fromGdr(data, error) : flux::fromGdr1(data, error);
            auto base = full.substr(0, full.size() - cut);
            if (macro) {
                macro->name = base.substr(base.find_last_of('/') + 1);
                macro->date = static_cast<long long>(std::time(nullptr));
                auto target = base + (cut == 5 ? "-imported.flux" : "-old.flux");
                if (file::writeStringSafe(target, macro->serialize()).isErr()) continue;
                notify("FLUX: replay imported (timing may differ)");
            } else {
                notify("FLUX import: " + error);
            }
            (void)file::writeStringSafe(full + ".done", "1"); // the original stays as it was
        }
    }

    void scan() {
        importReplays();
        m_library.clear();
        auto files = file::readDirectory(Mod::get()->getSaveDir());
        if (files.isErr()) return notify("FLUX: could not read the library");
        for (auto const& path : files.unwrap()) {
            std::string full = path.string();
            if (!full.ends_with(".flux")) continue;
            auto content = file::readString(path);
            if (content.isErr()) continue;
            auto macro = flux::Macro::parse(content.unwrap());
            if (!macro) continue; // damaged files are left untouched
            auto stem = full.substr(full.find_last_of('/') + 1);
            stem.resize(stem.size() - 5);
            m_library.push_back({path, stem, std::move(*macro)});
        }
    }

    static std::string title(Entry const& e) {
        return e.macro.name.empty() ? "Unnamed" : e.macro.name;
    }

    void buildLibrary() {
        int sort = Mod::get()->getSavedValue<int>("library-sort", 0);
        std::vector<int> found;
        for (int i = 0; i < static_cast<int>(m_library.size()); ++i) {
            auto const& e = m_library[i];
            auto pl = PlayLayer::get();
            if (!m_folder.empty() && e.macro.folder != m_folder) continue;
            if (m_thisLevel && pl && e.macro.level != std::string(pl->m_level->m_levelName)) continue;
            if (lower(e.macro.name + " " + e.macro.level + " " + e.file).find(m_query) != std::string::npos) {
                found.push_back(i);
            }
        }
        std::stable_sort(found.begin(), found.end(), [this, sort](int a, int b) {
            auto const& x = m_library[a].macro;
            auto const& y = m_library[b].macro;
            if (x.favorite != y.favorite) return x.favorite;
            if (sort == 1) return lower(x.name) < lower(y.name);
            if (sort == 2) return x.inputs.size() > y.inputs.size();
            return x.date > y.date;
        });
        int count = static_cast<int>(found.size());
        int pages = std::max(1, (count + 3) / 4);
        m_list = std::clamp(m_list, 0, pages - 1);
        m_prev->setVisible(pages > 1);
        m_next->setVisible(pages > 1);
        m_pageLabel->setString(pages > 1 ? (std::to_string(m_list + 1) + " / " + std::to_string(pages)).c_str() : "");

        float y = 200.f;
        for (int n = m_list * 4; n < std::min(count, m_list * 4 + 4); ++n) {
            int i = found[n];
            auto const& e = m_library[i];
            this->enter(box(m_mainLayer, 328.f, 32.f, {255, 255, 255}, 14, {268.f, y}));
            auto name = text(m_mainLayer, ((e.macro.favorite ? "* " : "") + title(e)).c_str(), .32f, {112.f, y + 6.f});
            name->setAnchorPoint({0.f, .5f});
            name->limitLabelWidth(148.f, .32f, .15f);
            this->enter(name);
            std::string info = e.macro.level.empty() ? e.file : e.macro.level;
            if (e.macro.date > 0) {
                auto when = static_cast<std::time_t>(e.macro.date);
                char day[16] = {};
                if (auto local = std::localtime(&when)) std::strftime(day, sizeof(day), "%Y-%m-%d", local);
                info += std::string(" | ") + day;
            }
            info += " | " + std::to_string(e.macro.inputs.size()) + " inputs";
            info += " | " + flux::Macro::clock(e.macro.duration());
            info += " | " + std::to_string(e.macro.peakCps()) + " cps";
            if (!e.macro.folder.empty()) info = "[" + e.macro.folder + "] " + info;
            if (e.macro.twoPlayer()) info += " | 2P";
            for (int j = 0; j < static_cast<int>(m_library.size()); ++j) {
                if (j != i && e.macro.sameInputs(m_library[j].macro)) {
                    info += " | copy";
                    break;
                }
            }
            auto desc = CCLabelBMFont::create(info.c_str(), "chatFont.fnt");
            desc->setAnchorPoint({0.f, .5f});
            desc->limitLabelWidth(150.f, .45f, .2f);
            desc->setPosition({112.f, y - 8.f});
            m_mainLayer->addChild(desc, 1);
            this->enter(desc);
            this->enter(this->pill("Fav", 30.f, 26.f, e.macro.favorite ? ccColor3B{170, 130, 30} : OFF_COLOR, {285.f, y}, menu_selector(FluxMenu::onFavorite), i));
            this->enter(this->pill("Edit", 36.f, 26.f, {55, 100, 190}, {322.f, y}, menu_selector(FluxMenu::onEdit), i));
            this->enter(this->pill("Use", 40.f, 26.f, {40, 150, 95}, {365.f, y}, menu_selector(FluxMenu::onUse), i));
            this->enter(this->pill("X", 30.f, 26.f, {200, 55, 75}, {408.f, y}, menu_selector(FluxMenu::onDelete), i));
            y -= 36.f;
        }
        if (!count) {
            this->enter(text(m_mainLayer, m_library.empty() ? "No saved macros yet" : "No matches", .4f, {268.f, 150.f}));
        }
        char const* sorts[] = {"Newest", "Name", "Inputs"};
        this->enter(this->pill(sorts[std::clamp(sort, 0, 2)], 76.f, 26.f, OFF_COLOR, {144.f, 34.f}, menu_selector(FluxMenu::onSort), 0));
        if (!this->folders().empty()) {
            std::string label = m_folder.empty() ? "Folders" : m_folder.substr(0, 9);
            this->enter(this->pill(label.c_str(), 80.f, 24.f, OFF_COLOR, {176.f, 246.f}, menu_selector(FluxMenu::onFolder), 0));
        }
        if (PlayLayer::get()) {
            this->enter(this->pill(m_thisLevel ? "This level" : "All levels", 76.f, 26.f, OFF_COLOR, {388.f, 34.f}, menu_selector(FluxMenu::onFilter), 0));
        }
        m_color = {0, 0, 0};
    }

    std::set<std::string> folders() const {
        std::set<std::string> names;
        for (auto const& e : m_library) {
            if (!e.macro.folder.empty()) names.insert(e.macro.folder);
        }
        return names;
    }

    // Steps through: all, then each folder, then all again.
    void onFolder(CCObject*) {
        auto names = this->folders();
        auto next = names.upper_bound(m_folder);
        m_folder = next == names.end() ? "" : *next;
        m_list = 0;
        this->later();
    }

    void onFilter(CCObject*) {
        m_thisLevel = !m_thisLevel;
        m_list = 0;
        this->later();
    }

    // Rebuild next frame, so a button is never removed inside its own tap.
    void later() {
        queueInMainThread([self = Ref<FluxMenu>(this)] {
            if (self->m_fluxTab != 5) return;
            self->scan();
            self->build();
        });
    }

    void onSort(CCObject*) {
        int sort = Mod::get()->getSavedValue<int>("library-sort", 0);
        Mod::get()->setSavedValue<int>("library-sort", (sort + 1) % 3);
        this->later();
    }

    void onFavorite(CCObject* sender) {
        auto& e = m_library[sender->getTag()];
        e.macro.favorite = !e.macro.favorite;
        if (file::writeStringSafe(e.path, e.macro.serialize()).isErr()) notify("FLUX: save FAILED");
        this->later();
    }

    // Copies a library macro into the selected slot of the open level.
    void onUse(CCObject* sender) {
        auto pl = PlayLayer::get();
        if (!pl) return notify("FLUX: open a level first");
        if (bot.mode != Mode::Idle) return notify("FLUX: press Stop first");
        if (pending()) return notify("FLUX: save your recording first");
        bot.macro = m_library[sender->getTag()].macro;
        save(pl, true);
        this->later();
    }

    void onEdit(CCObject* sender) {
        auto const& e = m_library[sender->getTag()];
        TimelinePopup::create(e.path, e.macro, [self = Ref<FluxMenu>(this)] { self->later(); })->show();
    }

    void onDelete(CCObject* sender) {
        auto const& e = m_library[sender->getTag()];
        createQuickPopup("FLUX", "Delete <cr>" + title(e) + "</c>? This can't be undone.", "Cancel", "Delete",
            [self = Ref<FluxMenu>(this), path = e.path](FLAlertLayer*, bool yes) {
                if (!yes) return;
                if (asp::fs::removeFile(path).isErr()) {
                    notify("FLUX: delete failed");
                } else {
                    (void)asp::fs::removeFile(path.string() + ".orig"); // timeline backup, if any
                }
                self->later();
            });
    }

    void onTab(CCObject* sender) {
        if (m_leaving || (sender->getTag() == m_fluxTab && m_query.empty() && m_fluxTab != 5)) return;
        m_fluxTab = sender->getTag();
        m_list = 0;
        m_query.clear();
        m_searchBox->setString("");
        if (m_fluxTab == 5) this->scan();
        m_underline->stopAllActions();
        m_underline->runAction(CCEaseSineOut::create(CCMoveTo::create(.18f, {9.f, 186.f - m_fluxTab * 33.f})));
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
            row.value->setString(flux::shown(s).c_str());
            row.value->limitLabelWidth(40.f, .3f, .1f);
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

    void start(Mode mode) {
        if (m_leaving) return;
        if (!PlayLayer::get()) return notify("FLUX: open a level first");
        Popup::onClose(nullptr); // instant, so nothing covers gameplay
        requestStart(mode);
    }
    void onRecord(CCObject*) { this->start(Mode::Recording); }
    void onPlay(CCObject*) { this->start(Mode::Playing); }
    void onSave(CCObject*) {
        if (auto pl = PlayLayer::get()) save(pl, true);
    }
    void onStop(CCObject*) {
        if (m_leaving) return;
        Popup::onClose(nullptr);
        stopBot();
    }
    // Picking a color switches to the Custom theme.
    void onColor(CCObject* sender) {
        bool isPanel = sender->getTag() == 1;
        auto picker = ColorPickPopup::create(isPanel ? flux::panel() : flux::themeAccent());
        picker->setCallback([isPanel](ccColor4B const& color) {
            auto accent = flux::themeAccent();
            auto panel = flux::panel();
            (isPanel ? panel : accent) = {color.r, color.g, color.b};
            flux::saveColor("custom-accent", accent);
            flux::saveColor("custom-panel", panel);
            flux::set(*std::find_if(std::begin(flux::SETTINGS), std::end(flux::SETTINGS), [](auto const& s) {
                return std::string_view(s.key) == "theme";
            }), 11);
        });
        picker->show();
    }

    // Copies every readable macro between folders. Returns how many were copied.
    static int copyMacros(asp::fs::Path const& from, asp::fs::Path const& to, bool overwrite) {
        auto files = file::readDirectory(from);
        if (files.isErr()) return 0;
        int count = 0;
        for (auto const& path : files.unwrap()) {
            std::string full = path.string();
            if (!full.ends_with(".flux")) continue;
            auto target = to / full.substr(full.find_last_of('/') + 1);
            if (!overwrite && file::readString(target).isOk()) continue;
            auto data = file::readString(path);
            // A damaged file never replaces a good backup.
            if (data.isErr() || !flux::Macro::parse(data.unwrap())) continue;
            if (file::writeStringSafe(target, data.unwrap()).isOk()) ++count;
        }
        return count;
    }

    void onBackup(CCObject*) {
        auto folder = Mod::get()->getSaveDir() / std::string("backup");
        if (file::createDirectoryAll(folder).isErr()) return notify("FLUX: backup failed");
        notify("FLUX: backed up " + std::to_string(copyMacros(Mod::get()->getSaveDir(), folder, true)) + " macros");
    }

    // Brings back only missing macros, so newer ones are never replaced.
    void onRestore(CCObject*) {
        auto folder = Mod::get()->getSaveDir() / std::string("backup");
        int count = copyMacros(folder, Mod::get()->getSaveDir(), false);
        notify("FLUX: restored " + std::to_string(count) + " missing macros");
    }

    void onResetButton(CCObject*) {
        Mod::get()->setSavedValue<int>("fab-x", -1);
        notify("FLUX: button position reset");
    }

public:
    static FluxMenu* create() {
        auto ret = new FluxMenu();
        if (ret->setupMenu()) {
            ret->autorelease();
            ret->m_noElasticity = true;
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class FloatingButton : public CCLayer {
    CCNode* m_root = nullptr;
    CCDrawNode* m_body = nullptr;
    std::vector<CCNode*> m_items; // quick panel: status label first, then 4 buttons
    CCScene* m_scene = nullptr;
    CCPoint m_start, m_grab, m_target;
    ccColor3B m_color{0, 0, 0};
    int m_mode = -1, m_alpha = -1, m_item = -1;
    bool m_moved = false, m_pressed = false;
    float m_scale = .1f;

    void paint(ccColor3B c, int mode, float a) {
        ccColor3B state = mode == 1 ? ccColor3B{255, 60, 80} : c;
        m_body->clear();
        m_body->drawDot({2.f, -3.f}, 24.f, {0.f, 0.f, 0.f, .35f * a});
        m_body->drawDot({0.f, 0.f}, 23.f, rgba(state, a));
        m_body->drawDot({0.f, 0.f}, 20.f, {.07f, .08f, .13f, a});
        auto fill = rgba(state, a);
        if (mode == 1) {
            m_body->drawDot({0.f, 0.f}, 8.f, fill);
        } else if (mode == 2) {
            CCPoint v[] = {{-5.f, -9.f}, {10.f, 0.f}, {-5.f, 9.f}};
            m_body->drawPolygon(v, 3, fill, 0.f, fill);
        } else {
            CCPoint v[] = {{0.f, -11.f}, {9.f, 0.f}, {0.f, 11.f}, {-9.f, 0.f}};
            m_body->drawPolygon(v, 4, fill, 0.f, fill);
        }
    }

    static CCPoint clamped(CCPoint p) {
        auto size = CCDirector::sharedDirector()->getWinSize();
        return {std::clamp(p.x, 26.f, size.width - 26.f), std::clamp(p.y, 26.f, size.height - 26.f)};
    }

    static CCPoint savedPosition() {
        auto size = CCDirector::sharedDirector()->getWinSize();
        int x = Mod::get()->getSavedValue<int>("fab-x", -1);
        // Default: left side, above the platformer controls.
        if (x < 0) return {28.f, size.height * .62f};
        return clamped({static_cast<float>(x), static_cast<float>(Mod::get()->getSavedValue<int>("fab-y", 200))});
    }

    bool shouldShow() {
        if (menuOpen || !Mod::get()->getSettingValue<bool>("show-button")) return false;
        if (auto pl = PlayLayer::get()) {
            // The pause screen always shows it, so the menu stays reachable.
            return pl->m_isPaused || flux::get("fab_game");
        }
        return flux::get("fab_menu");
    }

    void closePanel() {
        for (auto node : m_items) {
            node->stopAllActions();
            node->runAction(CCSequence::create(CCScaleTo::create(.1f, 0.f), CCRemoveSelf::create(), nullptr));
        }
        m_items.clear();
    }

    void openPanel() {
        this->closePanel();
        // Pause first, so choosing an action never costs an attempt.
        if (auto pl = PlayLayer::get(); pl && !pl->m_isPaused && !pl->m_hasCompletedLevel) {
            pl->pauseGame(false);
        }
        auto size = CCDirector::sharedDirector()->getWinSize();
        auto from = m_root->getPosition();
        float x = from.x + (from.x < size.width / 2 ? 64.f : -64.f);
        float y = std::clamp(from.y, 74.f, size.height - 86.f);
        auto add = [&](CCNode* node, float offset) {
            this->addChild(node, 1);
            m_items.push_back(node);
            CCPoint home{x, y + offset};
            if (!flux::get("anim")) return node->setPosition(home);
            node->setPosition(from);
            node->setScale(.2f);
            node->runAction(CCEaseBackOut::create(CCMoveTo::create(.18f, home)));
            node->runAction(CCScaleTo::create(.14f, 1.f));
        };

        std::string status = "Ready";
        if (bot.mode == Mode::Recording) status = "REC: " + std::to_string(bot.macro.inputs.size()) + " inputs";
        if (bot.mode == Mode::Playing) {
            status = "PLAY " + std::to_string(bot.next) + " / " + std::to_string(bot.macro.inputs.size());
        }
        auto label = CCLabelBMFont::create(status.c_str(), "bigFont.fnt");
        label->limitLabelWidth(90.f, .35f, .15f);
        auto holder = CCNode::create();
        holder->addChild(label);
        add(holder, 66.f);

        char const* names[] = {"Record", "Play", "Stop", "Menu"};
        ccColor3B colors[] = {{200, 55, 75}, {40, 150, 95}, OFF_COLOR, {55, 100, 190}};
        for (int i = 0; i < 4; ++i) {
            auto node = CCNode::create();
            box(node, 70.f, 28.f, colors[i], 240, {0.f, 0.f});
            text(node, names[i], .35f, {0.f, 1.f});
            add(node, 38.f - i * 32.f);
        }
    }

    // Which panel button is under the finger, or -1.
    int itemAt(CCPoint p) {
        for (int i = 1; i < static_cast<int>(m_items.size()); ++i) {
            auto at = m_items[i]->getPosition();
            if (std::abs(p.x - at.x) <= 35.f && std::abs(p.y - at.y) <= 15.f) return i - 1;
        }
        return -1;
    }

    void act(int item) {
        this->closePanel();
        if (item == 0) requestStart(Mode::Recording);
        if (item == 1) requestStart(Mode::Playing);
        if (item == 2) stopBot();
        if (item == 3) FluxMenu::create()->show();
    }

    void setup() {
        m_root = CCNode::create();
        this->addChild(m_root);
        m_body = CCDrawNode::create();
        m_root->addChild(m_body);
        m_target = savedPosition();
        m_root->setPosition(m_target);
        this->setTouchEnabled(true);
        this->scheduleUpdate();
    }

public:
    static FloatingButton* create() {
        auto ret = new FloatingButton();
        ret->init();
        ret->autorelease();
        ret->setup();
        return ret;
    }

    void update(float dt) override {
        this->setVisible(this->shouldShow());
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        auto pl = PlayLayer::get();
        if (scene != m_scene || !this->isVisible() || (pl && !pl->m_isPaused && !pl->m_hasCompletedLevel)) {
            m_scene = scene;
            if (!m_items.empty()) this->closePanel();
        }
        if (!this->isVisible()) {
            m_pressed = false;
            return;
        }
        int mode = static_cast<int>(bot.mode);
        int alpha = flux::get("fab_alpha");
        auto c = flux::accent();
        if (mode != m_mode || alpha != m_alpha || differs(c, m_color)) {
            m_mode = mode;
            m_alpha = alpha;
            m_color = c;
            this->paint(c, mode, alpha / 100.f);
        }
        if (!m_pressed) {
            // "Reset pos" and screen rotation are picked up here.
            if (Mod::get()->getSavedValue<int>("fab-x", -1) < 0) m_target = savedPosition();
            m_target = clamped(m_target);
        }
        float ease = 1.f - std::exp(-22.f * std::min(dt, .1f));
        float goal = flux::get("floatsize") / 100.f * (m_pressed ? .86f : 1.f);
        m_scale += (goal - m_scale) * ease;
        m_root->setScale(m_scale);
        auto pos = m_root->getPosition();
        m_root->setPosition({pos.x + (m_target.x - pos.x) * ease, pos.y + (m_target.y - pos.y) * ease});
    }

    void registerWithTouchDispatcher() override {
        CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this, -600, true);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!this->isVisible() || menuOpen || m_pressed) return false;
        auto local = this->convertTouchToNodeSpace(touch);
        m_item = this->itemAt(local);
        if (m_item >= 0) return true;
        if (ccpDistance(local, m_root->getPosition()) > 26.f * m_scale) {
            this->closePanel();
            return false;
        }
        m_start = local;
        m_grab = CCPoint{m_root->getPositionX() - local.x, m_root->getPositionY() - local.y};
        m_target = m_root->getPosition();
        m_moved = false;
        m_pressed = true;
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_pressed || flux::get("fab_lock")) return;
        auto local = this->convertTouchToNodeSpace(touch);
        if (!m_moved && ccpDistance(m_start, local) > 8.f) {
            m_moved = true;
            this->closePanel();
        }
        if (m_moved) m_target = clamped({local.x + m_grab.x, local.y + m_grab.y});
    }

    void ccTouchEnded(CCTouch* touch, CCEvent*) override {
        if (m_item >= 0) {
            if (this->itemAt(this->convertTouchToNodeSpace(touch)) == m_item) this->act(m_item);
            m_item = -1;
            return;
        }
        if (!m_pressed) return;
        m_pressed = false;
        if (!m_moved) {
            if (m_items.empty()) return this->openPanel();
            return this->closePanel();
        }
        // Glide to the nearest side so the button stays out of the way.
        float width = CCDirector::sharedDirector()->getWinSize().width;
        m_target.x = m_target.x < width / 2 ? 28.f : width - 28.f;
        Mod::get()->setSavedValue<int>("fab-x", static_cast<int>(m_target.x));
        Mod::get()->setSavedValue<int>("fab-y", static_cast<int>(m_target.y));
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        m_pressed = false;
        m_item = -1;
    }
};

class StepButtons : public CCLayer {
    CCNode* m_one = nullptr;
    CCNode* m_ten = nullptr;
    int m_held = 0;

    static CCNode* make(char const* label) {
        auto node = CCNode::create();
        box(node, 76.f, 34.f, {48, 52, 80}, 210, {0.f, 0.f});
        text(node, label, .4f, {0.f, 1.f});
        return node;
    }

    // How many ticks the button under the finger asks for, or 0.
    int hit(CCTouch* touch) {
        auto p = this->convertTouchToNodeSpace(touch);
        auto over = [p](CCNode* n) {
            return std::abs(p.x - n->getPositionX()) <= 38.f && std::abs(p.y - n->getPositionY()) <= 17.f;
        };
        return over(m_one) ? 1 : over(m_ten) ? 10 : 0;
    }

public:
    static StepButtons* create() {
        auto ret = new StepButtons();
        ret->init();
        ret->autorelease();
        ret->m_one = make("Step");
        ret->m_ten = make("x10");
        ret->addChild(ret->m_one);
        ret->addChild(ret->m_ten);
        ret->setTouchEnabled(true);
        ret->scheduleUpdate();
        return ret;
    }

    void update(float) override {
        auto pl = PlayLayer::get();
        bool show = pl && !pl->m_isPaused && flux::get("framestep") && !menuOpen;
        this->setVisible(show);
        if (!show) bot.steps = 0;
        // Top center stays clear of the platformer controls.
        auto size = CCDirector::sharedDirector()->getWinSize();
        m_one->setPosition({size.width / 2 - 42.f, size.height - 40.f});
        m_ten->setPosition({size.width / 2 + 42.f, size.height - 40.f});
    }

    void registerWithTouchDispatcher() override {
        CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this, -601, true);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!this->isVisible()) return false;
        m_held = this->hit(touch);
        return m_held > 0; // other touches reach the game as jumps
    }

    void ccTouchEnded(CCTouch* touch, CCEvent*) override {
        if (this->hit(touch) == m_held) bot.steps += m_held;
    }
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
};

class $modify(MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        auto overlay = OverlayManager::get();
        if (!overlay->getChildByID("button"_spr)) {
            auto button = FloatingButton::create();
            button->setID("button"_spr);
            overlay->addChild(button);
        }
        if (!overlay->getChildByID("steps"_spr)) {
            auto steps = StepButtons::create();
            steps->setID("steps"_spr);
            overlay->addChild(steps);
        }
        return true;
    }
};
