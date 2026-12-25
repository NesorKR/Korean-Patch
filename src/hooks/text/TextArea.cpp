#include <Geode/Geode.hpp>
#include <Geode/binding/EmoteSprite.hpp>
#include <Geode/binding/EmoteToken.hpp>
#include <Geode/cocos/robtop/sprite_nodes/CCFontSprite.h>
#include <Geode/modify/MultilineBitmapFont.hpp>
#include <Geode/modify/TextArea.hpp>

#include "../../core/FontManager.hpp"
#include "../../core/TextPipeline.hpp"
#include "../../core/TranslationContext.hpp"
#include "../../core/TranslationManager.hpp"
#include "../../core/UntranslatedScanner.hpp"
#include "../../utils/StringUtils.hpp"
#include "TextHooks.hpp"

#include <regex>

using namespace geode::prelude;

namespace {
bool hasNonAscii(std::string_view text) {
    for (unsigned char ch : text) {
        if (ch >= 0x80) {
            return true;
        }
    }
    return false;
}

std::regex const& getStyleTagRegex() {
    static std::regex const kTagRegex(
        "(<c[^>]*>)|(</c>)|(<d[^>]*>)|(<s[^>]*>)|(</s>)|(<i[^>]*>)|(</i>)"
    );
    return kTagRegex;
}

struct WrapStep {
    std::size_t inputStart = 0;
    std::size_t inputEnd = 0;
    uint32_t cp = 0;
};

std::size_t pickWrapBreakStep(std::vector<WrapStep> const& steps, std::size_t lastFitStep) {
    if (lastFitStep == 0 || steps.empty()) {
        return 0;
    }

    auto findPrevSpaceAfter = [&](std::size_t minStep, auto pred) -> std::optional<std::size_t> {
        for (std::size_t i = lastFitStep; i >= minStep; --i) {
            if (steps[i].cp == ' ' && i > 0 && pred(steps[i - 1].cp)) {
                return i;
            }
            if (i == 0) break;
        }
        return std::nullopt;
    };

    // Priority 1: sentence end ('. ', '? ', '! ')
    if (auto pos = findPrevSpaceAfter(
            (lastFitStep * 35) / 100,
            [](uint32_t c) { return c == '.' || c == '?' || c == '!'; })) {
        return *pos;
    }

    // Priority 2: clause comma (', ')
    if (auto pos = findPrevSpaceAfter(
            (lastFitStep * 40) / 100,
            [](uint32_t c) { return c == ','; })) {
        return *pos;
    }

    // Priority 3: word space (' ')
    if (auto pos = findPrevSpaceAfter(
            (lastFitStep * 45) / 100,
            [](uint32_t) { return true; })) {
        return *pos;
    }

    return lastFitStep;
}

std::string wrapTextForMaxWidth(
    std::string const& input,
    std::string const& fontName,
    float maxWidth,
    float scale,
    bool parseStyleTags,
    int maxEmoji,
    float maxEmoteAspect
) {
    if (input.empty() || maxWidth <= 0.0f || fontName.empty()) {
        return input;
    }

    kp::TranslationContext::HookReentrancyGuard hookGuard(kp::HookChannel::LabelBMFont);
    kp::TranslationContext::SkipTranslationGuard skipGuard;

    auto* probe = cocos2d::CCLabelBMFont::create("", fontName.c_str());
    if (!probe) {
        return input;
    }
    probe->setScale(scale > 0.0f ? scale : 1.0f);

    std::vector<EmoteToken> emoteTokens;
    if (maxEmoji > 0 && input.find(':') != std::string::npos) {
        EmoteSprite::parseTokens(input, &emoteTokens, maxEmoji);
    }
    std::size_t tokenIdx = 0;

    std::string result;
    result.reserve(input.size() + 16);

    std::size_t lineStartInput = 0;
    std::size_t pos = 0;
    std::string visibleLine;
    std::vector<WrapStep> steps;

    auto const& tagRegex = getStyleTagRegex();

    while (pos < input.size()) {
        if (parseStyleTags && input[pos] == '<') {
            std::cmatch match;
            if (std::regex_search(
                    input.c_str() + pos,
                    input.c_str() + input.size(),
                    match,
                    tagRegex,
                    std::regex_constants::match_continuous
                )) {
                pos += static_cast<std::size_t>(match.length());
                continue;
            }
        }

        std::size_t nextPos = pos;
        while (tokenIdx < emoteTokens.size() && emoteTokens[tokenIdx].m_start < pos) {
            ++tokenIdx;
        }
        if (tokenIdx < emoteTokens.size() && pos == emoteTokens[tokenIdx].m_start) {
            auto const& tok = emoteTokens[tokenIdx];
            // EmoteToken::m_end stores the token byte length, not an end offset.
            std::size_t tokLen = std::min(tok.m_end, input.size() - tok.m_start);
            if (tokLen > 0) {
                std::vector<EmoteToken> single{EmoteToken{0, tokLen, tok.m_def}};
                std::string placeholder = EmoteSprite::replaceTokens(
                    input.substr(tok.m_start, tokLen), single, maxEmoteAspect
                );
                uint32_t phCp = (!placeholder.empty())
                    ? static_cast<unsigned char>(placeholder[0])
                    : 0x7Fu;
                if (placeholder.empty()) {
                    placeholder.push_back(static_cast<char>(0x7F));
                }
                visibleLine.append(placeholder);
                steps.push_back(WrapStep{tok.m_start, tok.m_start + tokLen, phCp});
                ++tokenIdx;
                nextPos = tok.m_start + tokLen;
            } else {
                ++tokenIdx;
                ++nextPos;
            }
        } else {
            std::string_view rem(input.c_str() + pos, input.size() - pos);
            char const* prevBegin = rem.data();
            uint32_t cp = 0;
            if (!kp::utils::decodeNextUtf8(rem, cp)) {
                break;
            }
            std::size_t charLen = static_cast<std::size_t>(rem.data() - prevBegin);
            std::size_t charStart = pos;
            std::size_t charEnd = pos + charLen;

            if (cp == '\n') {
                result.append(input, lineStartInput, charEnd - lineStartInput);
                lineStartInput = charEnd;
                pos = charEnd;
                visibleLine.clear();
                steps.clear();
                continue;
            }

            visibleLine.append(input, charStart, charLen);
            steps.push_back(WrapStep{charStart, charEnd, cp});
            nextPos = charEnd;
        }

        probe->setString(visibleLine.c_str());
        if (probe->getScaledContentSize().width > maxWidth && steps.size() > 1) {
            std::size_t lastFitStep = steps.size() - 2;
            std::size_t breakStep = pickWrapBreakStep(steps, lastFitStep);
            auto const& br = steps[breakStep];
            std::size_t copyEnd = (br.cp == ' ') ? br.inputStart : br.inputEnd;

            result.append(input, lineStartInput, copyEnd - lineStartInput);
            result.push_back('\n');
            lineStartInput = br.inputEnd;

            pos = lineStartInput;
            tokenIdx = 0;
            visibleLine.clear();
            steps.clear();
            continue;
        }

        pos = nextPos;
    }

    if (lineStartInput < input.size()) {
        result.append(input, lineStartInput, input.size() - lineStartInput);
    }

    return result;
}
} // namespace

