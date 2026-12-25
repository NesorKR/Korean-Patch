#include <Geode/Geode.hpp>
#include <Geode/modify/CCLabelBMFont.hpp>

#include "../../core/FontManager.hpp"
#include "../../core/TextPipeline.hpp"
#include "../../core/TranslationContext.hpp"
#include "../../core/TranslationManager.hpp"
#include "../../core/UntranslatedScanner.hpp"

using namespace geode::prelude;

namespace {
void applyLayoutOnLabel(cocos2d::CCLabelBMFont* label, std::optional<kp::LayoutOverride> const& layout, float baseScale) {
    if (!label || !layout) {
        return;
    }
    auto const& ov = *layout;
    float targetScale = ov.scaleMult ? (baseScale * (*ov.scaleMult)) : baseScale;
    if (ov.maxWidth && *ov.maxWidth > 0.f) {
        label->setScale(targetScale);
        label->limitLabelWidth(*ov.maxWidth, targetScale, 0.25f);
    } else {
        label->setScale(targetScale);
    }
}
} // namespace

// Note: setString(char const*) and setString(char const*, bool) are hooked explicitly in
// $on_mod(Loaded) below because Geode's $modify stores hooks in
// m_hooks["cocos2d::CCLabelBMFont::setString"], causing multiple setString overloads to overwrite
// each other (leaving only the empty unsigned short* overload enabled).
class $modify(KPLabelBMFontHook, cocos2d::CCLabelBMFont) {
    struct Fields {
        std::optional<kp::LayoutOverride> m_layout;
    };

    static cocos2d::CCLabelBMFont* createBatched(
        char const* str,
        char const* fntFile,
        cocos2d::CCArray* targetArray,
        int unk
    ) {
        if (kp::TranslationContext::inHook(kp::HookChannel::LabelBMFont)) {
            return CCLabelBMFont::createBatched(str, fntFile, targetArray, unk);
        }

        kp::ProcessedText processed = str
            ? kp::TextPipeline::process(str, fntFile)
            : kp::ProcessedText{};

        char const* fontToUse = fntFile;
        if (targetArray == nullptr && fntFile && !processed.resolvedFont.empty()) {
            fontToUse = processed.resolvedFont.c_str();
        }

        kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::LabelBMFont);
        auto* ret = CCLabelBMFont::createBatched(
            str ? (processed.translated ? processed.text.c_str() : str) : nullptr,
            fontToUse,
            targetArray,
            unk
        );
        if (!kp::TranslationContext::shouldSkipTranslation()) {
            kp::UntranslatedScanner::get().requestScan();
        }
        return ret;
    }

    bool initWithString(
        char const* theString,
        char const* fntFile,
        float width,
        cocos2d::CCTextAlignment alignment,
        cocos2d::CCPoint imageOffset
    ) {
        if (kp::TranslationContext::inHook(kp::HookChannel::LabelBMFont)) {
            if (theString && !kp::TranslationContext::shouldSkipFontReplacement()) {
                kp::TranslationManager::get().recordBypassedIfKnown(theString);
            }
            return CCLabelBMFont::initWithString(theString, fntFile, width, alignment, imageOffset);
        }

        kp::ProcessedText processed = theString
            ? kp::TextPipeline::process(theString, fntFile)
            : kp::ProcessedText{};

        m_fields->m_layout = processed.layout;

        kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::LabelBMFont);
        bool ok = CCLabelBMFont::initWithString(
            theString ? (processed.translated ? processed.text.c_str() : theString) : nullptr,
            fntFile ? (processed.resolvedFont.empty() ? fntFile : processed.resolvedFont.c_str()) : nullptr,
            width,
            alignment,
            imageOffset
        );
        if (ok) {
            applyLayoutOnLabel(this, m_fields->m_layout, this->getScale());
        }
        if (!kp::TranslationContext::shouldSkipTranslation()) {
            kp::UntranslatedScanner::get().requestScan();
        }
        return ok;
    }

    void setCString(char const* label) {
        if (kp::TranslationContext::inHook(kp::HookChannel::LabelBMFont) || !label) {
            if (label && !kp::TranslationContext::shouldSkipFontReplacement()) {
                kp::TranslationManager::get().recordBypassedIfKnown(label);
            }
            CCLabelBMFont::setCString(label);
            return;
        }
        this->setString(label);
    }

    void setScale(float scale) {
        if (kp::TranslationContext::inHook(kp::HookChannel::LabelBMFont) || !m_fields->m_layout) {
            CCLabelBMFont::setScale(scale);
            return;
        }

        kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::LabelBMFont);
        applyLayoutOnLabel(this, m_fields->m_layout, scale);
    }

    void setFntFile(char const* fntFile) {
        if (kp::TranslationContext::inHook(kp::HookChannel::LabelBMFont) || !fntFile) {
            CCLabelBMFont::setFntFile(fntFile);
            return;
        }

        char const* currentStr = this->getString();
        std::string resolved = kp::FontManager::get().resolveFontForText(
            fntFile,
            currentStr ? currentStr : ""
        );

        kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::LabelBMFont);
        CCLabelBMFont::setFntFile(resolved.c_str());
    }
};

