#include "TranslationContext.hpp"

#include <vector>

namespace kp {

namespace {
struct ThreadContextState {
    std::vector<std::string> scopeStack;
    std::vector<std::string> protectedStrings;
    int skipDepth = 0;
    int skipFontDepth = 0;
    std::uint32_t hookMask = 0;
};

ThreadContextState& getState() {
    static thread_local ThreadContextState state;
    return state;
}
} // namespace

TranslationContext::ScopeGuard::ScopeGuard(std::string scope) {
    if (!scope.empty()) {
        getState().scopeStack.push_back(std::move(scope));
        m_pushed = true;
    }
}

TranslationContext::ScopeGuard::~ScopeGuard() {
    if (m_pushed) {
        auto& stack = getState().scopeStack;
        if (!stack.empty()) {
            stack.pop_back();
        }
    }
}

TranslationContext::SkipTranslationGuard::SkipTranslationGuard() {
    ++getState().skipDepth;
}

TranslationContext::SkipTranslationGuard::~SkipTranslationGuard() {
    auto& depth = getState().skipDepth;
    if (depth > 0) {
        --depth;
    }
}

TranslationContext::HookReentrancyGuard::HookReentrancyGuard(HookChannel channel) {
    auto& state = getState();
    m_prevMask = state.hookMask;
    state.hookMask |= static_cast<std::uint32_t>(channel);
}

TranslationContext::HookReentrancyGuard::~HookReentrancyGuard() {
    getState().hookMask = m_prevMask;
}

TranslationContext::SkipFontReplacementGuard::SkipFontReplacementGuard() {
    ++getState().skipFontDepth;
}

TranslationContext::SkipFontReplacementGuard::~SkipFontReplacementGuard() {
    auto& depth = getState().skipFontDepth;
    if (depth > 0) {
        --depth;
    }
}

std::string_view TranslationContext::currentScope() {
    auto const& stack = getState().scopeStack;
    if (stack.empty()) {
        return {};
    }
    return stack.back();
}

bool TranslationContext::shouldSkipTranslation() {
    return getState().skipDepth > 0;
}

bool TranslationContext::shouldSkipFontReplacement() {
    return getState().skipFontDepth > 0;
}

bool TranslationContext::inHook(HookChannel channel) {
    return (getState().hookMask & static_cast<std::uint32_t>(channel)) != 0;
}

TranslationContext::ProtectedStringGuard::ProtectedStringGuard(std::string protectedText) {
    if (!protectedText.empty()) {
        getState().protectedStrings.push_back(std::move(protectedText));
        m_pushed = true;
    }
}

TranslationContext::ProtectedStringGuard::~ProtectedStringGuard() {
    if (m_pushed) {
        auto& list = getState().protectedStrings;
        if (!list.empty()) {
            list.pop_back();
        }
    }
}

bool TranslationContext::isProtectedString(std::string_view text) {
    for (auto const& item : getState().protectedStrings) {
        if (item == text) {
            return true;
        }
    }
    return false;
}

} // namespace kp