class $modify(KPTextAreaHook, TextArea) {
    struct Fields {
        std::string m_rawText;
    };

    static TextArea* create(
        std::string str,
        char const* font,
        float scale,
        float width,
        cocos2d::CCPoint anchor,
        float lineHeight,
        bool disableColor,
        int maxEmoji
    ) {
        if (kp::TranslationContext::inHook(kp::HookChannel::TextArea)) {
            std::string raw = str;
            auto* ret = TextArea::create(
                std::move(str), font, scale, width, anchor, lineHeight, disableColor, maxEmoji
            );
            if (ret) {
                static_cast<KPTextAreaHook*>(ret)->m_fields->m_rawText = std::move(raw);
            }
            return ret;
        }

        kp::ProcessedText processed = kp::TextPipeline::process(str, font);
        std::string raw = processed.text;

        kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::TextArea);
        kp::TranslationContext::SkipTranslationGuard skipGuard;
        auto* ret = TextArea::create(
            std::move(processed.text),
            font ? (processed.resolvedFont.empty() ? font : processed.resolvedFont.c_str()) : nullptr,
            scale,
            width,
            anchor,
            lineHeight,
            disableColor,
            maxEmoji
        );
        if (ret) {
            static_cast<KPTextAreaHook*>(ret)->m_fields->m_rawText = std::move(raw);
        }
        kp::UntranslatedScanner::get().requestScan();
        return ret;
    }

    void setString(std::string text) {
        if (kp::TranslationContext::inHook(kp::HookChannel::TextArea)) {
            m_fields->m_rawText = text;
            TextArea::setString(std::move(text));
            return;
        }

        char const* curFont = this->m_fontFile.empty() ? nullptr : this->m_fontFile.c_str();
        kp::ProcessedText processed = kp::TextPipeline::process(text, curFont);
        m_fields->m_rawText = processed.text;
        if (!processed.resolvedFont.empty()) {
            this->m_fontFile = std::move(processed.resolvedFont);
        }

        kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::TextArea);
        kp::TranslationContext::SkipTranslationGuard skipGuard;
        TextArea::setString(std::move(processed.text));
        kp::UntranslatedScanner::get().requestScan();
    }
};

