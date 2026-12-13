#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <fmt/format.h>
#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace geode::prelude;

struct LevelPreset {
    const char* name;
    int blockId;     // реальный цельный блок из GD (не нарезка из 211)
    int edgeTopId;   // верхняя полоса/кромка
    ccColor3B base;  // основной цвет (канал 1)
    ccColor3B det;   // детали / контур (канал 2)
    ccColor3B trim;  // верхний акцент (канал 3)
};

static const std::vector<LevelPreset> PRESETS = {
    {"Bloodbath",      5, 503, {26, 4, 6},    {220, 22, 24},  {255, 95, 65}},
    {"Tidal Wave",     7, 503, {44, 138, 176},{232, 132, 172},{235, 250, 255}},
    {"ReTraY",         5, 503, {36, 74, 146}, {122, 200, 255},{245, 252, 255}},
    {"Sonar",          7, 503, {20, 32, 48},  {68, 238, 198}, {210, 255, 245}},
    {"Slaughterhouse", 5, 503, {16, 2, 4},    {190, 0, 18},   {255, 64, 64}},
    {"Limbo",          7, 503, {30, 18, 46},  {238, 182, 62}, {255, 240, 175}},
    {"Acheron",        5, 503, {24, 24, 28},  {158, 162, 174},{235, 238, 245}},
    {"Nine Circles",   7, 503, {14, 14, 34},  {255, 58, 142}, {120, 248, 255}},
};

static void setChannel(LevelEditorLayer* layer, int channel, ccColor3B col) {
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
            FLAlertLayer::create("Preset Deco", "Сначала выдели блоки или объекты.", "OK")->show();
            return;
        }

        auto menu = CCMenu::create();
        for (size_t i = 0; i < PRESETS.size(); ++i) {
            auto spr = ButtonSprite::create(PRESETS[i].name, "bigFont.fnt", "GJ_button_04.png", 0.42f);
            auto item = CCMenuItemSpriteExtra::create(
                spr, this, menu_selector(PresetEditorUI::onPickPreset)
            );
            item->setTag(static_cast<int>(i));
            float col = (i % 2 == 0) ? -92.f : 92.f;
            float row = 44.f - static_cast<float>(i / 2) * 32.f;
            item->setPosition({col, row});
            menu->addChild(item);
        }

        auto popup = FLAlertLayer::create("Preset Deco", "\n\n\n\n\n\n", "Закрыть");
        auto win = CCDirector::sharedDirector()->getWinSize();
        menu->setPosition({win.width / 2.f, win.height / 2.f + 2.f});
        popup->m_mainLayer->addChild(menu, 10);
        m_fields->activePopup = popup;
        popup->show();
    }

    void onPickPreset(CCObject* sender) {
        int idx = sender->getTag();
        if (idx < 0 || idx >= static_cast<int>(PRESETS.size())) return;

        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) return;

        auto const& p = PRESETS[idx];
        // Фон (1000) и землю (1001) не трогаем — пользователь задаёт их сам
        setChannel(m_editorLayer, 1, p.base);
        setChannel(m_editorLayer, 2, p.det);
        setChannel(m_editorLayer, 3, p.trim);

        constexpr float GRID = 30.f;
        std::set<std::pair<int, int>> occupied;
        std::vector<GameObject*> solids;
        std::vector<GameObject*> others;

        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            if (obj->m_objectType == GameObjectType::Solid) {
                auto pos = obj->getPosition();
                int gx = static_cast<int>(std::lround((pos.x - 15.f) / GRID));
                int gy = static_cast<int>(std::lround((pos.y - 15.f) / GRID));
                occupied.insert({gx, gy});
                solids.push_back(obj);
            } else {
                others.push_back(obj);
            }
        }

        std::string out;

        // Цельные стандартные блоки GD с сохранением точной позиции и хитбокса
        for (auto* obj : solids) {
            auto pos = obj->getPosition();
            int gx = static_cast<int>(std::lround((pos.x - 15.f) / GRID));
            int gy = static_cast<int>(std::lround((pos.y - 15.f) / GRID));
            bool hasUp = occupied.count({gx, gy + 1}) > 0;

            out += fmt::format(
                "1,{},2,{},3,{},21,1,22,2,24,0;",
                p.blockId, pos.x, pos.y
            );
            if (!hasUp) {
                out += fmt::format(
                    "1,{},2,{},3,{},21,3,24,2;",
                    p.edgeTopId, pos.x, pos.y + 12.f
                );
            }
        }

        // Склоны, шипы, орбы и порталы остаются собой без ромбов и сдвига масштаба
        for (auto* obj : others) {
            auto pos = obj->getPosition();
            int id = obj->m_objectID;
            int fx = obj->isFlipX() ? 1 : 0;
            int fy = obj->isFlipY() ? 1 : 0;
            float rot = obj->getRotation();
            float sx = obj->getScaleX();
            float sy = obj->getScaleY();
            int mainCol = (obj->m_objectType == GameObjectType::Hazard) ? 2 : 1;
            int detailCol = (obj->m_objectType == GameObjectType::Hazard) ? 3 : 2;

            out += fmt::format(
                "1,{},2,{},3,{},4,{},5,{},6,{},21,{},22,{},24,1,128,{},129,{};",
                id, pos.x, pos.y, fx, fy, rot, mainCol, detailCol, sx, sy
            );
        }

        for (auto* obj : solids) {
            m_editorLayer->removeObject(obj, false);
        }
        for (auto* obj : others) {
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
