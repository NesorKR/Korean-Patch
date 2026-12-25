#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/MDTextArea.hpp>
#include <Geode/ui/TextArea.hpp>
#include <Geode/ui/TextInput.hpp>

#include "../../core/FontManager.hpp"
#include "../../core/TextPipeline.hpp"
#include "../../core/TranslationContext.hpp"
#include "../../core/TranslationManager.hpp"
#include "../../core/UntranslatedScanner.hpp"
#include "../../utils/StringUtils.hpp"

template <>
inline geode::Label* geode::addresser::cachedInstance<geode::Label>() {
    static auto ret = new geode::Label();
    return ret;
}

using namespace geode::prelude;

namespace {

constexpr float kLocalizedMdScaleBoost = 2.0f;

void applyLocalizedFontsToConfig(geode::MDConfig& config, std::string_view text) {
    auto* bmp = kp::TextPipeline::loadLocalizedFallbackGeodeFont(text);
    if (!bmp) {
        return;
    }
    config.setFontRegular(bmp);
    config.setFontBold(bmp);
    config.setFontItalic(bmp);
    config.setFontBoldItalic(bmp);
    config.setFontMono(bmp);
    // mdFont is tuned for a 0.5 scale; the Hangul chatFont renders visibly smaller at that scale.
    config.setFontScale(config.getFontScale() * kLocalizedMdScaleBoost);
}

bool (*s_origLabelInitWithString)(geode::Label*, std::string, geode::BitmapFont*) = nullptr;
void (*s_origLabelSetText)(geode::Label*, std::string) = nullptr;
void (*s_origLabelSetRichText)(geode::Label*, std::string) = nullptr;
void (*s_origLabelSetString)(geode::Label*, char const*) = nullptr;

bool (*s_origMDTextAreaInit)(geode::MDTextArea*, std::string, float, geode::MDConfig) = nullptr;
bool (*s_origMDTextAreaInitClipped)(geode::MDTextArea*, std::string, cocos2d::CCSize, geode::MDConfig) = nullptr;
void (*s_origMDTextAreaSetText)(geode::MDTextArea*, std::string) = nullptr;

bool (*s_origSimpleTextAreaInit)(geode::SimpleTextArea*, std::string, geode::BitmapFont*, float, float, bool) = nullptr;
void (*s_origSimpleTextAreaSetText)(geode::SimpleTextArea*, std::string) = nullptr;

void (*s_origGeodeTextInputSetString)(geode::TextInput*, std::string_view, bool) = nullptr;

bool hookLabelInitWithString(geode::Label* self, std::string text, geode::BitmapFont* font) {
    if (kp::TranslationContext::inHook(kp::HookChannel::GeodeLabel)) {
        return s_origLabelInitWithString(self, std::move(text), font);
    }
    kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::GeodeLabel);

    std::string translated = kp::TranslationManager::get().translate(text, "GeodeLabel");
    geode::BitmapFont* resolvedFont = kp::TextPipeline::resolveGeodeFont(font, translated);
    bool swappedPrimary = (resolvedFont != font);

    if (!s_origLabelInitWithString(self, translated, resolvedFont)) {
        return false;
    }

    if (!swappedPrimary) {
        if (auto* fallback = kp::TextPipeline::loadLocalizedFallbackGeodeFont(translated)) {
            self->registerFont(fallback);
        }
    }
    kp::UntranslatedScanner::get().requestScan();
    return true;
}

void hookLabelSetText(geode::Label* self, std::string text) {
    if (kp::TranslationContext::inHook(kp::HookChannel::GeodeLabel)) {
        s_origLabelSetText(self, std::move(text));
        return;
    }
    kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::GeodeLabel);

    std::string translated = kp::TranslationManager::get().translate(text, "GeodeLabel");
    kp::TextPipeline::applyGeodeFontToLabel(self, translated);
    s_origLabelSetText(self, std::move(translated));
    kp::UntranslatedScanner::get().requestScan();
}

void hookLabelSetRichText(geode::Label* self, std::string text) {
    if (kp::TranslationContext::inHook(kp::HookChannel::GeodeLabel)) {
        s_origLabelSetRichText(self, std::move(text));
        return;
    }
    kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::GeodeLabel);

    std::string translated = kp::TranslationManager::get().translate(text, "GeodeLabel");
    kp::TextPipeline::applyGeodeFontToLabel(self, translated);
    s_origLabelSetRichText(self, std::move(translated));
    kp::UntranslatedScanner::get().requestScan();
}