class $modify(KPMultilineBitmapFontHook, MultilineBitmapFont) {
    struct Fields {
        float m_textScale = 1.0f;
        std::string m_fontName;
        float m_maxWidth = 0.0f;
        std::string m_rawText;
    };

    std::string readColorInfo(std::string text) {
        if (!hasNonAscii(text)) {
            return MultilineBitmapFont::readColorInfo(std::move(text));
        }

        // Fast path: without style tags, return UTF-8 text verbatim instead of corrupting non-ASCII chars.
        if (text.find('<') == std::string::npos) {
            return text;
        }

        // Map every multi-byte UTF-8 codepoint to a single ASCII placeholder so GD's byte-indexed
        // color/delay/shake tag parser populates m_specialDescriptors with exact character indices,
        // while returning the tag-stripped UTF-8 text for rendering.
        std::string asciiMapped;
        asciiMapped.reserve(text.size());

        std::string_view cursor = text;
        uint32_t cp = 0;
        while (kp::utils::decodeNextUtf8(cursor, cp)) {
            asciiMapped.push_back(cp < 0x80 ? static_cast<char>(cp) : 'W');
        }

        MultilineBitmapFont::readColorInfo(std::move(asciiMapped));
        return std::regex_replace(text, getStyleTagRegex(), "");
    }

    bool initWithFont(
        char const* font,
        std::string text,
        float scale,
        float width,
        cocos2d::CCPoint anchor,
        int height,
        bool disableColor,
        bool p7,
        int p8,
        float p9
    ) {
        std::string processedText;
        std::string resolvedFont;
        if (kp::TranslationContext::inHook(kp::HookChannel::MultilineFont)) {
            processedText = std::move(text);
            if (font) {
                resolvedFont = font;
            }
        } else {
            kp::ProcessedText processed = kp::TextPipeline::process(text, font);
            processedText = std::move(processed.text);
            resolvedFont = processed.resolvedFont.empty() && font
                ? std::string(font)
                : std::move(processed.resolvedFont);
        }

        m_fields->m_textScale = scale;
        m_fields->m_fontName = resolvedFont;
        m_fields->m_maxWidth = width;
        m_fields->m_rawText = processedText;

        if (hasNonAscii(processedText) && width > 0.0f && !resolvedFont.empty()) {
            processedText = wrapTextForMaxWidth(
                processedText,
                resolvedFont,
                width,
                scale,
                !disableColor,
                p8,
                p9
            );
        }

        bool needsUtf8TagFix = !disableColor && hasNonAscii(processedText) &&
                               processedText.find('<') != std::string::npos;

        if (!needsUtf8TagFix) {
            kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::MultilineFont);
            return MultilineBitmapFont::initWithFont(
                font ? resolvedFont.c_str() : nullptr,
                std::move(processedText),
                scale,
                width,
                anchor,
                height,
                disableColor,
                p7,
                p8,
                p9
            );
        }

        std::string stripped = std::regex_replace(processedText, getStyleTagRegex(), "");

        {
            kp::TranslationContext::HookReentrancyGuard guard(kp::HookChannel::MultilineFont);
            if (!MultilineBitmapFont::initWithFont(
                    font ? resolvedFont.c_str() : nullptr,
                    stripped,
                    scale,
                    width,
                    anchor,
                    height,
                    true, // disable RobTop's byte-indexed tag parser; we apply styles below
                    p7,
                    p8,
                    p9
                )) {
                return false;
            }
        }

        if (!this->m_characters) {
            return true;
        }

        this->m_specialDescriptors = CCArray::create();
        this->m_specialDescriptors->retain();

        // Invoke our hooked readColorInfo so multi-byte characters and emote placeholders map 1:1 to child indices.
        std::string colorInput = processedText;
        if (p8 > 0 && colorInput.find(':') != std::string::npos) {
            std::vector<EmoteToken> emoteTokens;
            EmoteSprite::parseTokens(colorInput, &emoteTokens, p8);
            if (!emoteTokens.empty()) {
                colorInput = EmoteSprite::replaceTokens(colorInput, emoteTokens, p9);
            }
        }
        this->readColorInfo(std::move(colorInput));

