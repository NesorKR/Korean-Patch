#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace kp {

/// Per-subsystem re-entrancy channels so hooking one renderer never silences unrelated child renderers.
enum class HookChannel : std::uint32_t {
    None            = 0,
    LabelBMFont     = 1u << 0,
    TextArea        = 1u << 1,
    MultilineFont   = 1u << 2,
    ButtonSprite    = 1u << 3,
    TextInput       = 1u << 4,
    GeodeLabel      = 1u << 5,
    GeodeMDTextArea = 1u << 6,
    GeodeSimpleText = 1u << 7,
    All             = 0xFFFFFFFFu,
};

constexpr HookChannel operator|(HookChannel a, HookChannel b) noexcept {
    return static_cast<HookChannel>(static_cast<std::uint32_t>(a) | static_cast<std::uint32_t>(b));
}

constexpr HookChannel operator&(HookChannel a, HookChannel b) noexcept {
    return static_cast<HookChannel>(static_cast<std::uint32_t>(a) & static_cast<std::uint32_t>(b));
}

/// Tracks active UI scope, user-content translation bypass, and per-channel hook re-entrancy on the current thread.
class TranslationContext {
public:
    class ScopeGuard {
    public:
        explicit ScopeGuard(std::string scope);
        ~ScopeGuard();

        ScopeGuard(ScopeGuard const&) = delete;
        ScopeGuard& operator=(ScopeGuard const&) = delete;
    private:
        bool m_pushed = false;
    };

    class SkipTranslationGuard {
    public:
        SkipTranslationGuard();
        ~SkipTranslationGuard();

        SkipTranslationGuard(SkipTranslationGuard const&) = delete;
        SkipTranslationGuard& operator=(SkipTranslationGuard const&) = delete;
    };

    class HookReentrancyGuard {
    public:
        explicit HookReentrancyGuard(HookChannel channel = HookChannel::All);
        ~HookReentrancyGuard();

        HookReentrancyGuard(HookReentrancyGuard const&) = delete;
        HookReentrancyGuard& operator=(HookReentrancyGuard const&) = delete;
    private:
        std::uint32_t m_prevMask = 0;
    };

    class SkipFontReplacementGuard {
    public:
        SkipFontReplacementGuard();
        ~SkipFontReplacementGuard();

        SkipFontReplacementGuard(SkipFontReplacementGuard const&) = delete;
        SkipFontReplacementGuard& operator=(SkipFontReplacementGuard const&) = delete;
    };

    /// Prevents translating exact matching proper nouns (e.g. a level name or username) within scope.
    class ProtectedStringGuard {
    public:
        explicit ProtectedStringGuard(std::string protectedText);
        ~ProtectedStringGuard();

        ProtectedStringGuard(ProtectedStringGuard const&) = delete;
        ProtectedStringGuard& operator=(ProtectedStringGuard const&) = delete;
    private:
        bool m_pushed = false;
    };

    static std::string_view currentScope();
    static bool shouldSkipTranslation();
    static bool shouldSkipFontReplacement();
    static bool inHook(HookChannel channel = HookChannel::All);
    static bool isProtectedString(std::string_view text);
};

} // namespace kp
