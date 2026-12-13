#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <fmt/format.h>
#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace geode::prelude;

struct StylePalette {
    const char* name;
    ccColor3B c1; // основная заливка блоков
    ccColor3B c2; // яркая рамка / акцент
    ccColor3B c3; // блик / обводка шипов
    ccColor3B c4; // глубина / тень внутри блока
    ccColor3B c5; // тёмный внешний контур
};

static const std::vector<StylePalette> STYLES = {
    {
        "Bloodbath",
        {42, 8, 12},
        {230, 32, 36},
        {255, 165, 130},
        {22, 4, 7},
        {12, 2, 4}
    },
    {
        "Tidal Wave",
        {52, 152, 190},
        {238, 138, 178},
        {242, 252, 255},
        {28, 96, 134},
        {14, 34, 56}
    },
    {
        "ReTraY",
        {42, 84, 162},
        {128, 206, 255},
        {245, 252, 255},
        {22, 48, 102},
        {12, 20, 44}
    },
    {
        "Sonar",
        {24, 42, 62},
        {72, 240, 202},
        {215, 255, 246},
        {14, 24, 38},
        {8, 12, 20}
    },
    {
        "Slaughterhouse",
        {32, 6, 10},
        {215, 18, 32},
        {255, 110, 110},
        {16, 3, 6},
        {8, 2, 4}
    },
    {
        "Limbo",
        {38, 22, 58},
        {242, 188, 68},
        {255, 244, 190},
        {20, 12, 34},
        {10, 6, 18}
    },
    {
        "Acheron",
        {36, 36, 44},
        {168, 172, 184},
        {240, 242, 248},
        {18, 18, 24},
        {8, 8, 10}
    },
    {
        "Nine Circles",
        {24, 22, 54},
        {255, 64, 148},
        {130, 250, 255},
        {12, 10, 30},
        {6, 4, 14}
    }
};

static void applyChannelColor(LevelEditorLayer* layer, int channel, ccColor3B col) {
    if (!layer || !layer->m_levelSettings || !layer->m_levelSettings->m_effectManager) return;
    if (auto* act = layer->m_levelSettings->m_effectManager->getColorAction(channel)) {
        act->m_fromColor = col;
        act->m_toColor = col;
        act->m_color = col;
        act->m_fromOpacity = 1.f;
        act->m_toOpacity = 1.f;
    }
}

class $modify(PresetEditorUI, EditorUI) {
    struct Fields {
        FLAlertLayer* activePopup = nullptr;
    };

    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto spr = ButtonSprite::create("Deco", "goldFont.fnt", "GJ_button_01.png", 0.7f);
        auto btn = CCMenuItemSpriteExtra::create(
            spr, this, menu_selector(PresetEditorUI::onOpenPresets)
        );
        btn->setID("preset-deco-btn"_spr);

        if (auto menu = this->getChildByID("editor-buttons-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        }
        return true;
    }

    void onOpenPresets(CCObject*) {
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("Auto Deco", "Сначала выдели объекты уровня.", "OK")->show();
            return;
        }

        auto menu = CCMenu::create();
        for (size_t i = 0; i < STYLES.size(); ++i) {
            auto spr = ButtonSprite::create(STYLES[i].name, "bigFont.fnt", "GJ_button_04.png", 0.42f);
            auto item = CCMenuItemSpriteExtra::create(
                spr, this, menu_selector(PresetEditorUI::onPickPreset)
            );
            item->setTag(static_cast<int>(i));
            float col = (i % 2 == 0) ? -92.f : 92.f;
            float row = 44.f - static_cast<float>(i / 2) * 32.f;
            item->setPosition({col, row});
            menu->addChild(item);
        }

        auto popup = FLAlertLayer::create("Auto Deco", "\n\n\n\n\n\n", "Закрыть");
        auto win = CCDirector::sharedDirector()->getWinSize();
        menu->setPosition({win.width / 2.f, win.height / 2.f + 2.f});
        popup->m_mainLayer->addChild(menu, 10);
        m_fields->activePopup = popup;
        popup->show();
    }

    void onPickPreset(CCObject* sender) {
        int idx = sender->getTag();
        if (idx < 0 || idx >= static_cast<int>(STYLES.size())) return;

        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) return;

        auto const& st = STYLES[idx];
        // Фон (1000) и землю (1001) не трогаем
        applyChannelColor(m_editorLayer, 1, st.c1);
        applyChannelColor(m_editorLayer, 2, st.c2);
        applyChannelColor(m_editorLayer, 3, st.c3);
        applyChannelColor(m_editorLayer, 4, st.c4);
        applyChannelColor(m_editorLayer, 5, st.c5);