        unsigned int const charCount = this->m_characters->count();
        for (unsigned int i = 0; i < this->m_specialDescriptors->count(); ++i) {
            auto* tag = static_cast<TextStyleSection*>(this->m_specialDescriptors->objectAtIndex(i));
            if (!tag) continue;

            if (tag->m_endIndex == -1 && tag->m_styleType == TextStyleType::Delayed) {
                if (tag->m_startIndex >= 0 && static_cast<unsigned int>(tag->m_startIndex) < charCount) {
                    if (auto* child = static_cast<cocos2d::CCFontSprite*>(
                            this->m_characters->objectAtIndex(tag->m_startIndex))) {
                        child->m_fDelay = tag->m_delay;
                    }
                }
                continue;
            }

            if (tag->m_startIndex < 0) continue;
            for (int idx = tag->m_startIndex; idx <= tag->m_endIndex; ++idx) {
                if (static_cast<unsigned int>(idx) >= charCount) break;
                auto* child = static_cast<cocos2d::CCFontSprite*>(this->m_characters->objectAtIndex(idx));
                if (!child) continue;

                switch (tag->m_styleType) {
                    case TextStyleType::Colored:
                        child->setColor(tag->m_color);
                        break;
                    case TextStyleType::Instant:
                        child->m_bUseInstant = true;
                        child->m_fInstantTime = tag->m_instantTime;
                        break;
                    case TextStyleType::Shake:
                        child->m_nShakeIndex = idx;
                        child->m_fShakeIntensity = static_cast<float>(tag->m_shakeIntensity);
                        child->m_fShakesPerSecond = tag->m_shakesPerSecond <= 0
                            ? 0.0f
                            : 1.0f / static_cast<float>(tag->m_shakesPerSecond);
                        break;
                    default:
                        break;
                }
            }
        }

        this->m_specialDescriptors->release();
        this->m_specialDescriptors = nullptr;
        return true;
    }

    std::string stringWithMaxWidth(std::string text, float width, float scale) {
        if (!hasNonAscii(text)) {
            return MultilineBitmapFont::stringWithMaxWidth(std::move(text), width, scale);
        }

        float maxWidth = width > 0.0f ? width : m_fields->m_maxWidth;
        float textScale = scale > 0.0f ? scale : m_fields->m_textScale;
        std::string const& fontName = m_fields->m_fontName.empty()
            ? kp::FontManager::get().resolveFontForText("chatFont.fnt", text)
            : m_fields->m_fontName;

        std::string lineInput = std::move(text);
        if (auto nlPos = lineInput.find('\n'); nlPos != std::string::npos) {
            lineInput = lineInput.substr(0, nlPos);
        }

        kp::TranslationContext::HookReentrancyGuard hookGuard;
        kp::TranslationContext::SkipTranslationGuard skipGuard;

        auto* probe = cocos2d::CCLabelBMFont::create("", fontName.c_str());
        if (!probe) {
            return MultilineBitmapFont::stringWithMaxWidth(std::move(lineInput), width, scale);
        }
        probe->setScale(textScale);

        std::string current;
        current.reserve(lineInput.size());
        std::size_t lastFitBytes = 0;
        bool overflown = false;

        std::string_view cursor = lineInput;
        while (!cursor.empty()) {
            char const* prevBegin = cursor.data();
            uint32_t cp = 0;
            if (!kp::utils::decodeNextUtf8(cursor, cp)) {
                break;
            }
            std::size_t charByteLen = static_cast<std::size_t>(cursor.data() - prevBegin);
            current.append(prevBegin, charByteLen);

            probe->setString(current.c_str());
            if (probe->getScaledContentSize().width > maxWidth) {
                overflown = true;
                break;
            }
            lastFitBytes = current.size();
        }

        if (overflown) {
            // Ensure at least one UTF-8 character is consumed to prevent infinite wrapping loops.
            if (lastFitBytes == 0) {
                return current;
            }
            current.resize(lastFitBytes);

            auto findBreakAfter = [&](std::size_t minBytes, std::string_view chars) -> std::optional<std::size_t> {
                for (std::size_t i = current.size(); i > minBytes + 1; --i) {
                    if (current[i - 1] == ' ' && chars.find(current[i - 2]) != std::string_view::npos) {
                        return i;
                    }
                }
                return std::nullopt;
            };

            if (auto pos = findBreakAfter((current.size() * 35) / 100, ".?!")) {
                current.resize(*pos);
            } else if (auto pos = findBreakAfter((current.size() * 40) / 100, ",")) {
                current.resize(*pos);
            } else if (auto spacePos = current.rfind(' ');
                       spacePos != std::string::npos && spacePos > (current.size() * 45) / 100) {
                current.resize(spacePos + 1);
            }
            return current;
        }

        current.push_back(' ');
        return current;
    }
};

namespace kp::hooks {

std::string getRecordedTextAreaString(TextArea* area) {
    if (!area) {
        return {};
    }
    return static_cast<KPTextAreaHook*>(area)->m_fields->m_rawText;
}

std::string getRecordedMultilineFontString(MultilineBitmapFont* label) {
    if (!label) {
        return {};
    }
    return static_cast<KPMultilineBitmapFontHook*>(label)->m_fields->m_rawText;
}

} // namespace kp::hooks
