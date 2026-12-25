#include <Geode/Geode.hpp>
#include <Geode/loader/SettingV3.hpp>

#include "core/FontManager.hpp"
#include "core/TranslationManager.hpp"
#include "core/UntranslatedScanner.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    auto* mod = Mod::get();

    bool enabled = mod->getSettingValue<bool>("enabled");
    std::string locale = mod->getSettingValue<std::string>("locale");
    bool replaceFonts = mod->getSettingValue<bool>("replace-fonts");
    bool useBundledPack = mod->getSettingValue<bool>("use-bundled-pack");
    bool logUntranslated = mod->getSettingValue<bool>("log-untranslated");
    int numberDecimalPlaces = static_cast<int>(mod->getSettingValue<int64_t>("number-decimal-places"));

    kp::FontManager::get().setEnabled(enabled);
    kp::FontManager::get().setReplaceFonts(replaceFonts);
    kp::FontManager::get().setUseBundledPack(useBundledPack);
    kp::FontManager::get().setLocale(locale);
    kp::FontManager::get().refreshAvailableFonts();

    kp::TranslationManager::get().setEnabled(enabled);
    kp::TranslationManager::get().setLogUntranslated(logUntranslated);
    kp::TranslationManager::get().setNumberDecimalPlaces(numberDecimalPlaces);
    kp::TranslationManager::get().setLocale(locale);
    kp::TranslationManager::get().load();
    kp::UntranslatedScanner::get().start();

    listenForSettingChanges<bool>("enabled", [](bool value) {
        kp::FontManager::get().setEnabled(value);
        kp::FontManager::get().syncBundledPackSearchPath();
        kp::TranslationManager::get().setEnabled(value);
        log::info("Korean Patch {}", value ? "enabled" : "disabled");
        if (value) {
            kp::UntranslatedScanner::get().requestScan();
        }

        if (auto* director = cocos2d::CCDirector::sharedDirector()) {
            if (auto* scene = director->getRunningScene()) {
                if (auto* notif = geode::Notification::create(
                        value ? "한국어 (KO)" : "English (EN)",
                        geode::NotificationIcon::Info,
                        1.2f
                    )) {
                    notif->show();
                }
                if (scene->getChildByType<MenuLayer>(0)) {
                    director->replaceScene(MenuLayer::scene(false));
                }
            }
        }
    });

    listenForKeybindSettingPresses("toggle-language", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) {
            return;
        }
        auto* mod = Mod::get();
        bool next = !mod->getSettingValue<bool>("enabled");
        mod->setSettingValue<bool>("enabled", next);
    });

    listenForSettingChanges<std::string>("locale", [](std::string value) {
        kp::FontManager::get().setLocale(value);
        kp::TranslationManager::get().setLocale(value);
        kp::TranslationManager::get().load();
        cocos2d::CCLabelBMFont::purgeCachedData();
        log::info("Korean Patch locale changed to '{}'", value);
        kp::UntranslatedScanner::get().requestScan();
    });

    listenForSettingChanges<bool>("replace-fonts", [](bool value) {
        kp::FontManager::get().setReplaceFonts(value);
        cocos2d::CCLabelBMFont::purgeCachedData();
        log::info("Korean Patch font replacement {}", value ? "enabled" : "disabled");
    });

    listenForSettingChanges<bool>("use-bundled-pack", [](bool value) {
        kp::FontManager::get().setUseBundledPack(value);
        log::info("Korean Patch bundled texture pack {}", value ? "enabled" : "disabled");
    });

    listenForSettingChanges<bool>("log-untranslated", [](bool value) {
        kp::TranslationManager::get().setLogUntranslated(value);
        log::info("Korean Patch untranslated logging {}", value ? "enabled" : "disabled");
        if (value) {
            kp::UntranslatedScanner::get().requestScan();
        }
    });

    listenForSettingChanges<int64_t>("number-decimal-places", [](int64_t value) {
        kp::TranslationManager::get().setNumberDecimalPlaces(static_cast<int>(value));
        cocos2d::CCLabelBMFont::purgeCachedData();
        log::info("Korean Patch number decimal places set to {}", value);
    });
}