namespace {
void (*s_origSetString1)(cocos2d::CCLabelBMFont*, char const*) = nullptr;
void (*s_origSetString2)(cocos2d::CCLabelBMFont*, char const*, bool) = nullptr;

void hookBMFontSetString1(cocos2d::CCLabelBMFont* rawSelf, char const* newString) {
    if (!rawSelf || !newString || kp::TranslationContext::inHook(kp::HookChannel::LabelBMFont)) {
        if (newString && !kp::TranslationContext::shouldSkipFontReplacement()) {
            kp::TranslationManager::get().recordBypassedIfKnown(newString);
        }
        s_origSetString1(rawSelf, newString);
        return;
    }

    auto* self = geode::addresser::rthunkAdjust(
        geode::modifier::Resolve<char const*>::func(&cocos2d::CCLabelBMFont::setString),
        rawSelf
    );

    std::string translated;
    bool changed = kp::TranslationManager::get().translateInto(newString, translated);
    std::string_view effectiveView = changed ? std::string_view(translated) : std::string_view(newString);

    auto layout = kp::TranslationManager::get().getLayoutOverride(effectiveView);
    static_cast<KPLabelBMFontHook*>(self)->m_fields->m_layout = layout;
    kp::TextPipeline::ensureBMFontForText(self, effectiveView);

    {
        kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::LabelBMFont);
        s_origSetString1(rawSelf, changed ? translated.c_str() : newString);
        applyLayoutOnLabel(self, layout, self->getScale());
    }
    if (!kp::TranslationContext::shouldSkipTranslation()) {
        kp::UntranslatedScanner::get().requestScan();
    }
}

void hookBMFontSetString2(cocos2d::CCLabelBMFont* rawSelf, char const* newString, bool needUpdateLabel) {
    if (!rawSelf || !newString || kp::TranslationContext::inHook(kp::HookChannel::LabelBMFont)) {
        if (newString && !kp::TranslationContext::shouldSkipFontReplacement()) {
            kp::TranslationManager::get().recordBypassedIfKnown(newString);
        }
        s_origSetString2(rawSelf, newString, needUpdateLabel);
        return;
    }

    auto* self = geode::addresser::rthunkAdjust(
        geode::modifier::Resolve<char const*, bool>::func(&cocos2d::CCLabelBMFont::setString),
        rawSelf
    );

    std::string translated;
    bool changed = kp::TranslationManager::get().translateInto(newString, translated);
    std::string_view effectiveView = changed ? std::string_view(translated) : std::string_view(newString);

    auto layout = kp::TranslationManager::get().getLayoutOverride(effectiveView);
    static_cast<KPLabelBMFontHook*>(self)->m_fields->m_layout = layout;
    kp::TextPipeline::ensureBMFontForText(self, effectiveView);

    {
        kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::LabelBMFont);
        s_origSetString2(rawSelf, changed ? translated.c_str() : newString, needUpdateLabel);
        if (needUpdateLabel) {
            applyLayoutOnLabel(self, layout, self->getScale());
        }
    }
    if (!kp::TranslationContext::shouldSkipTranslation()) {
        kp::UntranslatedScanner::get().requestScan();
    }
}
} // namespace

$on_mod(Loaded) {
    if (auto addr1 = geode::addresser::getVirtual(
            geode::modifier::Resolve<char const*>::func(&cocos2d::CCLabelBMFont::setString))) {
        if (auto res = Mod::get()->hook(
                reinterpret_cast<void*>(addr1),
                &hookBMFontSetString1,
                "cocos2d::CCLabelBMFont::setString(char const*)",
                tulip::hook::TulipConvention::Thiscall
            )) {
            s_origSetString1 = reinterpret_cast<void (*)(cocos2d::CCLabelBMFont*, char const*)>(
                res.unwrap()->getAddress()
            );
        } else {
            log::warn("Failed to hook CCLabelBMFont::setString(char const*): {}", res.unwrapErr());
        }
    } else {
        log::warn("Failed to resolve address for CCLabelBMFont::setString(char const*)");
    }

    if (auto addr2 = geode::addresser::getVirtual(
            geode::modifier::Resolve<char const*, bool>::func(&cocos2d::CCLabelBMFont::setString))) {
        if (auto res = Mod::get()->hook(
                reinterpret_cast<void*>(addr2),
                &hookBMFontSetString2,
                "cocos2d::CCLabelBMFont::setString(char const*, bool)",
                tulip::hook::TulipConvention::Thiscall
            )) {
            s_origSetString2 = reinterpret_cast<void (*)(cocos2d::CCLabelBMFont*, char const*, bool)>(
                res.unwrap()->getAddress()
            );
        } else {
            log::warn("Failed to hook CCLabelBMFont::setString(char const*, bool): {}", res.unwrapErr());
        }
    } else {
        log::warn("Failed to resolve address for CCLabelBMFont::setString(char const*, bool)");
    }
}
