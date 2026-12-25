#pragma once

#include "TranslationManager.hpp"

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

#include <optional>
#include <string>
#include <string_view>

namespace kp {

struct ProcessedText {
    std::string text;
    bool translated = false;
    std::string resolvedFont;
    std::optional<LayoutOverride> layout;
};

/// Single unified entry point for translating text, resolving localized fonts, and fetching layout overrides.
class TextPipeline {
public:
    /// Translates `input`, resolves `originalFont` for the resulting text, and fetches any layout override.
    static ProcessedText process(
        std::string_view input,
        char const* originalFont,
        std::string_view scopeOverride = {}
    );

    /// Ensures a CCLabelBMFont has a localized font supporting `text` (no-op if batched or already matching).
    static void ensureBMFontForText(cocos2d::CCLabelBMFont* label, std::string_view text);

    /// Translates an existing CCLabelBMFont's current string in-place (with font resolution).
    static bool translateBMFontInPlace(cocos2d::CCLabelBMFont* label, std::string_view scopeOverride = {});

    /// Resolves a localized geode::BitmapFont* for `text` (returns `currentFont` if unchanged or unavailable).
    static geode::BitmapFont* resolveGeodeFont(geode::BitmapFont* currentFont, std::string_view text);

    /// Applies localized primary font or fallback font to a geode::Label for `text`.
    static void applyGeodeFontToLabel(geode::Label* label, std::string_view text);

    /// Returns a fallback localized geode::BitmapFont* (preferring chatFont, then bigFont), or nullptr.
    static geode::BitmapFont* loadLocalizedFallbackGeodeFont(std::string_view text);
};

} // namespace kp
