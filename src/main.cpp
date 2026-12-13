#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <fmt/format.h>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace geode::prelude;

struct StylePalette {
    const char* name;
    ccColor3B c1; // заливка блока
    ccColor3B c2; // рамка по краям
    ccColor3B c3; // верхняя полоса / блик
    ccColor3B c4; // внутренний узор
};

static const std::vector<StylePalette> STYLES = {
    {
        "Bloodbath Hell",
        {22, 4, 6},
        {210, 20, 20},
        {255, 80, 50},
        {110, 10, 18}
    },
    {
        "Tidal Wave Beach",
        {58, 152, 184},
        {224, 134, 166},
        {235, 250, 255},
        {98, 198, 214}
    },
    {
        "ReTraY Clean",
        {38, 66, 128},
        {122, 194, 255},
        {240, 250, 255},
        {68, 118, 205}
    },
    {
        "Sonar Grid",
        {22, 28, 42},
        {74, 232, 198},
        {190, 255, 242},
        {38, 110, 122}
    }
};

static uint32_t cellHash(int gx, int gy) {
    uint32_t h = static_cast<uint32_t>(gx * 374761393 + gy * 668265263);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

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
            FLAlertLayer::create("Auto Deco", "Сначала выдели блоки структуры.", "OK")->show();
            return;
        }

        auto menu = CCMenu::create();
        for (size_t i = 0; i < STYLES.size(); ++i) {
            auto spr = ButtonSprite::create(STYLES[i].name, "bigFont.fnt", "GJ_button_04.png", 0.55f);
            auto item = CCMenuItemSpriteExtra::create(
                spr, this, menu_selector(PresetEditorUI::onPickPreset)
            );
            item->setTag(static_cast<int>(i));
            menu->addChild(item);
        }
        menu->alignItemsVerticallyWithPadding(8.f);

        auto popup = FLAlertLayer::create("Auto Deco Style", "\n\n\n\n\n\n\n", "Закрыть");
        menu->setPosition(CCDirector::sharedDirector()->getWinSize() / 2);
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
        applyChannelColor(m_editorLayer, 1, st.c1);
        applyChannelColor(m_editorLayer, 2, st.c2);
        applyChannelColor(m_editorLayer, 3, st.c3);
        applyChannelColor(m_editorLayer, 4, st.c4);

        constexpr float GRID = 30.f;
        std::set<std::pair<int, int>> occupied;
        std::vector<GameObject*> solidBlocks;

        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            if (obj->m_objectType == GameObjectType::Solid) {
                auto p = obj->getPosition();
                int gx = static_cast<int>(std::lround((p.x - 15.f) / GRID));
                int gy = static_cast<int>(std::lround((p.y - 15.f) / GRID));
                occupied.insert({gx, gy});
                solidBlocks.push_back(obj);
            }
        }

        std::string out;
        for (auto* obj : solidBlocks) {
            auto pos = obj->getPosition();
            int gx = static_cast<int>(std::lround((pos.x - 15.f) / GRID));
            int gy = static_cast<int>(std::lround((pos.y - 15.f) / GRID));

            bool hasUp = occupied.count({gx, gy + 1}) > 0;
            bool hasDown = occupied.count({gx, gy - 1}) > 0;
            bool hasLeft = occupied.count({gx - 1, gy}) > 0;
            bool hasRight = occupied.count({gx + 1, gy}) > 0;
            uint32_t h = cellHash(gx, gy);

            // Твёрдая основа (ID 1) ровно в той же клетке, чтобы игрок не проваливался
            out += fmt::format(
                "1,1,2,{},3,{},21,1,24,-3;",
                pos.x, pos.y
            );

            // Сплошная цветная заливка (ID 211 — мирный декоративный квадрат)
            out += fmt::format(
                "1,211,2,{},3,{},21,1,24,-2;",
                pos.x, pos.y
            );

            // Внутренняя геометрия из полос ID 211 с чередованием по сетке
            if ((h & 1u) == 0u) {
                out += fmt::format(
                    "1,211,2,{},3,{},21,4,24,-1,128,0.65,129,0.22;",
                    pos.x, pos.y
                );
            } else {
                out += fmt::format(
                    "1,211,2,{},3,{},21,4,24,-1,128,0.22,129,0.65;",
                    pos.x, pos.y
                );
            }

            // Верхняя кромка и блик только там, где сверху пусто
            if (!hasUp) {
                out += fmt::format(
                    "1,211,2,{},3,{},21,2,24,1,128,1.0,129,0.16;",
                    pos.x, pos.y + 12.6f
                );
                out += fmt::format(
                    "1,211,2,{},3,{},21,3,24,2,128,0.88,129,0.06;",
                    pos.x, pos.y + 10.2f
                );
            }

            // Нижняя, левая и правая рамки только по внешним краям конструкции
            if (!hasDown) {
                out += fmt::format(
                    "1,211,2,{},3,{},21,2,24,1,128,1.0,129,0.14;",
                    pos.x, pos.y - 12.9f
                );
            }
            if (!hasLeft) {
                out += fmt::format(
                    "1,211,2,{},3,{},21,2,24,1,128,0.14,129,1.0;",
                    pos.x - 12.9f, pos.y
                );
            }
            if (!hasRight) {
                out += fmt::format(
                    "1,211,2,{},3,{},21,2,24,1,128,0.14,129,1.0;",
                    pos.x + 12.9f, pos.y
                );
            }
        }

        // Удаляем старые выделенные блоки перед вставкой новых на их же место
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
