#include <Geode/Geode.hpp>
#include <Geode/modify/LevelPage.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>

#include "../../core/TranslationContext.hpp"

using namespace geode::prelude;

class $modify(KPLevelSelectLayerHook, LevelSelectLayer) {
    bool init(int page) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelSelectLayer");
        return LevelSelectLayer::init(page);
    }
};

class $modify(KPLevelPageHook, LevelPage) {
    bool init(GJGameLevel* level) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelPage");
        std::string protectedLevelName;
        if (level && level->m_levelID.value() > 0) {
            protectedLevelName = level->m_levelName;
        }
        kp::TranslationContext::ProtectedStringGuard levelNameGuard(protectedLevelName);

        return LevelPage::init(level);
    }

    void updateDynamicPage(GJGameLevel* level) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelPage");
        std::string protectedLevelName;
        if (level && level->m_levelID.value() > 0) {
            protectedLevelName = level->m_levelName;
        }
        kp::TranslationContext::ProtectedStringGuard levelNameGuard(protectedLevelName);

        LevelPage::updateDynamicPage(level);

        // Preserve official level names (proper nouns) while allowing "Coming Soon!" (m_levelID == -1) to translate.
        if (level && level->m_levelID.value() > 0 && this->m_nameLabel && !protectedLevelName.empty()) {
            kp::TranslationContext::SkipTranslationGuard skip;
            this->m_nameLabel->setString(protectedLevelName.c_str());
        }
    }

    void onInfo(cocos2d::CCObject* sender) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelPage");
        std::string protectedLevelName;
        if (this->m_level && this->m_level->m_levelID.value() > 0) {
            protectedLevelName = this->m_level->m_levelName;
        }
        kp::TranslationContext::ProtectedStringGuard levelNameGuard(protectedLevelName);

        LevelPage::onInfo(sender);
    }
};
