#include <Geode/Geode.hpp>
#include <Geode/modify/FLAlertLayer.hpp>

#include "../../core/TranslationContext.hpp"
#include "../../core/TranslationManager.hpp"

using namespace geode::prelude;

class $modify(KPAlertLayerHook, FLAlertLayer) {
    bool init(
        FLAlertLayerProtocol* delegate,
        char const* title,
        std::string desc,
        char const* btn1,
        char const* btn2,
        float width,
        bool scroll,
        float height,
        float textScale
    ) {
        kp::TranslationContext::ScopeGuard scopeGuard("FLAlertLayer");
        auto& tm = kp::TranslationManager::get();

        std::string tTitle = title ? tm.translate(title) : std::string();
        std::string tDesc = tm.translate(desc);
        std::string tBtn1 = btn1 ? tm.translate(btn1) : std::string();
        std::string tBtn2 = btn2 ? tm.translate(btn2) : std::string();

        return FLAlertLayer::init(
            delegate,
            title ? tTitle.c_str() : nullptr,
            std::move(tDesc),
            btn1 ? tBtn1.c_str() : nullptr,
            btn2 ? tBtn2.c_str() : nullptr,
            width,
            scroll,
            height,
            textScale
        );
    }
};
