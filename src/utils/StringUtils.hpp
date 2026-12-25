#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace kp::utils {

/// Decodes the next UTF-8 codepoint from `view` and advances `view`.
/// Returns false when `view` is empty.
bool decodeNextUtf8(std::string_view& view, uint32_t& outCodepoint);

/// Returns true if the UTF-8 string contains any Hangul syllable or Jamo codepoint.
bool containsHangul(std::string_view text);

/// Returns true if the UTF-8 string contains Hangul, Kana, or CJK Unified Ideographs.
bool containsLocalizedScript(std::string_view text);

/// Returns true if the string contains at least one ASCII letter (A-Z, a-z).
bool containsAsciiLetter(std::string_view text);

/// Returns true if the font path is already prefixed with this mod's resource namespace.
bool isModFontPath(std::string_view fontPath);

/// Extracts and normalizes a BMFont filename (e.g. "fonts/bigFont-hd.fnt" -> "bigFont.fnt").
std::string normalizeFontName(std::string_view fontPath);

/// Strips leading and trailing ASCII whitespace.
std::string_view trimView(std::string_view text);

} // namespace kp::utils
