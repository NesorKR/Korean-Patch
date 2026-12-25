#include <Geode/Geode.hpp>
#include <Geode/modify/CreatorLayer.hpp>

#include "../../core/TranslationContext.hpp"

using namespace geode::prelude;

class $modify(KPCreatorLayerHook, CreatorLayer) {
    bool init() {
        kp::TranslationContext::ScopeGuard scopeGuard("CreatorLayer");
        return CreatorLayer::init();
    }
};
