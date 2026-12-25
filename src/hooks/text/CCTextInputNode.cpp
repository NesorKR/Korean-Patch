#include <Geode/Geode.hpp>
#include <Geode/modify/CCTextInputNode.hpp>

#include "../../core/FontManager.hpp"
#include "../../core/TextPipeline.hpp"
#include "../../core/TranslationContext.hpp"
#include "../../core/TranslationManager.hpp"

using namespace geode::prelude;

class $modify(KPTextInputNodeHook, CCTextInputNode) {
    bool init(
        float width,
        float height,
        char const* placeholder,
        char const* textFont,
        int fontSize,
        char const* labelFont
    ) {
        if (kp::TranslationContext::inHook(kp::HookChannel::TextInput)) {
            return CCTextInputNode::init(width, height, placeholder, textFont, fontSize, labelFont);
        }

        kp::ProcessedText processed = placeholder
            ? kp::TextPipeline::process(placeholder, labelFont)
            : kp::ProcessedText{};

        kp::TranslationContext::HookReentrancyGuard hookGuard(kp::HookChannel::TextInput);
        kp::TranslationContext::SkipTranslationGuard skipGuard;
        return CCTextInputNode::init(
            width,
            height,
            placeholder ? processed.text.c_str() : nullptr,
            textFont,
            fontSize,
            labelFont ? (processed.resolvedFont.empty() ? labelFont : processed.resolvedFont.c_str()) : nullptr
        );
    }

    bool isInputEmpty() const {
        if (!this->m_textField) {
            return true;
        }
        char const* raw = this->m_textField->getString();
        return !raw || raw[0] == '\0';
    }

    void ensurePlaceholderTranslatedAndFont() {
        if (!this->m_caption.empty() && !kp::TranslationContext::shouldSkipTranslation()) {
            std::string translatedCaption;
            if (kp::TranslationManager::get().translateInto(this->m_caption, translatedCaption)) {
                this->m_caption = std::move(translatedCaption);
            }
        }
        kp::TextPipeline::ensureBMFontForText(this->m_textLabel, this->m_caption);
    }

    void updateLabel(std::string text) {
        if (isInputEmpty()) {
            if (text.empty()) {
                ensurePlaceholderTranslatedAndFont();
            } else if (text != " ") {
                if (!kp::TranslationContext::shouldSkipTranslation()) {
                    std::string translated;
                    if (kp::TranslationManager::get().translateInto(text, translated)) {
                        text = std::move(translated);
                        this->m_caption = text;
                    }
                }
                kp::TextPipeline::ensureBMFontForText(this->m_textLabel, text);
            }
        } else {
            // User-entered text: no translation, but the label font must still follow the content
            // (e.g. Hangul typed into a field whose font resolved to vanilla chatFont.fnt).
            kp::TextPipeline::ensureBMFontForText(this->m_textLabel, text);
        }
        // Never translate user-entered text inside input fields; placeholders were translated above or in init().
        kp::TranslationContext::SkipTranslationGuard skipGuard;
        CCTextInputNode::updateLabel(std::move(text));
    }

    void refreshLabel() {
        if (this->m_textField && isInputEmpty()) {
            ensurePlaceholderTranslatedAndFont();
        }
        CCTextInputNode::refreshLabel();
    }

    void updateDefaultFontValues(std::string font) {
        // GD compares font == "chatFont.fnt" to choose cursor offsets (-0.5 / 5.0 vs 1.5 / 20.0);
        // keep the vanilla GD font name so resolved locale paths don't break cursor alignment.
        std::string original = kp::FontManager::get().unwrapOriginalFont(font.c_str());
        if (original.find("chatFont") != std::string::npos) {
            original = "chatFont.fnt";
        }
        kp::TranslationContext::HookReentrancyGuard hookGuard(kp::HookChannel::TextInput);
        CCTextInputNode::updateDefaultFontValues(std::move(original));
    }
};
