#include <Geode/Geode.hpp>
#include <Geode/modify/GJGarageLayer.hpp>

#include "../../core/TranslationContext.hpp"

using namespace geode::prelude;

class $modify(KPGarageLayerHook, GJGarageLayer) {
    bool init() {
        kp::TranslationContext::ScopeGuard scopeGuard("GJGarageLayer");

        std::string playerName;
        if (auto* gm = GameManager::sharedState()) {
            playerName = gm->m_playerName;
        }
        kp::TranslationContext::ProtectedStringGuard nameGuard(playerName);

        return GJGarageLayer::init();
    }

    void showUnlockPopup(int id, UnlockType type) {
        kp::TranslationContext::ScopeGuard scopeGuard("GJGarageLayer");
        GJGarageLayer::showUnlockPopup(id, type);
    }
};
