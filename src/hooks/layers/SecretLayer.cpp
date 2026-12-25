#include <Geode/Geode.hpp>
#include <Geode/modify/SecretLayer.hpp>
#include <Geode/modify/SecretLayer2.hpp>
#include <Geode/modify/SecretLayer5.hpp>

#include "../../core/TextPipeline.hpp"
#include "../../core/TranslationContext.hpp"
#include "../../core/TranslationManager.hpp"

using namespace geode::prelude;

class $modify(KPSecretLayerHook, SecretLayer) {
    std::string getMessage() {
        kp::TranslationContext::ScopeGuard scopeGuard("SecretLayer");
        std::string raw = SecretLayer::getMessage();
        return kp::TranslationManager::get().translate(raw);
    }

    void updateMessageLabel(std::string text) {
        kp::TranslationContext::ScopeGuard scopeGuard("SecretLayer");
        std::string translated = kp::TranslationManager::get().translate(text);
        kp::TextPipeline::ensureBMFontForText(this->m_messageLabel, translated);
        SecretLayer::updateMessageLabel(std::move(translated));
    }
};

// Note: On Windows 2.2091, SecretLayer4::updateMessageLabel shares the same address (0x57cfb0)
// as SecretLayer2::updateMessageLabel, so hooking SecretLayer2 covers both vaults.
class $modify(KPSecretLayer2Hook, SecretLayer2) {
    void updateMessageLabel(std::string text) {
        kp::TranslationContext::ScopeGuard scopeGuard("SecretLayer2");
        std::string translated = kp::TranslationManager::get().translate(text);
        kp::TextPipeline::ensureBMFontForText(this->m_messageLabel, translated);
        SecretLayer2::updateMessageLabel(std::move(translated));
    }
};

// The Wraith: push scope during init so gjFont19-uhd_ko_KR.fnt is allowed before the layer enters the scene.
class $modify(KPSecretLayer5Hook, SecretLayer5) {
    bool init() {
        kp::TranslationContext::ScopeGuard scopeGuard("SecretLayer5");
        return SecretLayer5::init();
    }
};
