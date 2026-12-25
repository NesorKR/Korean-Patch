#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace kp {

class FontManager {
public:
    static FontManager& get();

    /// Scans the mod resources directory for bundled localized and generic .fnt files.
    void refreshAvailableFonts();

    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    void setReplaceFonts(bool replace);
    bool shouldReplaceFonts() const { return m_replaceFonts; }

    void setUseBundledPack(bool usePack);
    bool isUsingBundledPack() const { return m_useBundledPack; }

    /// Registers or unregisters the bundled texture pack directory in CCFileUtils search paths.
    void syncBundledPackSearchPath();

    /// Returns the active bundled texture pack path if loaded, or empty string.
    std::string const& getActivePackDir() const { return m_activePackDir; }

    void setLocale(std::string locale);
    std::string const& getLocale() const { return m_locale; }

    /// Resolves a GD font path (e.g. "bigFont.fnt") to the bundled font path if available.
    std::string resolveFont(char const* originalFont) const;

    /// Resolves a GD font path for `text`, prioritizing the localized font (e.g. chatFont_ko_KR-uhd.fnt)
    /// and automatically falling back to the original font when glyphs are missing.
    std::string resolveFontForText(char const* originalFont, std::string_view text);

    bool hasFont(std::string_view normalizedFontName) const;

    /// Returns the original vanilla GD font path for a bundled mod font path (or `fontPath` unchanged).
    std::string unwrapOriginalFont(char const* fontPath) const;

    /// Returns true if all visible codepoints in `text` exist in `fontPath`.
    bool supportsText(std::string const& modFontPath, std::string_view text);

private:
    FontManager() = default;

    struct FontAvailability {
        std::string modPrefixedBase;
        std::string modPrefixedHd;
        std::string modPrefixedUhd;
        bool hasBase = false;
        bool hasHd = false;
        bool hasUhd = false;
    };

    std::string pickTargetPath(FontAvailability const& avail) const;
    std::string lookupReplacement(std::string_view normalizedFontName) const;
    bool isExternalPackFont(std::string const& fontName) const;
    bool hasHangulGlyphs(std::string const& fontPath);
    std::string resolveTexturePackFont(std::string_view normalizedFontName, std::string_view text);
    std::unordered_set<unsigned int> const* getCharSet(std::string const& modFontPath);

    bool m_enabled = true;
    bool m_replaceFonts = true;
    bool m_useBundledPack = true;
    std::string m_locale = "ko_KR";
    std::string m_activePackDir;

    // Base font names provided directly by the active bundled texture pack (e.g. "bigFont.fnt")
    std::unordered_set<std::string> m_packFonts;

    // Keyed by normalized GD base font name (e.g. "bigFont.fnt", "chatFont.fnt")
    std::unordered_map<std::string, FontAvailability> m_localeFonts;
    std::unordered_map<std::string, FontAvailability> m_genericFonts;

    // Reverse lookup from mod-prefixed path -> normalized GD base font name
    std::unordered_map<std::string, std::string> m_modPathToOriginal;

    // Cached Unicode codepoints per mod-prefixed .fnt path
    std::unordered_map<std::string, std::unordered_set<unsigned int>> m_charSetCache;
    std::unordered_set<std::string> m_failedFonts;
};

} // namespace kp
