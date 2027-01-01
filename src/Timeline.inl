// Included by Menu.inl: a touch timeline that edits one saved macro.
class TimelinePopup : public Popup {
protected:
    asp::fs::Path m_path;
    flux::Macro m_macro;
    std::function<void()> m_saved;
    std::vector<flux::Macro::Press> m_presses;
    std::vector<std::vector<flux::Input>> m_undo, m_redo;
    CCDrawNode* m_canvas = nullptr;
    CCLabelBMFont* m_info = nullptr;
    int m_selected = 0;
    float m_from = 0.f, m_span = 960.f; // first visible tick and visible width
    CCPoint m_touch;
    float m_touchFrom = 0.f;
    bool m_onCanvas = false, m_dragged = false, m_dirty = false;

    enum Action { PREV, NEXT, ADD, ZOOM_OUT, ZOOM_IN, START_BACK, START_ON, SHORTER, LONGER, REMOVE, TRIM, UNDO, REDO, REVERT, SPLICE, EXPORT, SAVE };

    bool setupTimeline() {
        if (!Popup::init(440.f, 270.f)) return false;
        m_bgSprite->setVisible(false);
        box(m_mainLayer, 440.f, 270.f, flux::panel(), 255, {220.f, 135.f}, -2);
        text(m_mainLayer, "TIMELINE", .55f, {220.f, 252.f})->setColor(flux::accent());
        box(m_mainLayer, 400.f, 38.f, {255, 255, 255}, 14, {220.f, 209.f}, -1);
        box(m_mainLayer, 400.f, 38.f, {255, 255, 255}, 14, {220.f, 167.f}, -1);
        text(m_mainLayer, "P1", .25f, {30.f, 222.f})->setOpacity(150);
        text(m_mainLayer, "P2", .25f, {30.f, 180.f})->setOpacity(150);
        auto folder = TextInput::create(140.f, "Folder");
        folder->setCommonFilter(CommonFilter::Name);
        folder->setMaxCharCount(14);
        folder->setScale(.6f);
        folder->setPosition({372.f, 252.f});
        folder->setString(m_macro.folder);
        folder->setCallback([this](std::string const& value) {
            m_macro.folder = value;
            m_dirty = true;
        });
        m_mainLayer->addChild(folder, 1);
        m_canvas = CCDrawNode::create();
        m_mainLayer->addChild(m_canvas, 1);
        m_info = text(m_mainLayer, "", .3f, {220.f, 134.f});

        this->row({"< Press", "Press >", "Add", "Zoom -", "Zoom +"}, PREV, 104.f);
        this->row({"Start -", "Start +", "Shorter", "Longer", "Delete", "Trim"}, START_BACK, 66.f);
        this->row({"Undo", "Redo", "Revert", "Splice", "Export", "Save"}, UNDO, 28.f);
        this->refresh();
        return true;
    }

    void row(std::vector<char const*> names, int first, float y) {
        float width = 400.f / names.size();
        for (size_t i = 0; i < names.size(); ++i) {
            auto node = CCNode::create();
            node->setContentSize({width - 6.f, 30.f});
            box(node, width - 6.f, 30.f, {48, 52, 80}, 255, {(width - 6.f) / 2, 15.f});
            text(node, names[i], .33f, {(width - 6.f) / 2, 16.f});
            auto item = CCMenuItemSpriteExtra::create(node, this, menu_selector(TimelinePopup::onAction));
            item->setPosition({20.f + width * (i + .5f), y});
            item->setTag(first + static_cast<int>(i));
            m_buttonMenu->addChild(item);
        }
    }

    uint32_t startOf(int i) const { return m_macro.inputs[m_presses[i].down].tick; }
    uint32_t endOf(int i) const {
        int up = m_presses[i].up;
        return up >= 0 ? m_macro.inputs[up].tick : startOf(i) + static_cast<uint32_t>(m_span);
    }

    void refresh() {
        m_presses = m_macro.presses();
        m_selected = std::clamp(m_selected, 0, std::max(0, static_cast<int>(m_presses.size()) - 1));
        this->paint();
    }