void hookLabelSetString(geode::Label* rawSelf, char const* label) {
    if (!label || kp::TranslationContext::inHook(kp::HookChannel::GeodeLabel)) {
        s_origLabelSetString(rawSelf, label);
        return;
    }
    kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::GeodeLabel);

    auto* self = geode::addresser::rthunkAdjust(&geode::Label::setString, rawSelf);
    std::string translated = kp::TranslationManager::get().translate(label, "GeodeLabel");
    kp::TextPipeline::applyGeodeFontToLabel(self, translated);
    s_origLabelSetString(rawSelf, translated.c_str());
    kp::UntranslatedScanner::get().requestScan();
}

bool hookMDTextAreaInit(geode::MDTextArea* self, std::string str, float maxWidth, geode::MDConfig config) {
    if (kp::TranslationContext::inHook(kp::HookChannel::GeodeMDTextArea)) {
        return s_origMDTextAreaInit(self, std::move(str), maxWidth, std::move(config));
    }
    kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::GeodeMDTextArea);

    std::string translated;
    bool wholeTranslated = kp::TranslationManager::get().translateInto(str, translated, "MDTextArea");
    std::string effective = wholeTranslated ? std::move(translated) : std::move(str);

    if (wholeTranslated) {
        applyLocalizedFontsToConfig(config, effective);
        kp::TranslationContext::SkipTranslationGuard skipChildren;
        bool ok = s_origMDTextAreaInit(self, std::move(effective), maxWidth, std::move(config));
        if (ok) {
            kp::UntranslatedScanner::get().requestScan();
        }
        return ok;
    }

    // Whole markdown document didn't translate as one entry: let child geode::Label hooks
    // translate individual headings, paragraphs, and links without being silenced by HookChannel!
    bool ok = s_origMDTextAreaInit(self, std::move(effective), maxWidth, std::move(config));
    if (ok) {
        kp::UntranslatedScanner::get().requestScan();
    }
    return ok;
}

bool hookMDTextAreaInitClipped(
    geode::MDTextArea* self,
    std::string str,
    cocos2d::CCSize size,
    geode::MDConfig config
) {
    if (kp::TranslationContext::inHook(kp::HookChannel::GeodeMDTextArea)) {
        return s_origMDTextAreaInitClipped(self, std::move(str), size, std::move(config));
    }
    kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::GeodeMDTextArea);

    std::string translated;
    bool wholeTranslated = kp::TranslationManager::get().translateInto(str, translated, "MDTextArea");
    std::string effective = wholeTranslated ? std::move(translated) : std::move(str);

    if (wholeTranslated) {
        applyLocalizedFontsToConfig(config, effective);
        kp::TranslationContext::SkipTranslationGuard skipChildren;
        bool ok = s_origMDTextAreaInitClipped(self, std::move(effective), size, std::move(config));
        if (ok) {
            kp::UntranslatedScanner::get().requestScan();
        }
        return ok;
    }

    bool ok = s_origMDTextAreaInitClipped(self, std::move(effective), size, std::move(config));
    if (ok) {
        kp::UntranslatedScanner::get().requestScan();
    }
    return ok;
}

void hookMDTextAreaSetText(geode::MDTextArea* self, std::string text) {
    if (kp::TranslationContext::inHook(kp::HookChannel::GeodeMDTextArea)) {
        s_origMDTextAreaSetText(self, std::move(text));
        return;
    }
    kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::GeodeMDTextArea);

    std::string translated;
    bool wholeTranslated = kp::TranslationManager::get().translateInto(text, translated, "MDTextArea");
    if (wholeTranslated) {
        kp::TranslationContext::SkipTranslationGuard skipChildren;
        s_origMDTextAreaSetText(self, std::move(translated));
    } else {
        s_origMDTextAreaSetText(self, std::move(text));
    }
    kp::UntranslatedScanner::get().requestScan();
}

bool hookSimpleTextAreaInit(
    geode::SimpleTextArea* self,
    std::string text,
    geode::BitmapFont* font,
    float scale,
    float width,
    bool artificialWidth
) {
    if (kp::TranslationContext::inHook(kp::HookChannel::GeodeSimpleText)) {
        return s_origSimpleTextAreaInit(self, std::move(text), font, scale, width, artificialWidth);
    }
    kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::GeodeSimpleText);

    std::string translated = kp::TranslationManager::get().translate(text, "GeodeLabel");
    geode::BitmapFont* resolvedFont = kp::TextPipeline::resolveGeodeFont(font, translated);

    kp::TranslationContext::SkipTranslationGuard skipWrappedLines;
    bool ok = s_origSimpleTextAreaInit(self, std::move(translated), resolvedFont, scale, width, artificialWidth);
    if (ok) {
        kp::UntranslatedScanner::get().requestScan();
    }
    return ok;
}

