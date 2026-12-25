#include <Geode/Geode.hpp>
#include <Geode/modify/CCLayer.hpp>
#include <Geode/modify/FLAlertLayer.hpp>

#include "../../core/UntranslatedScanner.hpp"

using namespace geode::prelude;

class $modify(KPScannerLayerHook, cocos2d::CCLayer) {
    void onEnter() {
        CCLayer::onEnter();
        kp::UntranslatedScanner::get().requestScan();
    }

    void onEnterTransitionDidFinish() {
        CCLayer::onEnterTransitionDidFinish();
        kp::UntranslatedScanner::get().requestScan();
    }
};

class $modify(KPScannerAlertHook, FLAlertLayer) {
    void onEnter() {
        FLAlertLayer::onEnter();
        kp::UntranslatedScanner::get().requestScan();
    }
};
