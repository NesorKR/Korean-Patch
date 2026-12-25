#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>

#include "../../core/TranslationContext.hpp"

using namespace geode::prelude;

class $modify(KPMenuLayerHook, MenuLayer) {
    bool init() {
        kp::TranslationContext::ScopeGuard scopeGuard("MenuLayer");

        // Never translate the player's own username even if it matches an English UI word.
        std::string playerName;
        if (auto* gm = GameManager::sharedState()) {
            playerName = gm->m_playerName;
        }
        kp::TranslationContext::ProtectedStringGuard nameGuard(playerName);

        if (!MenuLayer::init()) {
            return false;
        }

        if (auto* usernameLabel = typeinfo_cast<cocos2d::CCLabelBMFont*>(this->getChildByID("player-username"))) {
            if (!playerName.empty()) {
                kp::TranslationContext::SkipTranslationGuard skip;
                usernameLabel->setString(playerName.c_str());
            }
        }

        return true;
    }
};
