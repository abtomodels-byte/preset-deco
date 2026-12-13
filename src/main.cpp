#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <fmt/format.h>
#include <vector>

using namespace geode::prelude;

struct DecoPiece {
    int id;
    float dx;
    float dy;
    int color;
    int zLayer;
};

struct DecoPreset {
    const char* name;
    std::vector<DecoPiece> pieces;
};

static const std::vector<DecoPreset> PRESETS = {
    {
        "Bloodbath Hell",
        {
            {211, 0.f, 0.f, 1, -1},
            {5, 0.f, 0.f, 2, 1},
            {1011, 0.f, 0.f, 2, 2},
        }
    },
    {
        "Tidal Wave Beach",
        {
            {211, 0.f, 0.f, 3, -1},
            {7, 0.f, 0.f, 4, 1},
            {503, 0.f, 12.f, 4, 2},
            {1011, 0.f, 0.f, 3, 2},
        }
    },
    {
        "ReTraY Clean",
        {
            {211, 0.f, 0.f, 1, -1},
            {5, 0.f, 0.f, 2, 1},
            {503, 0.f, 12.f, 3, 2},
        }
    },
    {
        "Sonar Grid",
        {
            {211, 0.f, 0.f, 1, -1},
            {7, 0.f, 0.f, 2, 1},
            {18, 0.f, 0.f, 3, 2},
        }
    }
};

class $modify(PresetEditorUI, EditorUI) {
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
            FLAlertLayer::create("Preset Deco", "Сначала выдели блоки в редакторе.", "OK")->show();
            return;
        }

        auto menu = CCMenu::create();
        for (size_t i = 0; i < PRESETS.size(); ++i) {
            auto spr = ButtonSprite::create(PRESETS[i].name, "bigFont.fnt", "GJ_button_04.png", 0.55f);
            auto item = CCMenuItemSpriteExtra::create(
                spr, this, menu_selector(PresetEditorUI::onPickPreset)
            );
            item->setTag(static_cast<int>(i));
            menu->addChild(item);
        }
        menu->alignItemsVerticallyWithPadding(8.f);

        auto popup = FLAlertLayer::create("Выбери стиль", "\n\n\n\n\n\n\n", "Закрыть");
        menu->setPosition(CCDirector::sharedDirector()->getWinSize() / 2);
        popup->m_mainLayer->addChild(menu, 10);
        popup->show();
    }

    void onPickPreset(CCObject* sender) {
        int idx = sender->getTag();
        if (idx < 0 || idx >= static_cast<int>(PRESETS.size())) return;

        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) return;

        std::string objString;
        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            auto pos = obj->getPosition();
            for (auto const& p : PRESETS[idx].pieces) {
                objString += fmt::format(
                    "1,{},2,{},3,{},21,{},24,{};",
                    p.id,
                    pos.x + p.dx,
                    pos.y + p.dy,
                    p.color,
                    p.zLayer
                );
            }
        }

        if (!objString.empty()) {
            m_editorLayer->createObjectsFromString(objString, true, true);
        }
    }
};
