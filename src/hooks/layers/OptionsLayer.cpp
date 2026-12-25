#include <Geode/Geode.hpp>
#include <Geode/modify/GJOptionsLayer.hpp>
#include <Geode/modify/MoreVideoOptionsLayer.hpp>
#include <Geode/modify/OptionsLayer.hpp>
#include <Geode/modify/VideoOptionsLayer.hpp>

#include "../../core/TranslationContext.hpp"
#include "../../core/TranslationManager.hpp"

using namespace geode::prelude;

class $modify(KPOptionsLayerHook, OptionsLayer) {
    void customSetup() {
        kp::TranslationContext::ScopeGuard scopeGuard("OptionsLayer");
        OptionsLayer::customSetup();
    }
};

class $modify(KPVideoOptionsLayerHook, VideoOptionsLayer) {
    static void translateAdvancedInTree(cocos2d::CCNode* node) {
        if (!node) {
            return;
        }
        if (auto* btn = typeinfo_cast<ButtonSprite*>(node)) {
            if (btn->m_label) {
                if (char const* str = btn->m_label->getString(); str && std::string_view(str) == "Advanced") {
                    btn->setString(str);
                }
            }
            return;
        }
        if (auto* children = node->getChildren()) {
            for (unsigned int i = 0; i < children->count(); ++i) {
                translateAdvancedInTree(static_cast<cocos2d::CCNode*>(children->objectAtIndex(i)));
            }
        }
    }

    bool init() {
        kp::TranslationContext::ScopeGuard scopeGuard("OptionsLayer");
        // Keep only "Advanced" untranslated during init() so Texture Loader can locate it and add "Textures".
        kp::TranslationContext::ProtectedStringGuard protectAdvanced("Advanced");
        if (!VideoOptionsLayer::init()) {
            return false;
        }

        geode::Loader::get()->queueInMainThread([self = geode::WeakRef(this)]() {
            if (auto locked = self.lock()) {
                kp::TranslationContext::ScopeGuard scopeGuard("OptionsLayer");
                translateAdvancedInTree(
                    locked->m_mainLayer ? locked->m_mainLayer : static_cast<cocos2d::CCNode*>(locked.data())
                );
            }
        });
        return true;
    }
};

class $modify(KPMoreVideoOptionsLayerHook, MoreVideoOptionsLayer) {
    bool init() {
        kp::TranslationContext::ScopeGuard scopeGuard("OptionsLayer");
        return MoreVideoOptionsLayer::init();
    }

    void addToggle(char const* label, char const* key, char const* description) {
        kp::TranslationContext::ScopeGuard scopeGuard("OptionsLayer");
        auto& tm = kp::TranslationManager::get();

        std::string tLabel = label ? tm.translate(label) : std::string();
        std::string tDesc = description ? tm.translate(description) : std::string();

        MoreVideoOptionsLayer::addToggle(
            label ? tLabel.c_str() : nullptr,
            key,
            description ? tDesc.c_str() : nullptr
        );
    }
};

class $modify(KPGJOptionsLayerHook, GJOptionsLayer) {
    void addGVToggle(char const* title, char const* variable, char const* description) {
        kp::TranslationContext::ScopeGuard scopeGuard("OptionsLayer");
        auto& tm = kp::TranslationManager::get();

        std::string tTitle = title ? tm.translate(title) : std::string();
        std::string tDesc = description ? tm.translate(description) : std::string();

        GJOptionsLayer::addGVToggle(
            title ? tTitle.c_str() : nullptr,
            variable,
            description ? tDesc.c_str() : nullptr
        );
    }

    void addToggleInternal(char const* title, int id, bool initial, char const* description) {
        kp::TranslationContext::ScopeGuard scopeGuard("OptionsLayer");
        auto& tm = kp::TranslationManager::get();

        std::string tTitle = title ? tm.translate(title) : std::string();
        std::string tDesc = description ? tm.translate(description) : std::string();

        GJOptionsLayer::addToggleInternal(
            title ? tTitle.c_str() : nullptr,
            id,
            initial,
            description ? tDesc.c_str() : nullptr
        );
    }
};