void hookSimpleTextAreaSetText(geode::SimpleTextArea* self, std::string text) {
    if (kp::TranslationContext::inHook(kp::HookChannel::GeodeSimpleText)) {
        s_origSimpleTextAreaSetText(self, std::move(text));
        return;
    }
    kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::GeodeSimpleText);

    std::string translated = kp::TranslationManager::get().translate(text, "GeodeLabel");
    if (auto* curFont = self->getFont()) {
        if (auto* swapped = kp::TextPipeline::resolveGeodeFont(curFont, translated); swapped && swapped != curFont) {
            self->setFont(swapped);
        }
    }

    kp::TranslationContext::SkipTranslationGuard skipWrappedLines;
    s_origSimpleTextAreaSetText(self, std::move(translated));
    kp::UntranslatedScanner::get().requestScan();
}

void hookGeodeTextInputSetString(geode::TextInput* self, std::string_view str, bool triggerCallback) {
    // Never translate user-entered text in Geode TextInput (placeholders & captions still translate via geode::Label).
    kp::TranslationContext::SkipTranslationGuard skipGuard;
    s_origGeodeTextInputSetString(self, str, triggerCallback);
}

template <class FnPtr, class HookFn>
void installHook(char const* name, FnPtr fn, HookFn detour, HookFn* origOut) {
    auto addr = geode::addresser::getNonVirtual(fn);
    auto res = Mod::get()->hook(reinterpret_cast<void*>(addr), detour, name);
    if (!res) {
        log::warn("Failed to hook {}: {}", name, res.unwrapErr());
        return;
    }
    auto* hook = res.unwrap();
    *origOut = reinterpret_cast<HookFn>(hook->getAddress());
}

struct LabelAccessor : geode::Label {
    using geode::Label::initWithString;
};

struct MDTextAreaAccessor : geode::MDTextArea {
    using geode::MDTextArea::init;
    using geode::MDTextArea::initClipped;
};

struct SimpleTextAreaAccessor : geode::SimpleTextArea {
    using geode::SimpleTextArea::init;
};

} // namespace

$on_mod(Loaded) {
    installHook(
        "geode::Label::initWithString",
        static_cast<bool (geode::Label::*)(std::string, geode::BitmapFont*)>(&LabelAccessor::initWithString),
        &hookLabelInitWithString,
        &s_origLabelInitWithString
    );
    installHook(
        "geode::Label::setText",
        &geode::Label::setText,
        &hookLabelSetText,
        &s_origLabelSetText
    );
    installHook(
        "geode::Label::setRichText",
        &geode::Label::setRichText,
        &hookLabelSetRichText,
        &s_origLabelSetRichText
    );
    if (auto addr = geode::addresser::getVirtual(&geode::Label::setString)) {
        if (auto res = Mod::get()->hook(reinterpret_cast<void*>(addr), &hookLabelSetString, "geode::Label::setString")) {
            s_origLabelSetString = reinterpret_cast<void (*)(geode::Label*, char const*)>(res.unwrap()->getAddress());
        } else {
            log::warn("Failed to hook geode::Label::setString: {}", res.unwrapErr());
        }
    } else {
        log::warn("Failed to resolve address for geode::Label::setString");
    }

    installHook(
        "geode::MDTextArea::init",
        &MDTextAreaAccessor::init,
        &hookMDTextAreaInit,
        &s_origMDTextAreaInit
    );
    installHook(
        "geode::MDTextArea::initClipped",
        &MDTextAreaAccessor::initClipped,
        &hookMDTextAreaInitClipped,
        &s_origMDTextAreaInitClipped
    );
    installHook(
        "geode::MDTextArea::setText",
        &geode::MDTextArea::setText,
        &hookMDTextAreaSetText,
        &s_origMDTextAreaSetText
    );

    installHook(
        "geode::SimpleTextArea::init",
        &SimpleTextAreaAccessor::init,
        &hookSimpleTextAreaInit,
        &s_origSimpleTextAreaInit
    );
    installHook(
        "geode::SimpleTextArea::setText",
        &geode::SimpleTextArea::setText,
        &hookSimpleTextAreaSetText,
        &s_origSimpleTextAreaSetText
    );

    installHook(
        "geode::TextInput::setString",
        &geode::TextInput::setString,
        &hookGeodeTextInputSetString,
        &s_origGeodeTextInputSetString
    );
}