        constexpr float GRID = 30.f;
        std::set<std::pair<int, int>> occupied;
        std::vector<GameObject*> solidBlocks;
        std::vector<GameObject*> otherObjects;

        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            auto p = obj->getPosition();
            int gx = static_cast<int>(std::lround((p.x - 15.f) / GRID));
            int gy = static_cast<int>(std::lround((p.y - 15.f) / GRID));

            if (obj->m_objectType == GameObjectType::Solid) {
                occupied.insert({gx, gy});
                solidBlocks.push_back(obj);
            } else {
                if (obj->m_objectType == GameObjectType::Slope) {
                    occupied.insert({gx, gy});
                }
                otherObjects.push_back(obj);
            }
        }

        std::string out;

        // Цельная связная структура (соседние блоки сливаются без сетки квадратиков)
        for (auto* obj : solidBlocks) {
            auto pos = obj->getPosition();
            int gx = static_cast<int>(std::lround((pos.x - 15.f) / GRID));
            int gy = static_cast<int>(std::lround((pos.y - 15.f) / GRID));

            bool hasUp = occupied.count({gx, gy + 1}) > 0;
            bool hasDown = occupied.count({gx, gy - 1}) > 0;
            bool hasLeft = occupied.count({gx - 1, gy}) > 0;
            bool hasRight = occupied.count({gx + 1, gy}) > 0;

            // Твёрдый хитбокс + бесшовная заливка на всю клетку
            out += fmt::format("1,1,2,{},3,{},21,5,24,-4;", pos.x, pos.y);
            out += fmt::format("1,211,2,{},3,{},21,1,24,-2,128,1.02,129,1.02;", pos.x, pos.y);

            // Плавный вертикальный перепад: светлее к верху, глубже к низу
            if (hasUp) {
                out += fmt::format(
                    "1,211,2,{},3,{},21,4,24,-1,128,1.02,129,1.02,35,0.52;",
                    pos.x, pos.y
                );
            } else {
                out += fmt::format(
                    "1,211,2,{},3,{},21,3,24,-1,128,1.02,129,0.28,35,0.16;",
                    pos.x, pos.y + 8.f
                );
                out += fmt::format(
                    "1,211,2,{},3,{},21,4,24,-1,128,1.02,129,0.38,35,0.38;",
                    pos.x, pos.y - 9.f
                );
            }

            // Тонкая декоративная полоса вдоль платформы (только горизонтальный ритм, без клеточек)
            out += fmt::format(
                "1,211,2,{},3,{},21,2,24,0,128,1.02,129,0.06,35,0.45;",
                pos.x, pos.y - 2.f
            );

            // Двойная внешняя обводка строго по открытым краям всей фигуры
            if (!hasUp) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,1.02,129,0.18;", pos.x, pos.y + 12.3f);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,1.02,129,0.10;", pos.x, pos.y + 12.6f);
                out += fmt::format("1,211,2,{},3,{},21,3,24,4,128,1.02,129,0.045;", pos.x, pos.y + 13.2f);
            }
            if (!hasDown) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,1.02,129,0.16;", pos.x, pos.y - 12.8f);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,1.02,129,0.08;", pos.x, pos.y - 12.8f);
            }
            if (!hasLeft) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,0.16,129,1.02;", pos.x - 12.8f, pos.y);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,0.08,129,1.02;", pos.x - 12.8f, pos.y);
            }
            if (!hasRight) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,0.16,129,1.02;", pos.x + 12.8f, pos.y);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,0.08,129,1.02;", pos.x + 12.8f, pos.y);
            }
        }

        // Остальные объекты (склоны, шипы, орбы): не пересоздаём строкой, чтобы не терялись
        // их свойства и не улетали/чернели — красим напрямую на месте через setColor
        for (auto* obj : otherObjects) {
            bool isHazard = (obj->m_objectType == GameObjectType::Hazard);
            if (obj->m_baseColor) {
                obj->m_baseColor->m_colorID = isHazard ? 2 : 1;
            }
            if (obj->m_detailColor) {
                obj->m_detailColor->m_colorID = isHazard ? 3 : 2;
            }
            obj->setColor(isHazard ? st.c2 : st.c1);
        }

        for (auto* obj : solidBlocks) {
            m_editorLayer->removeObject(obj, false);
        }
        this->deselectAll();

        if (!out.empty()) {
            m_editorLayer->createObjectsFromString(out, false, false);
        }

        if (m_fields->activePopup) {
            m_fields->activePopup->removeFromParentAndCleanup(true);
            m_fields->activePopup = nullptr;
        }
    }
};