    void paint() {
        m_canvas->clear();
        for (int i = 0; i < static_cast<int>(m_presses.size()); ++i) {
            auto const& in = m_macro.inputs[m_presses[i].down];
            float a = 20.f + (startOf(i) - m_from) / m_span * 400.f;
            float b = std::max(a + 2.f, 20.f + (endOf(i) - m_from) / m_span * 400.f);
            if (b < 20.f || a > 420.f) continue;
            a = std::max(a, 20.f);
            b = std::min(b, 420.f);
            float y = in.player1 ? 196.f : 154.f;
            ccColor3B color = in.button == 1 ? flux::accent()
                : in.button == 2 ? ccColor3B{255, 190, 40} : ccColor3B{255, 100, 170};
            if (i == m_selected) color = {255, 255, 255};
            auto fill = rgba(color);
            CCPoint v[] = {{a, y}, {b, y}, {b, y + 24.f}, {a, y + 24.f}};
            m_canvas->drawPolygon(v, 4, fill, 0.f, fill);
        }
        std::string info = "No presses";
        if (!m_presses.empty()) {
            auto const& in = m_macro.inputs[m_presses[m_selected].down];
            char const* keys[] = {"jump", "left", "right"};
            info = fmt::format("{}/{}  P{} {}  tick {}  {}", m_selected + 1, m_presses.size(),
                in.player1 ? 1 : 2, keys[in.button - 1], in.tick,
                m_presses[m_selected].up >= 0 ? fmt::format("held {}", endOf(m_selected) - in.tick) : std::string("held on"));
        }
        m_info->setString(info.c_str());
    }

    void reveal() {
        if (m_presses.empty()) return;
        float at = static_cast<float>(startOf(m_selected));
        if (at < m_from || at > m_from + m_span * .9f) m_from = std::max(0.f, at - m_span * .3f);
    }

    void remember() {
        m_undo.push_back(m_macro.inputs);
        if (m_undo.size() > 50) m_undo.erase(m_undo.begin());
        m_redo.clear();
        m_dirty = true;
    }

    void edit(int dStart, int dEnd) {
        if (m_presses.empty()) return;
        auto copy = m_macro;
        int moved = copy.shift(m_presses[m_selected].down, dStart, dEnd);
        if (moved < 0) return notify("FLUX: that would overlap another press");
        this->remember();
        m_macro = std::move(copy);
        m_presses = m_macro.presses();
        for (int i = 0; i < static_cast<int>(m_presses.size()); ++i) {
            if (static_cast<int>(m_presses[i].down) == moved) m_selected = i;
        }
        this->refresh();
    }

    // A short P1 jump in the middle of the view.
    void add() {
        auto copy = m_macro;
        auto middle = static_cast<uint32_t>(m_from + m_span / 2);
        int added = copy.insert(middle, middle + 12, 1, true);
        if (added < 0) return notify("FLUX: a press is already there");
        this->remember();
        m_macro = std::move(copy);
        m_presses = m_macro.presses();
        for (int i = 0; i < static_cast<int>(m_presses.size()); ++i) {
            if (static_cast<int>(m_presses[i].down) == added) m_selected = i;
        }
        this->refresh();
    }

    void step(std::vector<std::vector<flux::Input>>& from, std::vector<std::vector<flux::Input>>& to) {
        if (from.empty()) return;
        to.push_back(m_macro.inputs);
        m_macro.inputs = std::move(from.back());
        from.pop_back();
        m_dirty = true;
        this->refresh();
    }

    void revert() {
        auto content = file::readString(m_path.string() + ".orig");
        if (content.isErr()) return notify("FLUX: nothing saved to revert to");
        auto original = flux::Macro::parse(content.unwrap());
        if (!original) return notify("FLUX: the backup is damaged");
        this->remember();
        m_macro.inputs = original->inputs;
        m_macro.path = original->path;
        this->refresh();
    }

    // From the selected press on, take the macro in the selected slot.
    void splice() {
        auto pl = PlayLayer::get();
        if (!pl || m_presses.empty()) return notify("FLUX: open a level and select a press");
        auto other = readSlot(pl, flux::get("slot"));
        if (!other) return notify("FLUX: the selected slot is empty");
        this->remember();
        m_macro.splice(*other, startOf(m_selected));
        this->refresh();
        notify("FLUX: spliced with the slot macro, Save to keep it");
    }

    void exportReplay() {
        std::string base = m_path.string();
        base.resize(base.size() - 5); // drop ".flux"
        auto data = flux::toGdr(m_macro);
        if (!data || file::writeBinary(base + ".gdr2", *data).isErr()) return notify("FLUX: export FAILED");
        (void)file::writeStringSafe(base + ".gdr2.done", "1"); // don't import our own export
        FLAlertLayer::create("FLUX", "Exported to " + base + ".gdr2", "OK")->show();
    }

