#include "StringUtils.hpp"

#include <Geode/Geode.hpp>
#include <cctype>

namespace kp::utils {

bool decodeNextUtf8(std::string_view& view, uint32_t& outCodepoint) {
    if (view.empty()) {
        return false;
    }

    auto b0 = static_cast<unsigned char>(view[0]);
    if (b0 < 0x80) {
        outCodepoint = b0;
        view.remove_prefix(1);
        return true;
    }

    if ((b0 & 0xE0) == 0xC0 && view.size() >= 2) {
        auto b1 = static_cast<unsigned char>(view[1]);
        if ((b1 & 0xC0) == 0x80) {
            outCodepoint = ((b0 & 0x1F) << 6) | (b1 & 0x3F);
            view.remove_prefix(2);
            return true;
        }
    } else if ((b0 & 0xF0) == 0xE0 && view.size() >= 3) {
        auto b1 = static_cast<unsigned char>(view[1]);
        auto b2 = static_cast<unsigned char>(view[2]);
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            outCodepoint = ((b0 & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F);
            view.remove_prefix(3);
            return true;
        }
    } else if ((b0 & 0xF8) == 0xF0 && view.size() >= 4) {
        auto b1 = static_cast<unsigned char>(view[1]);
        auto b2 = static_cast<unsigned char>(view[2]);
        auto b3 = static_cast<unsigned char>(view[3]);
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            outCodepoint = ((b0 & 0x07) << 18) | ((b1 & 0x3F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F);
            view.remove_prefix(4);
            return true;
        }
    }

    // Invalid UTF-8 byte: advance by 1 and yield replacement codepoint
    outCodepoint = 0xFFFD;
    view.remove_prefix(1);
    return true;
}

bool containsHangul(std::string_view text) {
    std::string_view cursor = text;
    uint32_t cp = 0;
    while (decodeNextUtf8(cursor, cp)) {
        if ((cp >= 0xAC00 && cp <= 0xD7AF) ||
            (cp >= 0x3130 && cp <= 0x318F) ||
            (cp >= 0x1100 && cp <= 0x11FF)) {
            return true;
        }
    }
    return false;
}

bool containsLocalizedScript(std::string_view text) {
    std::string_view cursor = text;
    uint32_t cp = 0;
    while (decodeNextUtf8(cursor, cp)) {
        if ((cp >= 0xAC00 && cp <= 0xD7AF) || // Hangul Syllables
            (cp >= 0x3130 && cp <= 0x318F) || // Hangul Compatibility Jamo
            (cp >= 0x1100 && cp <= 0x11FF) || // Hangul Jamo
            (cp >= 0x3040 && cp <= 0x30FF) || // Hiragana & Katakana
            (cp >= 0x4E00 && cp <= 0x9FFF)) { // CJK Unified Ideographs
            return true;
        }
    }
    return false;
}

bool containsAsciiLetter(std::string_view text) {
    for (unsigned char ch : text) {
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')) {
            return true;
        }
    }
    return false;
}

bool isModFontPath(std::string_view fontPath) {
    auto const& modId = geode::Mod::get()->getID();
    if (fontPath.size() <= modId.size() + 1) {
        return false;
    }
    return fontPath.starts_with(modId) && fontPath[modId.size()] == '/';
}

std::string normalizeFontName(std::string_view fontPath) {
    auto slashPos = fontPath.find_last_of("/\\");
    std::string_view filename = (slashPos == std::string_view::npos)
        ? fontPath
        : fontPath.substr(slashPos + 1);

    if (filename.empty()) {
        return {};
    }

    constexpr std::string_view ext = ".fnt";
    if (filename.ends_with(ext)) {
        std::string_view stem = filename.substr(0, filename.size() - ext.size());
        if (stem.ends_with("-uhd")) {
            stem = stem.substr(0, stem.size() - 4);
        } else if (stem.ends_with("-hd")) {
            stem = stem.substr(0, stem.size() - 3);
        }
        std::string result;
        result.reserve(stem.size() + ext.size());
        result.append(stem);
        result.append(ext);
        return result;
    }

    return std::string(filename);
}

std::string_view trimView(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.remove_suffix(1);
    }
    return text;
}

} // namespace kp::utils
