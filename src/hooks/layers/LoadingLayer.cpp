#include <Geode/Geode.hpp>
#include <Geode/modify/LoadingLayer.hpp>
#include <asp/fs.hpp>

#include "../../core/TranslationManager.hpp"

using namespace geode::prelude;

namespace {
std::string qualitySuffix() {
    switch (CCDirector::get()->getLoadedTextureQuality()) {
        case TextureQuality::kTextureQualityHigh:
            return "-uhd";
        case TextureQuality::kTextureQualityMedium:
            return "-hd";
        default:
            return "";
    }
}

std::optional<std::pair<std::string, std::string>> findSpriteSheetPair(
    asp::fs::Path const& resDir,
    std::string const& modId,
    std::string const& locale
) {
    std::string activeQual = qualitySuffix();
    std::vector<std::string> candidates = {
        fmt::format("TranslatedFrames_{}{}", locale, activeQual),
        fmt::format("TranslatedFrames{}_{}", activeQual, locale),
        fmt::format("TranslatedFrames_{}-uhd", locale),
        fmt::format("TranslatedFrames-uhd_{}", locale),
        fmt::format("TranslatedFrames_{}", locale),
        "TranslatedFrames"
    };

    for (auto const& stem : candidates) {
        std::string plistName = stem + ".plist";
        std::string pngName = stem + ".png";
        if (asp::fs::exists(resDir / plistName) && asp::fs::exists(resDir / pngName)) {
            return std::make_pair(
                fmt::format("{}/{}", modId, plistName),
                fmt::format("{}/{}", modId, pngName)
            );
        }
    }
    return std::nullopt;
}
} // namespace

class $modify(KPLoadingLayerHook, LoadingLayer) {
    void loadAssets() {
        if (this->m_loadStep == 11) {
            auto* mod = Mod::get();
            bool enabled = mod->getSettingValue<bool>("enabled");
            bool replaceSprites = mod->getSettingValue<bool>("replace-sprites");

            if (enabled && replaceSprites) {
                auto const& locale = kp::TranslationManager::get().getLocale();
                if (auto pair = findSpriteSheetPair(mod->getResourcesDir(), mod->getID(), locale)) {
                    auto const& [plistPath, pngPath] = *pair;
                    auto* cache = CCSpriteFrameCache::sharedSpriteFrameCache();
                    cache->removeSpriteFramesFromFile(plistPath.c_str());

                    if (auto* tex = CCTextureCache::sharedTextureCache()->addImage(pngPath.c_str(), false)) {
                        cache->addSpriteFramesWithFile(plistPath.c_str(), tex);
                        log::info("Loaded localized sprite sheet: {}", plistPath);
                    } else {
                        log::warn("Failed to load localized sprite sheet texture: {}", pngPath);
                    }
                }
            }
        }

        LoadingLayer::loadAssets();
    }
};
