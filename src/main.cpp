#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <random>
#include <string_view>
#include <algorithm>

using namespace geode::prelude;

// ---- Config (edit these) ---------------------------------------------------
static const char* WATERMARK_TEXT = "Kan Auto Deco";
static constexpr int TEXT_OBJECT_ID = 914;     // GD text object
static constexpr int DECO_OBJECT_ID = 1;       // object used for decoration; swap for your favourite deco IDs
static const std::vector<int> SOLID_IDS = {1, 2, 3, 4, 5, 6, 7};  // blocks that get decorated
static constexpr float DECO_SCALE = 0.3f;
static constexpr float BLOCK = 30.f;
// ---------------------------------------------------------------------------

static bool g_allowWatermarkRemoval = false;

static bool isWatermark(GameObject* obj) {
    if (!obj || obj->m_objectID != TEXT_OBJECT_ID) return false;
    auto text = typeinfo_cast<TextGameObject*>(obj);
    return text && std::string_view(text->m_text) == WATERMARK_TEXT;
}

static bool hasWatermark(LevelEditorLayer* editor) {
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (isWatermark(obj)) return true;
    }
    return false;
}

static void ensureWatermark(LevelEditorLayer* editor) {
    if (hasWatermark(editor)) return;
    auto obj = editor->createObject(TEXT_OBJECT_ID, ccp(0.f, -60.f), false);
    if (auto text = typeinfo_cast<TextGameObject*>(obj)) {
        text->updateTextObject(WATERMARK_TEXT, false);
    }
}

static int autoDeco(LevelEditorLayer* editor) {
    // Collect first so we don't modify the array while iterating it.
    std::vector<CCPoint> blocks;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (std::find(SOLID_IDS.begin(), SOLID_IDS.end(), obj->m_objectID) != SOLID_IDS.end()) {
            blocks.push_back(obj->getPosition());
        }
    }

    std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<float> jitter(-6.f, 6.f);
    std::uniform_real_distribution<float> rot(0.f, 360.f);

    int added = 0;
    const float half = BLOCK / 2.f;
    for (auto const& p : blocks) {
        // small decorative pieces on the top and bottom edges
        for (float dy : {half, -half}) {
            auto d = editor->createObject(DECO_OBJECT_ID, ccp(p.x + jitter(rng), p.y + dy), false);
            if (!d) continue;
            d->setScale(DECO_SCALE);
            d->setRotation(rot(rng));
            added++;
        }
    }
    return added;
}

class $modify(KanPauseLayer, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;

        auto spr = ButtonSprite::create("Auto Deco");
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [this](CCObject*) {
            auto ed = LevelEditorLayer::get();
            if (!ed) return;
            int n = autoDeco(ed);
            ensureWatermark(ed);
            FLAlertLayer::create("Kan Auto Deco",
                fmt::format("Added {} deco objects.", n), "OK")->show();
        });

        auto menu = CCMenu::create();
        menu->addChild(btn);
        auto win = CCDirector::get()->getWinSize();
        menu->setPosition(win.width - 70.f, 40.f);
        this->addChild(menu);
        return true;
    }

    void saveLevel() {
        if (auto ed = LevelEditorLayer::get()) ensureWatermark(ed);
        EditorPauseLayer::saveLevel();
    }
};

class $modify(KanEditorLayer, LevelEditorLayer) {
    // Block deleting the watermark object.
    void removeObject(GameObject* obj, bool noUndo) {
        if (!g_allowWatermarkRemoval && isWatermark(obj)) return;
        LevelEditorLayer::removeObject(obj, noUndo);
    }

    // Put it back if anything else got rid of it (e.g. undo, clear, paste-over).
    void onPlaytest() {
        ensureWatermark(this);
        LevelEditorLayer::onPlaytest();
    }
};
