#include <Geode/Geode.hpp>
#include <Geode/modify/GameLevelManager.hpp>
#include <Geode/modify/GJLevelList.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelListLayer.hpp>

using namespace geode::prelude;

namespace {
    constexpr int HIDDEN_ID = 35448603; // Blade of Justice

    // The "enable" setting from mod.json, read each time so toggling is instant.
    bool isEnabled() {
        return Mod::get()->getSettingValue<bool>("enable");
    }

    // Works on any array: lists, map packs etc. are left alone.
    bool isHidden(CCObject* object) {
        auto level = typeinfo_cast<GJGameLevel*>(object);
        return isEnabled() && level && level->m_levelID.value() == HIDDEN_ID;
    }

    // Returns a filtered copy, so GD's own saved data is never modified.
    CCArray* withoutHidden(CCArray* source) {
        if (!source) return nullptr;
        auto result = CCArray::create();
        for (auto object : CCArrayExt<CCObject*>(source)) {
            if (!isHidden(object)) result->addObject(object);
        }
        return result;
    }

    // Server responses describe a level as "1:<id>:2:<name>:..."
    bool startsWithHidden(std::string const& response) {
        return isEnabled() && response.starts_with(fmt::format("1:{}:", HIDDEN_ID));
    }

    // True if the hidden level is the only level in a search response.
    bool isOnlyResult(std::string const& response) {
        auto levels = response.substr(0, response.find('#'));
        return startsWithHidden(levels) && levels.find('|') == std::string::npos;
    }
}

class $modify(HiddenLevelManager, GameLevelManager) {
    // Searching the ID (or a query that only matches this level):
    // behave like the server answering "-1" (nothing found).
    void onGetOnlineLevelsCompleted(std::string response, std::string tag) {
        if (isOnlyResult(response)) response = "-1";
        GameLevelManager::onGetOnlineLevelsCompleted(response, tag);
    }

    // Searches with other results: drop it before it is cached and shown.
    void storeSearchResult(CCArray* levels, std::string pageInfo, char const* searchKey) {
        if (levels) {
            for (int i = static_cast<int>(levels->count()) - 1; i >= 0; --i) {
                if (isHidden(levels->objectAtIndex(i))) levels->removeObjectAtIndex(i);
            }
        }
        GameLevelManager::storeSearchResult(levels, pageInfo, searchKey);
    }

    // Downloading (including as daily/weekly): the download fails.
#ifdef GEODE_IS_WINDOWS
    // onDownloadLevelCompleted is inlined on Windows, so hook this instead.
    void processOnDownloadLevelCompleted(std::string response, std::string tag, bool update) {
        if (startsWithHidden(response)) response = "-1";
        GameLevelManager::processOnDownloadLevelCompleted(response, tag, update);
    }
#else
    void onDownloadLevelCompleted(std::string response, std::string tag) {
        if (startsWithHidden(response)) response = "-1";
        GameLevelManager::onDownloadLevelCompleted(response, tag);
    }
#endif
};

// Every level browser page: online, saved, favorites, map packs, cached results.
class $modify(HiddenBrowserLayer, LevelBrowserLayer) {
    void setupLevelBrowser(CCArray* items) {
        LevelBrowserLayer::setupLevelBrowser(withoutHidden(items));
    }
};

// The levels shown inside a level list.
class $modify(HiddenListLayer, LevelListLayer) {
    // Freshly downloaded levels.
    void loadLevelsFinished(CCArray* levels, char const* key, int type) {
        LevelListLayer::loadLevelsFinished(withoutHidden(levels), key, type);
    }

    // The array the list view is about to display.
    CCArray* updateResultArray(CCArray* results) {
        return withoutHidden(LevelListLayer::updateResultArray(results));
    }
};

// Levels the list builds from data it already has cached.
class $modify(HiddenLevelList, GJLevelList) {
    CCArray* getListLevelsArray(CCArray* levels) {
        return withoutHidden(GJLevelList::getListLevelsArray(levels));
    }
};