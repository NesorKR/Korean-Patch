#include <Geode/Geode.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>

#include "../../core/TextPipeline.hpp"
#include "../../core/TranslationContext.hpp"

using namespace geode::prelude;

class $modify(KPLevelSearchLayerHook, LevelSearchLayer) {
    bool init(int type) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelSearchLayer");
        return LevelSearchLayer::init(type);
    }

    void onSearchMode(cocos2d::CCObject* sender) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelSearchLayer");
        LevelSearchLayer::onSearchMode(sender);
    }

    void updateSearchLabel(char const* label) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelSearchLayer");
        LevelSearchLayer::updateSearchLabel(label);
    }
};

class $modify(KPLevelBrowserLayerHook, LevelBrowserLayer) {
    bool init(GJSearchObject* object) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelBrowserLayer");
        if (!LevelBrowserLayer::init(object)) {
            return false;
        }
        kp::TextPipeline::translateBMFontInPlace(this->m_countText, "LevelBrowserLayer");
        kp::TextPipeline::translateBMFontInPlace(this->m_pageText, "LevelBrowserLayer");
        return true;
    }

    void setupLevelBrowser(cocos2d::CCArray* items) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelBrowserLayer");
        LevelBrowserLayer::setupLevelBrowser(items);
        kp::TextPipeline::translateBMFontInPlace(this->m_countText, "LevelBrowserLayer");
        kp::TextPipeline::translateBMFontInPlace(this->m_pageText, "LevelBrowserLayer");
    }

    void loadLevelsFinished(cocos2d::CCArray* levels, char const* key, int type) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelBrowserLayer");
        LevelBrowserLayer::loadLevelsFinished(levels, key, type);
        kp::TextPipeline::translateBMFontInPlace(this->m_countText, "LevelBrowserLayer");
        kp::TextPipeline::translateBMFontInPlace(this->m_pageText, "LevelBrowserLayer");
    }

    std::string getSearchTitle() {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelBrowserLayer");
        return LevelBrowserLayer::getSearchTitle();
    }
};
