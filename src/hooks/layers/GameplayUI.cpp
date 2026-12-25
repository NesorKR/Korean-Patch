#include <Geode/Geode.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/TextGameObject.hpp>

#include "../../core/TextPipeline.hpp"
#include "../../core/TranslationContext.hpp"

using namespace geode::prelude;

class $modify(KPPauseLayerHook, PauseLayer) {
    void customSetup() {
        kp::TranslationContext::ScopeGuard scopeGuard("PauseLayer");

        std::string levelName;
        if (auto* pl = PlayLayer::get(); pl && pl->m_level) {
            levelName = pl->m_level->m_levelName;
        }
        kp::TranslationContext::ProtectedStringGuard levelNameGuard(levelName);

        PauseLayer::customSetup();
    }
};

class $modify(KPEndLevelLayerHook, EndLevelLayer) {
    void customSetup() {
        kp::TranslationContext::ScopeGuard scopeGuard("EndLevelLayer");

        std::string levelName;
        if (this->m_playLayer && this->m_playLayer->m_level) {
            levelName = this->m_playLayer->m_level->m_levelName;
        }
        kp::TranslationContext::ProtectedStringGuard levelNameGuard(levelName);

        EndLevelLayer::customSetup();
    }
};

class $modify(KPPlayLayerHook, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) {
            return false;
        }
        kp::TextPipeline::translateBMFontInPlace(this->m_attemptLabel);
        return true;
    }

    void updateAttempts() {
        PlayLayer::updateAttempts();
        kp::TextPipeline::translateBMFontInPlace(this->m_attemptLabel);
    }
};

class $modify(KPTextGameObjectHook, TextGameObject) {
    void customObjectSetup(std::vector<std::string>& values, std::vector<void*>& exists) {
        kp::TranslationContext::SkipTranslationGuard skipGuard;
        kp::TranslationContext::SkipFontReplacementGuard fontGuard;
        TextGameObject::customObjectSetup(values, exists);
    }

    void updateTextObject(std::string text, bool defaultFont) {
        kp::TranslationContext::SkipTranslationGuard skipGuard;
        kp::TranslationContext::SkipFontReplacementGuard fontGuard;
        TextGameObject::updateTextObject(std::move(text), defaultFont);
    }
};
