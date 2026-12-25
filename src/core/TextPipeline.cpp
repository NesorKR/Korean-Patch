#include "TextPipeline.hpp"

#include "FontManager.hpp"
#include "TranslationContext.hpp"
#include "../utils/StringUtils.hpp"

using namespace geode::prelude;

namespace kp {

ProcessedText TextPipeline::process(
    std::string_view input,
    char const* originalFont,
    std::string_view scopeOverride
) {
    ProcessedText out;
    if (!input.empty()) {
        std::string translated;
        if (TranslationManager::get().translateInto(input, translated, scopeOverride)) {
            out.text = std::move(translated);
            out.translated = true;
        } else {
            out.text.assign(input);
        }
    }

    out.layout = TranslationManager::get().getLayoutOverride(out.text);

    if (originalFont && originalFont[0] != '\0') {
        out.resolvedFont = FontManager::get().resolveFontForText(originalFont, out.text);
    }

    return out;
}

void TextPipeline::ensureBMFontForText(cocos2d::CCLabelBMFont* label, std::string_view text) {
    if (!label || label->getIsBatched()) {
        return;
    }
    char const* currentFont = label->getFntFile();
    if (!currentFont || currentFont[0] == '\0') {
        return;
    }
    std::string resolved = FontManager::get().resolveFontForText(currentFont, text);
    if (!resolved.empty() && resolved != currentFont) {
        TranslationContext::HookReentrancyGuard guard(HookChannel::LabelBMFont);
        label->setFntFile(resolved.c_str());
    }
}

bool TextPipeline::translateBMFontInPlace(cocos2d::CCLabelBMFont* label, std::string_view scopeOverride) {
    if (!label || label->getIsBatched()) {
        return false;
    }
    char const* raw = label->getString();
    if (!raw || raw[0] == '\0') {
        return false;
    }
    std::string translated;
    if (!TranslationManager::get().translateInto(raw, translated, scopeOverride)) {
        return false;
    }
    ensureBMFontForText(label, translated);
    TranslationContext::HookReentrancyGuard guard(HookChannel::LabelBMFont);
    label->setString(translated.c_str());
    return true;
}

geode::BitmapFont* TextPipeline::loadLocalizedFallbackGeodeFont(std::string_view text) {
    auto& fm = FontManager::get();
    if (!fm.shouldReplaceFonts() || !kp::utils::containsLocalizedScript(text)) {
        return nullptr;
    }
    std::string fallback = fm.resolveFontForText("chatFont.fnt", text);
    if (fallback.empty() || fallback == "chatFont.fnt") {
        fallback = fm.resolveFontForText("bigFont.fnt", text);
    }
    if (fallback.empty() || fallback == "chatFont.fnt" || fallback == "bigFont.fnt") {
        return nullptr;
    }
    return geode::BitmapFont::load(fallback);
}

geode::BitmapFont* TextPipeline::resolveGeodeFont(geode::BitmapFont* currentFont, std::string_view text) {
    auto& fm = FontManager::get();
    if (!currentFont || !fm.shouldReplaceFonts()) {
        return currentFont;
    }
    std::string fontFile(currentFont->getFontFile());
    std::string resolved = fm.resolveFontForText(fontFile.c_str(), text);
    if (!resolved.empty() && resolved != fontFile) {
        if (auto* bmp = geode::BitmapFont::load(resolved)) {
            return bmp;
        }
    }
    return currentFont;
}

void TextPipeline::applyGeodeFontToLabel(geode::Label* label, std::string_view text) {
    if (!label || !FontManager::get().shouldReplaceFonts()) {
        return;
    }
    if (auto* primary = label->getFont(0)) {
        if (auto* swapped = resolveGeodeFont(primary, text); swapped && swapped != primary) {
            label->setFont(swapped, 0);
            return;
        }
    }
    if (auto* fallback = loadLocalizedFallbackGeodeFont(text)) {
        label->registerFont(fallback);
    }
}

} // namespace kp