    // Keeps the very first version next to the macro before overwriting it.
    void save() {
        auto backup = m_path.string() + ".orig";
        if (file::readString(backup).isErr()) {
            auto old = file::readString(m_path);
            if (old.isErr() || file::writeStringSafe(backup, old.unwrap()).isErr()) {
                return notify("FLUX: backup failed, not saved");
            }
        }
        if (file::writeStringSafe(m_path, m_macro.serialize()).isErr()) return notify("FLUX: save FAILED");
        m_dirty = false;
        notify("FLUX: macro saved");
        if (m_saved) m_saved();
    }

    void onAction(CCObject* sender) {
        switch (sender->getTag()) {
            case PREV: case NEXT:
                if (m_presses.empty()) return;
                m_selected = std::clamp(m_selected + (sender->getTag() == NEXT ? 1 : -1), 0, static_cast<int>(m_presses.size()) - 1);
                this->reveal();
                break;
            case ZOOM_OUT: case ZOOM_IN: {
                float middle = m_from + m_span / 2;
                m_span = std::clamp(m_span * (sender->getTag() == ZOOM_IN ? .5f : 2.f), 60.f, 30720.f);
                m_from = std::max(0.f, middle - m_span / 2);
                break;
            }
            case ADD: return this->add();
            case START_BACK: return this->edit(-1, 0);
            case START_ON: return this->edit(1, 0);
            case SHORTER: return this->edit(0, -1);
            case LONGER: return this->edit(0, 1);
            case REMOVE:
                if (m_presses.empty()) return;
                this->remember();
                m_macro.erase(m_presses[m_selected].down);
                return this->refresh();
            case TRIM: // cut everything from the selected press onwards
                if (m_presses.empty()) return;
                this->remember();
                m_macro.rewind(startOf(m_selected));
                return this->refresh();
            case UNDO: return this->step(m_undo, m_redo);
            case REDO: return this->step(m_redo, m_undo);
            case REVERT: return this->revert();
            case SPLICE: return this->splice();
            case EXPORT: return this->exportReplay();
            case SAVE: return this->save();
        }
        this->paint();
    }

    // Buttons take their own touches first; the rest scroll or select on the lanes.
    bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
        m_touch = m_mainLayer->convertTouchToNodeSpace(touch);
        m_onCanvas = m_touch.y >= 148.f && m_touch.y <= 228.f;
        m_touchFrom = m_from;
        m_dragged = false;
        return Popup::ccTouchBegan(touch, event);
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_onCanvas) return;
        float dx = m_mainLayer->convertTouchToNodeSpace(touch).x - m_touch.x;
        if (std::abs(dx) > 6.f) m_dragged = true;
        if (!m_dragged) return;
        m_from = std::max(0.f, m_touchFrom - dx / 400.f * m_span);
        this->paint();
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        if (!m_onCanvas || m_dragged) return;
        bool player1 = m_touch.y > 188.f;
        float tick = m_from + (m_touch.x - 20.f) / 400.f * m_span;
        float best = m_span / 25.f; // finger-sized tolerance
        for (int i = 0; i < static_cast<int>(m_presses.size()); ++i) {
            if (m_macro.inputs[m_presses[i].down].player1 != player1) continue;
            float away = std::max({0.f, startOf(i) - tick, tick - endOf(i)});
            if (away <= best) {
                best = away;
                m_selected = i;
            }
        }
        this->paint();
    }

    void onClose(CCObject* sender) override {
        if (!m_dirty) return Popup::onClose(sender);
        createQuickPopup("FLUX", "Discard your unsaved edits?", "Keep", "Discard",
            [self = Ref<TimelinePopup>(this)](FLAlertLayer*, bool yes) {
                if (!yes) return;
                self->m_dirty = false;
                self->onClose(nullptr);
            });
    }

public:
    static TimelinePopup* create(asp::fs::Path path, flux::Macro macro, std::function<void()> saved) {
        auto ret = new TimelinePopup();
        ret->m_path = std::move(path);
        ret->m_macro = std::move(macro);
        ret->m_saved = std::move(saved);
        if (ret->setupTimeline()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};
