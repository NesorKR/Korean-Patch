#pragma once

#include <functional>
#include <mutex>
#include <optional>
#include <regex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace kp {

struct TransparentStringHash {
    using is_transparent = void;

    std::size_t operator()(std::string_view sv) const noexcept {
        return std::hash<std::string_view>{}(sv);
    }
    std::size_t operator()(std::string const& s) const noexcept {
        return std::hash<std::string_view>{}(s);
    }
};

using StringMap = std::unordered_map<std::string, std::string, TransparentStringHash, std::equal_to<>>;

struct LayoutOverride {
    std::optional<float> scaleMult;
    std::optional<float> maxWidth;
};

using LayoutMap = std::unordered_map<std::string, LayoutOverride, TransparentStringHash, std::equal_to<>>;

class TranslationManager {
public:
    static TranslationManager& get();

    /// Loads or reloads <locale>.json from the mod resources directory.
    bool load();

    void setLocale(std::string locale);
    std::string const& getLocale() const { return m_locale; }

    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    void setLogUntranslated(bool enabled);
    bool isLoggingUntranslated() const { return m_logUntranslated; }

    void setNumberDecimalPlaces(int places);
    int getNumberDecimalPlaces() const { return m_numberDecimalPlaces; }

    /// Translates input text using active scope -> exact -> patterns -> unified fallbacks.
    std::string translate(std::string_view input, std::string_view scopeOverride = {});

    /// Zero-allocation fast-path variant: returns true and populates `out` only if translated.
    bool translateInto(std::string_view input, std::string& out, std::string_view scopeOverride = {});

    /// Looks up optional layout adjustment for a translated string.
    std::optional<LayoutOverride> getLayoutOverride(std::string_view text) const;

    /// Returns true if `text` is handled by <locale>.json (exact, scoped, patterns, or unified fallbacks).
    bool isKnownInJson(std::string_view text) const;

    /// Records a discovered untranslated UI string if eligible. Returns true if newly added.
    bool recordUntranslated(std::string_view text);

    /// Flushes any collected untranslated strings if there are unsaved entries.
    void flushUntranslatedIfDirty();

    /// Flushes any collected untranslated strings to a dated log file in untranslated_logs.
    void flushUntranslatedLog();

    /// Logs (once to console) if a string that exists in ko_KR.json was rendered in English due to a bypassed hook.
    void recordBypassedIfKnown(std::string_view text);

    std::size_t exactCount() const { return m_exact.size(); }
    std::size_t scopedCount() const { return m_scoped.size(); }
    std::size_t patternCount() const { return m_patterns.size(); }

private:
    TranslationManager() = default;

    struct PatternRule {
        std::regex regex;
        std::string replace;
        std::string literalPrefix;
        std::string requiredSubstr;
    };

    static bool shouldIgnoreUntranslated(std::string_view text);
    static void extractPatternHints(std::string_view regexText, std::string& outPrefix, std::string& outRequired);
    bool lookupExact(std::string_view input, std::string_view scope, std::string& out) const;
    bool tryTranslateCompactNumber(std::string_view input, std::string& out) const;
    bool tryTranslateDirect(
        std::string_view input,
        std::string& out,
        std::string_view scope,
        int patternDepth
    );
    bool tryTranslateColonPair(
        std::string_view input,
        std::string& out,
        std::string_view scope,
        int patternDepth
    );
    bool tryTranslateLineByLine(
        std::string_view input,
        std::string& out,
        std::string_view scope,
        int patternDepth
    );
    bool translateIntoImpl(
        std::string_view input,
        std::string& out,
        std::string_view scopeOverride,
        int patternDepth
    );

    bool m_enabled = true;
    bool m_loaded = false;
    bool m_logUntranslated = false;
    int m_numberDecimalPlaces = 1;
    std::string m_locale = "ko_KR";

    StringMap m_exact;
    std::unordered_map<std::string, StringMap, TransparentStringHash, std::equal_to<>> m_scoped;
    std::vector<PatternRule> m_patterns;
    LayoutMap m_layouts;
    std::unordered_set<std::string, TransparentStringHash, std::equal_to<>> m_patternMisses;

    std::mutex m_untranslatedMutex;
    std::unordered_set<std::string> m_untranslatedSeen;
    std::unordered_set<std::string> m_bypassedSeen;
    std::size_t m_untranslatedUnsaved = 0;
    std::string m_untranslatedLogFilename;
};

} // namespace kp
