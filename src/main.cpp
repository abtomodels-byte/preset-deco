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
    ccColor3B c1; // основная заливка
    ccColor3B c2; // яркая рамка / неон
    ccColor3B c3; // верхний блик / заклёпки
    ccColor3B c4; // внутренние панели / глубина
    ccColor3B c5; // тёмная обводка / тень
};

static const std::vector<StylePalette> STYLES = {
    {
        "Bloodbath Hell",
        {28, 5, 8},
        {225, 22, 26},
        {255, 115, 70},
        {96, 10, 16},
        {10, 2, 4}
    },
    {
        "Tidal Wave Beach",
        {46, 138, 174},
        {232, 132, 172},
        {240, 252, 255},
        {28, 92, 128},
        {14, 34, 56}
    },
    {
        "ReTraY Clean",
        {36, 72, 142},
        {118, 198, 255},
        {245, 252, 255},
        {24, 48, 102},
        {12, 20, 44}
    },
    {
        "Sonar Grid",
        {20, 32, 48},
        {68, 238, 198},
        {210, 255, 245},
        {34, 88, 106},
        {8, 12, 20}
    },
    {
        "Slaughterhouse Crimson",
        {18, 2, 4},
        {190, 0, 18},
        {255, 65, 65},
        {64, 4, 10},
        {6, 0, 2}
    },
    {
        "Limbo Keys",
        {30, 18, 46},
        {238, 182, 62},
        {255, 240, 175},
        {62, 34, 96},
        {12, 6, 20}
    },
    {
        "Acheron Abyss",
        {24, 24, 28},
        {158, 162, 174},
        {235, 238, 245},
        {52, 54, 62},
        {8, 8, 10}
    },
    {
        "Nine Circles Pulse",
        {14, 14, 34},
        {255, 58, 142},
        {120, 248, 255},
        {48, 22, 88},
        {6, 4, 14}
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
            FLAlertLayer::create("Auto Deco v2.3", "Сначала выдели любые объекты в уровне.", "OK")->show();
            return;
        }

        auto menu = CCMenu::create();
        for (size_t i = 0; i < STYLES.size(); ++i) {
            auto spr = ButtonSprite::create(STYLES[i].name, "bigFont.fnt", "GJ_button_04.png", 0.44f);
            auto item = CCMenuItemSpriteExtra::create(
                spr, this, menu_selector(PresetEditorUI::onPickPreset)
            );
            item->setTag(static_cast<int>(i));
            menu->addChild(item);
        }
        menu->alignItemsColumnsWithPadding(6.f);

        auto popup = FLAlertLayer::create("Auto Deco v2.3", "\n\n\n\n\n\n\n\n\n", "Закрыть");
        auto win = CCDirector::sharedDirector()->getWinSize();
        menu->setPosition({win.width / 2.f, win.height / 2.f + 6.f});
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
        applyChannelColor(m_editorLayer, 5, st.c5);

        constexpr float GRID = 30.f;
        std::set<std::pair<int, int>> occupied;
        std::vector<GameObject*> solidBlocks;
        std::vector<GameObject*> slopeBlocks;
        std::vector<GameObject*> otherObjects;

        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            auto p = obj->getPosition();
            int gx = static_cast<int>(std::lround((p.x - 15.f) / GRID));
            int gy = static_cast<int>(std::lround((p.y - 15.f) / GRID));

            if (obj->m_objectType == GameObjectType::Solid) {
                occupied.insert({gx, gy});
                solidBlocks.push_back(obj);
            } else if (obj->m_objectType == GameObjectType::Slope) {
                occupied.insert({gx, gy});
                slopeBlocks.push_back(obj);
            } else {
                otherObjects.push_back(obj);
            }
        }

        std::string out;

        // 1. Твёрдые блоки: глубина, 4 варианта узора, двойная кромка, углы и опоры вниз
        for (auto* obj : solidBlocks) {
            auto pos = obj->getPosition();
            int gx = static_cast<int>(std::lround((pos.x - 15.f) / GRID));
            int gy = static_cast<int>(std::lround((pos.y - 15.f) / GRID));

            bool hasUp = occupied.count({gx, gy + 1}) > 0;
            bool hasDown = occupied.count({gx, gy - 1}) > 0;
            bool hasLeft = occupied.count({gx - 1, gy}) > 0;
            bool hasRight = occupied.count({gx + 1, gy}) > 0;
            uint32_t h = cellHash(gx, gy);

            out += fmt::format("1,1,2,{},3,{},21,5,24,-4;", pos.x, pos.y);
            out += fmt::format("1,211,2,{},3,{},21,5,24,-3;", pos.x, pos.y);
            out += fmt::format("1,211,2,{},3,{},21,1,24,-2,128,0.92,129,0.92;", pos.x, pos.y);
            out += fmt::format(
                "1,211,2,{},3,{},21,4,24,-1,128,0.88,129,0.30,35,0.68;",
                pos.x, pos.y - 8.2f
            );

            uint32_t variant = h % 4u;
            if (variant == 0u) {
                out += fmt::format("1,211,2,{},3,{},21,4,24,0,128,0.60,129,0.60;", pos.x, pos.y);
                out += fmt::format("1,211,2,{},3,{},21,1,24,1,128,0.44,129,0.44;", pos.x, pos.y);
                out += fmt::format("1,211,2,{},3,{},21,3,24,2,128,0.14,129,0.14;", pos.x, pos.y);
            } else if (variant == 1u) {
                out += fmt::format("1,211,2,{},3,{},21,4,24,0,128,0.76,129,0.12;", pos.x, pos.y + 4.8f);
                out += fmt::format("1,211,2,{},3,{},21,4,24,0,128,0.76,129,0.12;", pos.x, pos.y - 4.8f);
                out += fmt::format("1,211,2,{},3,{},21,2,24,1,128,0.12,129,0.54,35,0.65;", pos.x - 6.f, pos.y);
            } else if (variant == 2u) {
                out += fmt::format("1,211,2,{},3,{},21,4,24,0,128,0.44,129,0.44,6,45;", pos.x, pos.y);
                out += fmt::format("1,211,2,{},3,{},21,2,24,1,128,0.18,129,0.18,6,45;", pos.x, pos.y);
            } else {
                out += fmt::format("1,211,2,{},3,{},21,4,24,0,128,0.72,129,0.72;", pos.x, pos.y);
                out += fmt::format("1,211,2,{},3,{},21,5,24,1,128,0.52,129,0.52;", pos.x, pos.y);
                out += fmt::format("1,211,2,{},3,{},21,2,24,2,128,0.28,129,0.08;", pos.x, pos.y);
            }

            if (!hasUp) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,1.0,129,0.20;", pos.x, pos.y + 12.2f);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,1.0,129,0.11;", pos.x, pos.y + 12.5f);
                out += fmt::format("1,211,2,{},3,{},21,3,24,4,128,0.84,129,0.045;", pos.x, pos.y + 13.0f);
                out += fmt::format("1,211,2,{},3,{},21,2,24,1,128,1.0,129,0.30,35,0.22;", pos.x, pos.y + 8.f);
            }
            if (!hasDown) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,1.0,129,0.16;", pos.x, pos.y - 12.8f);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,0.96,129,0.08;", pos.x, pos.y - 12.8f);

                // Опорная декоративная балка вниз на краях и через клетку
                if (!hasLeft || !hasRight || (gx & 1) == 0) {
                    out += fmt::format(
                        "1,211,2,{},3,{},21,5,24,-5,128,0.36,129,2.2,35,0.55;",
                        pos.x, pos.y - 48.f
                    );
                    out += fmt::format(
                        "1,211,2,{},3,{},21,4,24,-4,128,0.16,129,2.2,35,0.45;",
                        pos.x, pos.y - 48.f
                    );
                }
            }
            if (!hasLeft) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,0.16,129,1.0;", pos.x - 12.8f, pos.y);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,0.08,129,0.96;", pos.x - 12.8f, pos.y);
            }
            if (!hasRight) {
                out += fmt::format("1,211,2,{},3,{},21,5,24,2,128,0.16,129,1.0;", pos.x + 12.8f, pos.y);
                out += fmt::format("1,211,2,{},3,{},21,2,24,3,128,0.08,129,0.96;", pos.x + 12.8f, pos.y);
            }

            if (!hasUp && !hasLeft) {
                out += fmt::format("1,211,2,{},3,{},21,3,24,5,128,0.16,129,0.16;", pos.x - 11.f, pos.y + 11.f);
            }
            if (!hasUp && !hasRight) {
                out += fmt::format("1,211,2,{},3,{},21,3,24,5,128,0.16,129,0.16;", pos.x + 11.f, pos.y + 11.f);
            }
