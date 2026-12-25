#include "TranslationManager.hpp"
#include "TranslationContext.hpp"
#include "../utils/StringUtils.hpp"

#include <Geode/Geode.hpp>
#include <matjson.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cmath>
#include <ctime>

using namespace geode::prelude;

namespace kp {

namespace {
bool isWhitespaceChar(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool isRegexMetaChar(char c) {
    switch (c) {
        case '.':
        case '^':
        case '$':
        case '*':
        case '+':
        case '?':
        case '(':
        case ')':
        case '[':
        case ']':
        case '{':
        case '}':
        case '|':
            return true;
        default:
            return false;
    }
}

bool isNonLiteralEscape(char c) {
    switch (c) {
        case 'd': case 'D':
        case 'w': case 'W':
        case 's': case 'S':
        case 'b': case 'B':
        case 'x': case 'u': case 'c': case 'p': case 'P': case 'k':
        case '0': case '1': case '2': case '3': case '4':
        case '5': case '6': case '7': case '8': case '9':
            return true;
        default:
            return false;
    }
}

/// Checks if a single line starts with an unmatched `<cX>` or ends with an unmatched `</c>`.
void splitUnmatchedOuterColorTags(
    std::string_view line,
    std::string_view& openTagOut,
    std::string_view& innerOut,
    std::string_view& closeTagOut
) {
    openTagOut = {};
    closeTagOut = {};
    innerOut = line;

    // Count <cX> opens vs </c> closes in this single line
    int openCount = 0;
    int closeCount = 0;
    for (std::size_t i = 0; i + 3 < line.size(); ++i) {
        if (line[i] == '<') {
            if (line[i + 1] == 'c' && std::isalpha(static_cast<unsigned char>(line[i + 2])) && line[i + 3] == '>') {
                ++openCount;
            } else if (line[i + 1] == '/' && line[i + 2] == 'c' && line[i + 3] == '>') {
                ++closeCount;
            }
        }
    }

    if (openCount > closeCount && innerOut.size() >= 4 &&
        innerOut[0] == '<' && innerOut[1] == 'c' &&
        std::isalpha(static_cast<unsigned char>(innerOut[2])) && innerOut[3] == '>') {
        openTagOut = innerOut.substr(0, 4);
        innerOut.remove_prefix(4);
    }

    if (closeCount > openCount && innerOut.size() >= 4 && innerOut.ends_with("</c>")) {
        closeTagOut = innerOut.substr(innerOut.size() - 4);
        innerOut.remove_suffix(4);
    }
}
} // namespace

TranslationManager& TranslationManager::get() {
    static TranslationManager instance;
    return instance;
}

void TranslationManager::setEnabled(bool enabled) {
    m_enabled = enabled;
}

void TranslationManager::setLocale(std::string locale) {
    if (locale.empty()) {
        locale = "ko_KR";
    }
    m_locale = std::move(locale);
}

void TranslationManager::setLogUntranslated(bool enabled) {
    if (m_logUntranslated && !enabled) {
        flushUntranslatedLog();
    }
    m_logUntranslated = enabled;
}

void TranslationManager::setNumberDecimalPlaces(int places) {
    m_numberDecimalPlaces = std::clamp(places, 0, 3);
}

void TranslationManager::extractPatternHints(
    std::string_view regexText,
    std::string& outPrefix,
    std::string& outRequired
) {
    outPrefix.clear();
    outRequired.clear();

    if (regexText.empty()) {
        return;
    }

    // Abort pre-filtering if there is any top-level alternation `|`
    int depth = 0;
    bool inClass = false;
    for (std::size_t i = 0; i < regexText.size(); ++i) {
        char c = regexText[i];
        if (c == '\\') {
            ++i;
            continue;
        }
        if (inClass) {
            if (c == ']') inClass = false;
            continue;
        }
        if (c == '[') {
            inClass = true;
        } else if (c == '(') {
            ++depth;
        } else if (c == ')') {
            if (depth > 0) --depth;
        } else if (c == '|' && depth == 0) {
            return;
        }
    }

    std::size_t start = 0;
    bool anchoredStart = false;
    if (regexText[0] == '^') {
        anchoredStart = true;
        start = 1;
    }

    std::string currentRun;
    std::string bestRun;
    bool stillInPrefix = anchoredStart;

    depth = 0;
    inClass = false;

    auto flushRun = [&]() {
        if (stillInPrefix) {
            outPrefix = currentRun;
            stillInPrefix = false;
        }
        if (currentRun.size() > bestRun.size()) {
            bestRun = currentRun;
        }
        currentRun.clear();
    };

    for (std::size_t i = start; i < regexText.size(); ++i) {
        char c = regexText[i];

        if (inClass) {
            if (c == '\\') {
                ++i;
            } else if (c == ']') {
                inClass = false;
            }
            continue;
        }

        if (depth > 0) {
            if (c == '\\') {
                ++i;
            } else if (c == '[') {
                inClass = true;
            } else if (c == '(') {
                ++depth;
            } else if (c == ')') {
                --depth;
            }
            continue;
        }

        // Top-level (depth == 0, not in character class)
        if (c == '[') {
            flushRun();
            inClass = true;
            continue;
        }
        if (c == '(') {
            flushRun();
            ++depth;
            continue;
        }

        char litChar = 0;
        bool isLit = false;
        std::size_t nextIdx = i + 1;

        if (c == '\\' && i + 1 < regexText.size()) {
            char esc = regexText[i + 1];
            nextIdx = i + 2;
            if (!isNonLiteralEscape(esc)) {
                isLit = true;
                if (esc == 'n') litChar = '\n';
                else if (esc == 'r') litChar = '\r';
                else if (esc == 't') litChar = '\t';
                else litChar = esc;
            }
            i = nextIdx - 1;
        } else if (!isRegexMetaChar(c)) {
            isLit = true;
            litChar = c;
        } else {
            flushRun();
            continue;
        }

        if (!isLit) {
            flushRun();
            continue;
        }

        // If followed by `?`, `*`, or `{`, this character may repeat 0 times -> not guaranteed!
        if (nextIdx < regexText.size()) {
            char q = regexText[nextIdx];
            if (q == '?' || q == '*' || q == '{') {
                flushRun();
                continue;
            }
        }

        currentRun.push_back(litChar);
    }

    flushRun();

    if (bestRun.size() >= 2 && bestRun != outPrefix) {
        outRequired = std::move(bestRun);
    }
}

bool TranslationManager::load() {
    std::string filename = fmt::format("{}.json", m_locale);
    auto jsonPath = Mod::get()->getResourcesDir() / filename;
    auto jsonRes = file::readJson(jsonPath);
    if (!jsonRes) {
        log::error("Failed to load {} from {}: {}", filename, jsonPath, jsonRes.unwrapErr());
        m_loaded = false;
        return false;
    }

    auto const& root = *jsonRes;
    if (!root.isObject()) {
        log::error("{} root must be a JSON object.", filename);
        m_loaded = false;
        return false;
    }

    StringMap nextExact;
    std::unordered_map<std::string, StringMap, TransparentStringHash, std::equal_to<>> nextScoped;
    std::vector<PatternRule> nextPatterns;
    LayoutMap nextLayouts;

    if (auto exactVal = root.get("exact"); exactVal && exactVal.unwrap().isObject()) {
        for (auto const& [key, val] : exactVal.unwrap()) {
            if (auto str = val.asString()) {
                nextExact.emplace(key, *str);
            }
        }
    }

    if (auto scopedVal = root.get("scoped"); scopedVal && scopedVal.unwrap().isObject()) {
        for (auto const& [scopeName, entries] : scopedVal.unwrap()) {
            if (!entries.isObject()) continue;
            auto& scopeMap = nextScoped[scopeName];
            for (auto const& [key, val] : entries) {
                if (auto str = val.asString()) {
                    scopeMap.emplace(key, *str);
                }
            }
        }
    }

    if (auto patternsVal = root.get("patterns"); patternsVal && patternsVal.unwrap().isArray()) {
        for (auto const& item : patternsVal.unwrap()) {
            if (!item.isObject()) continue;
            auto regexRes = item.get<std::string>("regex");
            auto replaceRes = item.get<std::string>("replace");
            if (!regexRes || !replaceRes) continue;

            try {
                std::string prefix;
                std::string required;
                extractPatternHints(*regexRes, prefix, required);

                nextPatterns.push_back(PatternRule{
                    .regex = std::regex(*regexRes, std::regex_constants::ECMAScript),
                    .replace = *replaceRes,
                    .literalPrefix = std::move(prefix),
                    .requiredSubstr = std::move(required),
                });
            } catch (std::regex_error const& err) {
                log::warn("Invalid regex pattern '{}' in {}: {}", *regexRes, filename, err.what());
            }
        }
    }

    if (auto layoutVal = root.get("layout"); layoutVal && layoutVal.unwrap().isObject()) {
        for (auto const& [key, val] : layoutVal.unwrap()) {
            if (!val.isObject()) continue;
            LayoutOverride ov;
            if (auto s = val.get<float>("scale")) {
                ov.scaleMult = *s;
            }
            if (auto w = val.get<float>("maxWidth")) {
                ov.maxWidth = *w;
            }
            if (ov.scaleMult || ov.maxWidth) {
                nextLayouts.emplace(key, ov);
            }
        }
    }

    m_exact = std::move(nextExact);
    m_scoped = std::move(nextScoped);
    m_patterns = std::move(nextPatterns);
    m_layouts = std::move(nextLayouts);
    m_patternMisses.clear();
    m_loaded = true;

    log::info(
        "Loaded {}: {} exact entries, {} scopes, {} patterns, {} layout overrides.",
        filename, m_exact.size(), m_scoped.size(), m_patterns.size(), m_layouts.size()
    );
    return true;
}

bool TranslationManager::lookupExact(std::string_view input, std::string_view scope, std::string& out) const {
    if (!scope.empty()) {
        if (auto scopeIt = m_scoped.find(scope); scopeIt != m_scoped.end()) {
            if (auto it = scopeIt->second.find(input); it != scopeIt->second.end()) {
                out = it->second;
                return true;
            }
        }
    }
    if (auto it = m_exact.find(input); it != m_exact.end()) {
        out = it->second;
        return true;
    }
    return false;
}

bool TranslationManager::tryTranslateDirect(
    std::string_view input,
    std::string& out,
    std::string_view scope,
    int patternDepth
) {
    constexpr int kMaxPatternDepth = 3;
    constexpr std::size_t kMaxPatternInputLength = 2048;

    if (lookupExact(input, scope, out)) {
        return true;
    }

    if (tryTranslateCompactNumber(input, out)) {
        return true;
    }

    if (!m_patterns.empty() && patternDepth < kMaxPatternDepth && input.size() <= kMaxPatternInputLength
        && !m_patternMisses.contains(input)) {
        std::string inputStr;
        bool anyMatched = false;
        std::smatch match;
        for (auto const& rule : m_patterns) {
            if (!rule.literalPrefix.empty() && !input.starts_with(rule.literalPrefix)) {
                continue;
            }
            if (!rule.requiredSubstr.empty() && input.find(rule.requiredSubstr) == std::string_view::npos) {
                continue;
            }
            if (inputStr.empty()) {
                inputStr.assign(input);
            }
            bool matched = false;
            try {
                matched = std::regex_match(inputStr, match, rule.regex);
            } catch (std::regex_error const& err) {
                log::warn("Regex match skipped (input length {}): {}", inputStr.size(), err.what());
                continue;
            }
            if (matched) {
                anyMatched = true;
                std::string expanded;
                expanded.reserve(rule.replace.size() + inputStr.size());

                std::string const& rep = rule.replace;
                for (std::size_t i = 0; i < rep.size(); ++i) {
                    if (rep[i] == '$' && i + 1 < rep.size()) {
                        char next = rep[i + 1];
                        if (next == '$') {
                            expanded.push_back('$');
                            ++i;
                            continue;
                        }
                        if (next == '&') {
                            expanded.append(match[0].str());
                            ++i;
                            continue;
                        }
                        if (next == '{') {
                            std::size_t j = i + 2;
                            std::size_t idx = 0;
                            bool hasDigit = false;
                            while (j < rep.size() && rep[j] >= '0' && rep[j] <= '9') {
                                hasDigit = true;
                                idx = idx * 10 + static_cast<std::size_t>(rep[j] - '0');
                                ++j;
                            }
                            if (hasDigit && j < rep.size() && rep[j] == '}' && idx < match.size()) {
                                std::string cap = match[idx].str();
                                if (idx > 0 && !cap.empty() && cap != input) {
                                    std::string translatedCap;
                                    if (translateIntoImpl(cap, translatedCap, scope, patternDepth + 1)) {
                                        expanded.append(translatedCap);
                                    } else {
                                        expanded.append(cap);
                                    }
                                } else {
                                    expanded.append(cap);
                                }
                                i = j;
                                continue;
                            }
                        }
                        if (next >= '0' && next <= '9') {
                            std::size_t d1 = static_cast<std::size_t>(next - '0');
                            std::size_t idx = d1;
                            std::size_t consumed = 1;
                            if (i + 2 < rep.size() && rep[i + 2] >= '0' && rep[i + 2] <= '9') {
                                std::size_t twoDigit = d1 * 10 + static_cast<std::size_t>(rep[i + 2] - '0');
                                if (twoDigit < match.size()) {
                                    idx = twoDigit;
                                    consumed = 2;
                                }
                            }
                            if (idx < match.size()) {
                                std::string cap = match[idx].str();
                                if (idx > 0 && !cap.empty() && cap != input) {
                                    std::string translatedCap;
                                    if (translateIntoImpl(cap, translatedCap, scope, patternDepth + 1)) {
                                        expanded.append(translatedCap);
                                    } else {
                                        expanded.append(cap);
                                    }
                                } else {
                                    expanded.append(cap);
                                }
                                i += consumed;
                                continue;
                            }
                        }
                    }
                    expanded.push_back(rep[i]);
                }

                out = std::move(expanded);
                return true;
            }
        }
        // ponytail: miss cache is flat-capped (cleared at 4096); upgrade to LRU if churn shows in profiles.
        if (!anyMatched) {
            if (m_patternMisses.size() >= 4096) m_patternMisses.clear();
            m_patternMisses.emplace(input);
        }
    }

    if (m_locale.rfind("ko", 0) == 0 && input.find(" to ") != std::string_view::npos &&
        input.find(" of ") != std::string_view::npos) {
        // Handle "X to Y of Z" when X/Y/Z include thousand separators or trailing '+' (e.g. "1 to 10 of 1,234").
        static std::regex const kPaginationRegex(R"(^([\d,]+)\s+to\s+([\d,]+)\s+of\s+([\d,]+\+?)$)");
        std::string inputStr(input);
        std::smatch match;
        try {
            if (std::regex_match(inputStr, match, kPaginationRegex)) {
                out = fmt::format("전체 {}개 중 {}-{}", match[3].str(), match[1].str(), match[2].str());
                return true;
            }
        } catch (std::regex_error const&) {
        }
    }

    return false;
}

bool TranslationManager::tryTranslateColonPair(
    std::string_view input,
    std::string& out,
    std::string_view scope,
    int patternDepth
) {
    constexpr int kMaxPatternDepth = 3;
    if (patternDepth >= kMaxPatternDepth || input.find('\n') != std::string_view::npos) {
        return false;
    }

    std::size_t colonPos = input.find(':');
    if (colonPos == std::string_view::npos || colonPos == 0 || colonPos > 48) {
        return false;
    }

    bool hasSpaceAfter = (colonPos + 1 < input.size() && input[colonPos + 1] == ' ');
    std::size_t valueStart = hasSpaceAfter ? (colonPos + 2) : (colonPos + 1);
    if (valueStart >= input.size()) {
        return false;
    }

    std::string_view valuePart = input.substr(valueStart);

    // Prefer a colon-ending key in exact/scoped JSON (e.g. "LevelID: " or "Time:").
    // If absent and the value is purely numeric/metric (e.g. "SFX: 1", "Move: 0 / 0"),
    // safely fall back to matching the bare key ("SFX" -> "효과음: ").
    std::string translatedPrefix;
    bool prefixMatched = false;
    if (hasSpaceAfter) {
        prefixMatched = lookupExact(input.substr(0, colonPos + 2), scope, translatedPrefix);
    }
    if (!prefixMatched) {
        if (lookupExact(input.substr(0, colonPos + 1), scope, translatedPrefix)) {
            prefixMatched = true;
            if (hasSpaceAfter && !translatedPrefix.empty() && translatedPrefix.back() != ' ') {
                translatedPrefix.push_back(' ');
            }
        }
    }
    if (!prefixMatched && !valuePart.empty()) {
        bool hasDigit = false;
        bool isMetricVal = true;
        for (unsigned char c : valuePart) {
            if (std::isdigit(c)) {
                hasDigit = true;
            } else if (c != ' ' && c != '.' && c != ',' && c != '/' && c != '%' && c != '+' && c != '-') {
                isMetricVal = false;
                break;
            }
        }
        if (hasDigit && isMetricVal && lookupExact(input.substr(0, colonPos), scope, translatedPrefix)) {
            prefixMatched = true;
            translatedPrefix.push_back(':');
            if (hasSpaceAfter) {
                translatedPrefix.push_back(' ');
            }
        }
    }

    if (!prefixMatched) {
        return false;
    }

    std::string translatedValue;
    bool valueChanged = false;
    if (!valuePart.empty() && !TranslationContext::isProtectedString(valuePart)) {
        valueChanged = translateIntoImpl(valuePart, translatedValue, scope, patternDepth + 1);
    }

    std::string combined = translatedPrefix;
    combined.append(valueChanged ? std::string_view(translatedValue) : valuePart);
    if (combined == input) {
        return false;
    }

    out = std::move(combined);
    return true;
}

bool TranslationManager::tryTranslateLineByLine(
    std::string_view input,
    std::string& out,
    std::string_view scope,
    int patternDepth
) {
    constexpr std::size_t kMaxSplitLines = 48;
    if (patternDepth > 0 || input.find('\n') == std::string_view::npos) {
        return false;
    }

    std::size_t lineCount = 1;
    for (char c : input) {
        if (c == '\n') {
            ++lineCount;
            if (lineCount > kMaxSplitLines) {
                return false;
            }
        }
    }

    std::string result;
    result.reserve(input.size() + 32);
    bool anyChanged = false;

    std::size_t pos = 0;
    while (pos <= input.size()) {
        std::size_t nlPos = input.find('\n', pos);
        bool hasNl = (nlPos != std::string_view::npos);
        std::string_view line = hasNl ? input.substr(pos, nlPos - pos) : input.substr(pos);

        if (!line.empty() && kp::utils::containsAsciiLetter(line) && !kp::utils::containsLocalizedScript(line)) {
            std::string translatedLine;
            if (translateIntoImpl(line, translatedLine, scope, patternDepth + 1)) {
                result.append(translatedLine);
                anyChanged = true;
            } else {
                // Retry after peeling unmatched outer <cX> / </c> tag (for multiline colored blocks)
                std::string_view openTag, inner, closeTag;
                splitUnmatchedOuterColorTags(line, openTag, inner, closeTag);
                if ((!openTag.empty() || !closeTag.empty()) && !inner.empty() &&
                    translateIntoImpl(inner, translatedLine, scope, patternDepth + 1)) {
                    result.append(openTag);
                    result.append(translatedLine);
                    result.append(closeTag);
                    anyChanged = true;
                } else {
                    result.append(line);
                }
            }
        } else {
            result.append(line);
        }

        if (!hasNl) {
            break;
        }
        result.push_back('\n');
        pos = nlPos + 1;
    }

    if (!anyChanged) {
        return false;
    }
    out = std::move(result);
    return true;
}

bool TranslationManager::translateInto(std::string_view input, std::string& out, std::string_view scopeOverride) {
    return translateIntoImpl(input, out, scopeOverride, 0);
}

bool TranslationManager::translateIntoImpl(
    std::string_view input,
    std::string& out,
    std::string_view scopeOverride,
    int patternDepth
) {
    if (!m_enabled || !m_loaded || input.empty()) {
        return false;
    }
    if (TranslationContext::shouldSkipTranslation() || TranslationContext::isProtectedString(input)) {
        return false;
    }
    if (kp::utils::containsLocalizedScript(input) || !kp::utils::containsAsciiLetter(input)) {
        return false;
    }

    std::string_view scope = scopeOverride.empty()
        ? TranslationContext::currentScope()
        : scopeOverride;

    // 1. Direct lookup: scoped -> exact -> compact number -> regex patterns -> pagination
    if (tryTranslateDirect(input, out, scope, patternDepth)) {
        return true;
    }

    // 2. Whitespace-preserving trim fallback (e.g. "  Label  " or "Label\n")
    if (isWhitespaceChar(input.front()) || isWhitespaceChar(input.back())) {
        std::size_t lead = 0;
        while (lead < input.size() && isWhitespaceChar(input[lead])) {
            ++lead;
        }
        std::size_t end = input.size();
        while (end > lead && isWhitespaceChar(input[end - 1])) {
            --end;
        }
        if (end > lead) {
            std::string_view core = input.substr(lead, end - lead);
            if (!TranslationContext::isProtectedString(core)) {
                std::string translatedCore;
                if (tryTranslateDirect(core, translatedCore, scope, patternDepth)) {
                    out.clear();
                    out.reserve(lead + translatedCore.size() + (input.size() - end));
                    out.append(input.substr(0, lead));
                    out.append(translatedCore);
                    out.append(input.substr(end));
                    return true;
                }
            }
        }
    }

    // 3. Single-line "Key: Value" fallback (e.g. "LevelID: 6939821", "Death Markers: Off")
    if (tryTranslateColonPair(input, out, scope, patternDepth)) {
        return true;
    }

    // 4. Multi-line line-by-line fallback (e.g. Debug Info HUD, dynamic popups, Geode descriptions)
    if (tryTranslateLineByLine(input, out, scope, patternDepth)) {
        return true;
    }

    return false;
}

std::string TranslationManager::translate(std::string_view input, std::string_view scopeOverride) {
    std::string result;
    if (translateInto(input, result, scopeOverride)) {
        return result;
    }
    return std::string(input);
}

std::optional<LayoutOverride> TranslationManager::getLayoutOverride(std::string_view text) const {
    if (!m_enabled || text.empty() || m_layouts.empty()) {
        return std::nullopt;
    }
    if (auto it = m_layouts.find(text); it != m_layouts.end()) {
        return it->second;
    }
    return std::nullopt;
}

bool TranslationManager::tryTranslateCompactNumber(std::string_view input, std::string& out) const {
    if (m_locale.rfind("ko", 0) != 0 || input.size() < 2) {
        return false;
    }

    char suffix = input.back();
    double multiplier = 0.0;
    if (suffix == 'K') {
        multiplier = 1e3;
    } else if (suffix == 'M') {
        multiplier = 1e6;
    } else if (suffix == 'B') {
        multiplier = 1e9;
    } else {
        return false;
    }

    std::string_view numStr = input.substr(0, input.size() - 1);
    if (numStr.empty() || !std::isdigit(static_cast<unsigned char>(numStr.front())) ||
        !std::isdigit(static_cast<unsigned char>(numStr.back()))) {
        return false;
    }

    bool seenDot = false;
    for (char c : numStr) {
        if (c == '.') {
            if (seenDot) {
                return false;
            }
            seenDot = true;
        } else if (!std::isdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }

    double num = 0.0;
    auto [ptr, ec] = std::from_chars(numStr.data(), numStr.data() + numStr.size(), num);
    if (ec != std::errc() || ptr != numStr.data() + numStr.size()) {
        return false;
    }

    double total = num * multiplier;
    if (total < 1e3) {
        return false;
    }

    double scaled = 0.0;
    std::string_view unit;
    if (total >= 1e8) {
        scaled = total / 1e8;
        unit = "억";
    } else if (total >= 1e4) {
        scaled = total / 1e4;
        unit = "만";
    } else {
        scaled = total / 1e3;
        unit = "천";
    }

    int decimals = std::clamp(m_numberDecimalPlaces, 0, 3);
    double factor = std::pow(10.0, decimals);
    double rounded = std::round(scaled * factor) / factor;

    std::string formatted = fmt::format("{:.{}f}", rounded, decimals);
    if (decimals > 0) {
        if (auto dotPos = formatted.find('.'); dotPos != std::string::npos) {
            while (!formatted.empty() && formatted.back() == '0') {
                formatted.pop_back();
            }
            if (!formatted.empty() && formatted.back() == '.') {
                formatted.pop_back();
            }
        }
    }

    formatted.append(unit);
    out = std::move(formatted);
    return true;
}

bool TranslationManager::isKnownInJson(std::string_view text) const {
    if (!m_loaded || text.empty()) {
        return false;
    }
    if (m_exact.find(text) != m_exact.end()) {
        return true;
    }
    for (auto const& [_, scopeMap] : m_scoped) {
        if (scopeMap.find(text) != scopeMap.end()) {
            return true;
        }
    }

    std::string compactOut;
    if (tryTranslateCompactNumber(text, compactOut)) {
        return true;
    }

    constexpr std::size_t kMaxPatternInputLength = 2048;
    if (!m_patterns.empty() && text.size() <= kMaxPatternInputLength) {
        std::string inputStr;
        for (auto const& rule : m_patterns) {
            if (!rule.literalPrefix.empty() && !text.starts_with(rule.literalPrefix)) {
                continue;
            }
            if (!rule.requiredSubstr.empty() && text.find(rule.requiredSubstr) == std::string_view::npos) {
                continue;
            }
            if (inputStr.empty()) {
                inputStr.assign(text);
            }
            try {
                if (std::regex_match(inputStr, rule.regex)) {
                    return true;
                }
            } catch (std::regex_error const&) {
                continue;
            }
        }
    }

    if (m_locale.rfind("ko", 0) == 0 && text.find(" to ") != std::string_view::npos &&
        text.find(" of ") != std::string_view::npos) {
        static std::regex const kPaginationRegex(R"(^([\d,]+)\s+to\s+([\d,]+)\s+of\s+([\d,]+\+?)$)");
        std::string inputStr(text);
        try {
            if (std::regex_match(inputStr, kPaginationRegex)) {
                return true;
            }
        } catch (std::regex_error const&) {
        }
    }

    // Check trimmed variant
    std::string_view trimmed = kp::utils::trimView(text);
    if (trimmed.size() != text.size() && !trimmed.empty()) {
        return isKnownInJson(trimmed);
    }

    // Check colon prefix ("Key: Value")
    if (text.find('\n') == std::string_view::npos) {
        std::size_t colonPos = text.find(':');
        if (colonPos != std::string_view::npos && colonPos > 0 && colonPos <= 48) {
            std::string dummy;
            if ((colonPos + 1 < text.size() && text[colonPos + 1] == ' ' &&
                 lookupExact(text.substr(0, colonPos + 2), {}, dummy)) ||
                lookupExact(text.substr(0, colonPos + 1), {}, dummy)) {
                return true;
            }
        }
    }

    return false;
}

bool TranslationManager::shouldIgnoreUntranslated(std::string_view text) {
    std::string_view trimmed = kp::utils::trimView(text);
    if (trimmed.empty()) {
        return true;
    }
    if (kp::utils::containsLocalizedScript(trimmed) || !kp::utils::containsAsciiLetter(trimmed)) {
        return true;
    }

    auto isDigit = [](unsigned char c) { return std::isdigit(c) != 0; };

    // Ignore "ID: <digits>" and "FPS: <digits>".
    auto matchesPrefixDigits = [&](std::string_view prefix) {
        if (trimmed.size() <= prefix.size() || trimmed.substr(0, prefix.size()) != prefix) {
            return false;
        }
        return std::all_of(trimmed.begin() + prefix.size(), trimmed.end(), isDigit);
    };
    if (matchesPrefixDigits("ID: ") || matchesPrefixDigits("FPS: ")) {
        return true;
    }

    // Ignore compact numeric values/counts/multipliers like "3.4M", "30K", "10x", "100%".
    std::size_t idx = 0;
    if (trimmed[idx] == '+' || trimmed[idx] == '-') {
        ++idx;
    }
    bool hasDigit = false;
    while (idx < trimmed.size()) {
        unsigned char c = static_cast<unsigned char>(trimmed[idx]);
        if (std::isdigit(c)) {
            hasDigit = true;
            ++idx;
        } else if (c == '.' || c == ',') {
            ++idx;
        } else {
            break;
        }
    }
    if (hasDigit) {
        std::string_view suffix = trimmed.substr(idx);
        if (suffix.empty() || suffix == "K" || suffix == "k" || suffix == "M" || suffix == "m" ||
            suffix == "B" || suffix == "b" || suffix == "x" || suffix == "X" ||
            suffix == "%" || suffix == "s" || suffix == "ms") {
            return true;
        }
    }

    // Ignore version strings like "v1.0.0", "v6.1.0", "v2.3.1-beta.1".
    if ((trimmed[0] == 'v' || trimmed[0] == 'V') && trimmed.size() >= 4 &&
        std::isdigit(static_cast<unsigned char>(trimmed[1]))) {
        std::size_t i = 1;
        bool seenDot = false;
        bool validVer = true;
        while (i < trimmed.size()) {
            unsigned char c = static_cast<unsigned char>(trimmed[i]);
            if (std::isdigit(c)) {
                ++i;
            } else if (c == '.') {
                if (i + 1 >= trimmed.size() || !std::isdigit(static_cast<unsigned char>(trimmed[i + 1]))) {
                    validVer = false;
                    break;
                }
                seenDot = true;
                ++i;
            } else if (c == '-' && seenDot && i + 1 < trimmed.size()) {
                validVer = std::all_of(trimmed.begin() + i + 1, trimmed.end(), [](unsigned char rc) {
                    return std::isalnum(rc) || rc == '.' || rc == '-';
                });
                break;
            } else {
                validVer = false;
                break;
            }
        }
        if (validVer && seenDot) {
            return true;
        }
    }

    // Ignore URLs and Geode mod ID tags like "(ID: geode.loader)" or "geode.loader".
    auto hasSpace = [](std::string_view s) {
        return std::any_of(s.begin(), s.end(), [](unsigned char c) { return std::isspace(c) != 0; });
    };
    if (!hasSpace(trimmed) && (trimmed.starts_with("http://") || trimmed.starts_with("https://"))) {
        return true;
    }
    if (trimmed.starts_with("(ID: ") && trimmed.ends_with(")") && !hasSpace(trimmed.substr(5, trimmed.size() - 6))) {
        return true;
    }
    if (!hasSpace(trimmed) && trimmed.find('.') != std::string_view::npos) {
        bool isModId = true;
        std::size_t segLen = 0;
        std::size_t dotCount = 0;
        for (unsigned char c : trimmed) {
            if (c == '.') {
                if (segLen < 2) {
                    isModId = false;
                    break;
                }
                segLen = 0;
                ++dotCount;
            } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-') {
                ++segLen;
            } else {
                isModId = false;
                break;
            }
        }
        if (isModId && dotCount >= 1 && segLen >= 2) {
            return true;
        }
    }

    return false;
}

bool TranslationManager::recordUntranslated(std::string_view text) {
    if (!m_logUntranslated || !m_enabled || !m_loaded) {
        return false;
    }
    if (shouldIgnoreUntranslated(text) || isKnownInJson(text)) {
        return false;
    }

    constexpr std::size_t kMaxLoggedEntries = 3000;

    std::lock_guard lock(m_untranslatedMutex);
    if (m_untranslatedSeen.size() >= kMaxLoggedEntries) {
        return false;
    }
    auto [_, inserted] = m_untranslatedSeen.emplace(text);
    if (!inserted) {
        return false;
    }
    ++m_untranslatedUnsaved;
    return true;
}

void TranslationManager::flushUntranslatedIfDirty() {
    bool dirty = false;
    {
        std::lock_guard lock(m_untranslatedMutex);
        dirty = (m_untranslatedUnsaved > 0);
    }
    if (dirty) {
        flushUntranslatedLog();
    }
}

void TranslationManager::recordBypassedIfKnown(std::string_view text) {
    if (!m_logUntranslated || text.empty() || TranslationContext::isProtectedString(text)) {
        return;
    }

    if (!isKnownInJson(text)) {
        return;
    }

    {
        std::lock_guard lock(m_untranslatedMutex);
        if (!m_bypassedSeen.emplace(text).second) {
            return;
        }
    }
    log::info("Bypassed (in ko_KR.json): \"{}\"", text);
}

void TranslationManager::flushUntranslatedLog() {
    matjson::Value out = matjson::Value::object();
    std::string filename;
    {
        std::lock_guard lock(m_untranslatedMutex);
        if (m_untranslatedSeen.empty()) {
            return;
        }
        if (m_untranslatedLogFilename.empty()) {
            auto now = std::chrono::system_clock::now();
            std::time_t t = std::chrono::system_clock::to_time_t(now);
            std::tm tmBuf{};
#ifdef _WIN32
            localtime_s(&tmBuf, &t);
#else
            localtime_r(&t, &tmBuf);
#endif
            char timeStr[32]{};
            std::strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H.%M.%S", &tmBuf);
            m_untranslatedLogFilename = std::string("untranslated ") + timeStr + ".json";
        }
        filename = m_untranslatedLogFilename;
        for (auto const& key : m_untranslatedSeen) {
            out.set(key, key);
        }
        m_untranslatedUnsaved = 0;
    }

    auto dir = Mod::get()->getSaveDir() / "untranslated_logs";
    if (auto dirRes = file::createDirectoryAll(dir); !dirRes) {
        log::warn("Failed to create untranslated_logs directory: {}", dirRes.unwrapErr());
        return;
    }

    auto outPath = dir / filename;
    auto res = file::writeToJson(outPath, out);
    if (!res) {
        log::warn("Failed to write {}: {}", filename, res.unwrapErr());
    }
}

} // namespace kp
