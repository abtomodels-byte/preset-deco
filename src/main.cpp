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
    ccColor3B c1; // ровная заливка блока
    ccColor3B c2; // яркая рамка и заливка шипов
    ccColor3B c3; // блик и обводка шипов
    ccColor3B c4; // спокойная внутренняя панель и тень
    ccColor3B c5; // тёмный внешний контур
};

static const std::vector<StylePalette> STYLES = {
    {
        "Bloodbath",
        {34, 8, 12},
        {225, 28, 32},
        {255, 130, 90},
        {64, 14, 20},
        {14, 4, 6}
    },
    {
        "Tidal Wave",
        {46, 138, 174},
        {232, 132, 172},
        {240, 252, 255},
        {28, 92, 128},
        {14, 34, 56}
    },
    {
        "ReTraY",
        {36, 72, 142},
        {118, 198, 255},
        {245, 252, 255},
        {24, 48, 102},
        {12, 20, 44}
    },
    {
        "Sonar",
        {20, 32, 48},
        {68, 238, 198},
        {210, 255, 245},
        {34, 88, 106},
        {8, 12, 20}
    },
    {
        "Slaughterhouse",
        {26, 5, 8},
        {205, 14, 28},
        {255, 84, 84},
        {58, 10, 16},
        {10, 2, 4}
    },
    {
        "Limbo",
        {30, 18, 46},
        {238, 182, 62},
        {255, 240, 175},
        {62, 34, 96},
        {12, 6, 20}
    },
    {
        "Acheron",
        {28, 28, 34},
        {158, 162, 174},
        {235, 238, 245},
        {52, 54, 62},
        {10, 10, 12}
    },
    {
        "Nine Circles",
        {18, 18, 40},
        {255, 58, 142},
        {120, 248, 255},
        {48, 22, 88},
        {8, 6, 16}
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

        // Ровные цельные панели без плюсиков, ромбов и объектов в небе
        for (auto* obj : solidBlocks) {
            auto pos = obj->getPosition();
            int gx = static_cast<int>(std::lround((pos.x - 15.f) / GRID));
            int gy = static_cast<int>(std::lround((pos.y - 15.f) / GRID));

            bool hasUp = occupied.count({gx, gy + 1}) > 0;
            bool hasDown = occupied.count({gx, gy - 1}) > 0;
            bool hasLeft = occupied.count({gx - 1, gy}) > 0;
            bool hasRight = occupied.count({gx + 1, gy}) > 0;

            out += fmt::format("1,1,2,{},3,{},21,5,24,-4;", pos.x, pos.y);
            out += fmt::format("1,211,2,{},3,{},21,1,24,-2;", pos.x, pos.y);
            out += fmt::format(
                "1,211,2,{},3,{},21,4,24,-1,128,0.84,129,0.84;",
                pos.x, pos.y
            );
            out += fmt::format(
                "1,211,2,{},3,{},21,1,24,0,128,0.72,129,0.72;",
                pos.x, pos.y
            );
            out += fmt::format(
                "1,211,2,{},3,{},21,4,24,1,128,0.72,129,0.22;",
                pos.x, pos.y - 7.5f
            );

            if (!hasUp) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,1.0,129,0.18;", pos.x, pos.y + 12.3f);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,1.0,129,0.10;", pos.x, pos.y + 12.6f);
                out += fmt::format("1,211,2,{},3,{},21,3,24,4,128,0.92,129,0.04;", pos.x, pos.y + 13.1f);
            }
            if (!hasDown) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,1.0,129,0.15;", pos.x, pos.y - 12.8f);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,1.0,129,0.07;", pos.x, pos.y - 12.8f);
            }
            if (!hasLeft) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,0.15,129,1.0;", pos.x - 12.8f, pos.y);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,0.07,129,1.0;", pos.x - 12.8f, pos.y);
            }
            if (!hasRight) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,0.15,129,1.0;", pos.x + 12.8f, pos.y);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,0.07,129,1.0;", pos.x + 12.8f, pos.y);
            }
        }

        // Шипы: яркая заливка (2) и светлая обводка (3); склоны и остальное: 1 и 2
        for (auto* obj : otherObjects) {
            auto pos = obj->getPosition();
            int id = obj->m_objectID;
            int flipX = obj->isFlipX() ? 1 : 0;
            int flipY = obj->isFlipY() ? 1 : 0;
            float rot = obj->getRotation();
            float sx = obj->getScaleX();
            float sy = obj->getScaleY();
            bool isHazard = (obj->m_objectType == GameObjectType::Hazard);
            int cMain = isHazard ? 2 : 1;
            int cDetail = isHazard ? 3 : 2;

            out += fmt::format(
                "1,{},2,{},3,{},4,{},5,{},6,{},21,{},22,{},24,2,128,{},129,{};",
                id, pos.x, pos.y, flipX, flipY, rot, cMain, cDetail, sx, sy
            );
        }

        for (auto* obj : solidBlocks) {
            m_editorLayer->removeObject(obj, false);
        }
        for (auto* obj : otherObjects) {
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