if (!hasDown && !hasLeft) {
out += fmt::format("1,211,2,{},3,{},21,3,24,5,128,0.14,129,0.14;", pos.x - 11.f, pos.y - 11.f);
}
if (!hasDown && !hasRight) {
out += fmt::format("1,211,2,{},3,{},21,3,24,5,128,0.14,129,0.14;", pos.x + 11.f, pos.y - 11.f);
}
}
// 2. Склоны: 3 слоя с сохранением формы, поворота, отражений и масштаба
for (auto* obj : slopeBlocks) {
auto pos = obj->getPosition();
int id = obj->m_objectID;
int flipX = obj->isFlipX() ? 1 : 0;
int flipY = obj->isFlipY() ? 1 : 0;
float rot = obj->getRotation();
float sx = obj->getScaleX();
float sy = obj->getScaleY();
out += fmt::format(
"1,{},2,{},3,{},4,{},5,{},6,{},21,2,22,3,24,-1,128,{},129,{};",
id, pos.x, pos.y, flipX, flipY, rot, sx, sy
);
out += fmt::format(
"1,{},2,{},3,{},4,{},5,{},6,{},21,1,22,2,24,0,128,{},129,{};",
id, pos.x, pos.y, flipX, flipY, rot, sx * 0.88f, sy * 0.88f
);
out += fmt::format(
"1,{},2,{},3,{},4,{},5,{},6,{},21,4,22,4,24,1,128,{},129,{};",
id, pos.x, pos.y, flipX, flipY, rot, sx * 0.56f, sy * 0.56f
);
}
// 3. Шипы, пилы, орбы, порталы, батуты и любой прочий объект
for (auto* obj : otherObjects) {
auto pos = obj->getPosition();
int id = obj->m_objectID;
int flipX = obj->isFlipX() ? 1 : 0;
int flipY = obj->isFlipY() ? 1 : 0;
float rot = obj->getRotation();
float sx = obj->getScaleX();
float sy = obj->getScaleY();
if (obj->m_objectType == GameObjectType::Hazard ||
obj->m_objectType == GameObjectType::AnimatedHazard) {
// Мягкая неоновая подложка + перекрашенный шип/пила + светлая сердцевина
out += fmt::format(
"1,211,2,{},3,{},6,45,21,2,24,-2,128,{},129,{},35,0.22;",
pos.x, pos.y, sx * 0.65f, sy * 0.65f
);
out += fmt::format(
"1,{},2,{},3,{},4,{},5,{},6,{},21,5,22,2,24,2,128,{},129,{};",
id, pos.x, pos.y, flipX, flipY, rot, sx, sy
);
out += fmt::format(
"1,{},2,{},3,{},4,{},5,{},6,{},21,3,22,3,24,3,128,{},129,{},35,0.45;",
id, pos.x, pos.y, flipX, flipY, rot, sx * 0.55f, sy * 0.55f
);
} else {
// Орбы, порталы, батуты и декор: сохраняем объект и добавляем аккуратный ореол
out += fmt::format(
"1,211,2,{},3,{},6,45,21,2,24,-3,128,{},129,{},35,0.20;",
pos.x, pos.y, sx * 0.85f, sy * 0.85f
);
out += fmt::format(
"1,{},2,{},3,{},4,{},5,{},6,{},21,2,22,3,24,2,128,{},129,{};",
id, pos.x, pos.y, flipX, flipY, rot, sx, sy
);
}
}
for (auto* obj : solidBlocks) {
m_editorLayer->removeObject(obj, false);
}
for (auto* obj : slopeBlocks) {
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
