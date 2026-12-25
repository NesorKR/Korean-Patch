#include <Geode/Geode.hpp>
#include <Geode/modify/GJShopLayer.hpp>

#include "../../core/TranslationContext.hpp"

using namespace geode::prelude;

class $modify(KPShopLayerHook, GJShopLayer) {
    bool init(ShopType type) {
        kp::TranslationContext::ScopeGuard scopeGuard("GJShopLayer");
        return GJShopLayer::init(type);
    }
};
