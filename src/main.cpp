#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <cmath>
#include <random>
#include <set>

using namespace geode::prelude;

// Y в строке уровня на 90 меньше, чем позиция объекта в редакторе (высота земли)
constexpr float GROUND = 90.f;
constexpr float GRID = 30.f;

using Cell = std::pair<int, int>;

static int setting(char const* key) {
    return static_cast<int>(Mod::get()->getSettingValue<int64_t>(key));
}

static Cell cellOf(float x, float y) {
    return { static_cast<int>(std::floor(x / GRID)),
             static_cast<int>(std::floor((y - GROUND) / GRID)) };
}

class $modify(AutoDecorUI, EditorUI) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;

        auto menu = this->getChildByID("undo-menu");
        if (!menu) return true;

        auto sprite = ButtonSprite::create("Deco");
        sprite->setScale(.5f);
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(AutoDecorUI::onDecorate)
        );
        button->setID("decorate-button"_spr);
        menu->addChild(button);
        menu->updateLayout();
        return true;
    }

    void onDecorate(CCObject*) {
        bool hasSelection = this->getSelectedObjects()->count() > 0;
        createQuickPopup(
            "Auto Decor",
            hasSelection ? "Украсить выбранные блоки?" : "Украсить <cy>весь уровень</c>?",
            "Отмена", "Да",
            [this](auto, bool yes) {
                if (yes) this->decorate();
            }
        );
    }

    void decorate() {
        // клетки, где уже что-то стоит: туда декор не ставим
        std::set<Cell> occupied;
        for (auto obj : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
            CCRect r = obj->getObjectRect();
            auto from = cellOf(r.getMinX() + 1.f, r.getMinY() + 1.f);
            auto to = cellOf(r.getMaxX() - 1.f, r.getMaxY() - 1.f);
            for (int x = from.first; x <= to.first; ++x)
                for (int y = from.second; y <= to.second; ++y)
                    occupied.insert({ x, y });
            occupied.insert(cellOf(obj->getPositionX(), obj->getPositionY()));
        }

        auto selected = this->getSelectedObjects();
        auto targets = selected->count() > 0 ? selected : m_editorLayer->m_objects;

        std::mt19937 rng(std::random_device{}());
        std::uniform_int_distribution<int> percent(0, 99);
        std::uniform_int_distribution<int> variant(0, setting("top-count") - 1);

        std::string result;
        int count = 0;

        auto add = [&](int id, float x, float y) {
            // 24,3 = Z-слой B1
            result += fmt::format(
                "1,{},2,{},3,{},20,{},24,3;",
                id, x, y - GROUND, setting("editor-layer")
            );
            ++count;
        };

        for (auto obj : CCArrayExt<GameObject*>(targets)) {
            if (obj->m_objectType != GameObjectType::Solid) continue;

            CCRect r = obj->getObjectRect();
            float x = obj->getPositionX();
            float above = r.getMaxY() + GRID / 2;
            float below = r.getMinY() - GRID / 2;

            auto top = cellOf(x, above);
            if (!occupied.contains(top) && percent(rng) < setting("top-chance")) {
                add(setting("top-id") + variant(rng), x, above + setting("top-offset"));
                occupied.insert(top);
            }

            auto bottom = cellOf(x, below);
            if (bottom.second >= 0 && !occupied.contains(bottom)
                && percent(rng) < setting("bottom-chance")) {
                add(setting("bottom-id"), x, below + setting("bottom-offset"));
                occupied.insert(bottom);
            }
        }

        if (count == 0) {
            Notification::create("Нет свободных мест для декора", NotificationIcon::Info)->show();
            return;
        }

        // noUndo = false: всё отменяется обычной кнопкой Undo
        this->pasteObjects(result, false, false);
        this->updateButtons();

        Notification::create(
            fmt::format("Добавлено объектов: {}", count), NotificationIcon::Success
        )->show();
    }
};
