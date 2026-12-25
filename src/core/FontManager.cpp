#include "FontManager.hpp"
#include "TranslationContext.hpp"
#include "../utils/StringUtils.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/SecretLayer5.hpp>
#include <asp/fs.hpp>
#include <matjson.hpp>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>

using namespace geode::prelude;

namespace {
std::string normalizePathForCompare(std::string s) {
    std::replace(s.begin(), s.end(), '\\', '/');
    while (s.size() > 1 && s.back() == '/') {
        s.pop_back();
    }
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool isInWraithContext() {
    if (kp::TranslationContext::currentScope() == "SecretLayer5") {
        return true;
    }
    auto* director = cocos2d::CCDirector::sharedDirector();
    auto* scene = director ? director->getRunningScene() : nullptr;
    return scene && scene->getChildByType<SecretLayer5>(0) != nullptr;
}

std::string ensureRegisteredInTextureLoader(asp::fs::Path const& srcPackDir) {
    auto folderNameOpt = srcPackDir.filename();
    if (!folderNameOpt || folderNameOpt->empty()) {
        return srcPackDir.string();
    }

    std::string folderName(*folderNameOpt);
    std::error_code ec;
    std::filesystem::path src(srcPackDir.string());
    std::filesystem::path tlPacksDir(
        (geode::dirs::getModConfigDir() / "geode.texture-loader" / "packs").string()
    );
    std::filesystem::path dst = tlPacksDir / folderName;

    bool copied = false;
    bool movedOk = false;
    if (!std::filesystem::exists(dst, ec) || ec) {
        ec.clear();
        std::filesystem::create_directories(tlPacksDir, ec);
        if (ec) {
            log::warn("Failed to create Texture Loader packs dir '{}': {}", tlPacksDir.string(), ec.message());
            return srcPackDir.string();
        }

        std::filesystem::copy(
            src,
            dst,
            std::filesystem::copy_options::recursive | std::filesystem::copy_options::skip_existing,
            ec
        );
        if (ec) {
            log::warn("Failed to copy bundled pack to Texture Loader '{}': {}", dst.string(), ec.message());
            return srcPackDir.string();
        }
        copied = true;
        movedOk = true;
        log::info("Moved bundled pack to Texture Loader: {}", dst.string());
    } else {
        // Destination already exists; remove duplicate source copy from mod resources.
        movedOk = true;
    }

    if (movedOk) {
        ec.clear();
        std::filesystem::remove_all(src, ec);
        if (ec) {
            log::warn("Failed to remove original bundled pack '{}': {}", src.string(), ec.message());
        } else {
            log::info("Removed original bundled pack from mod resources: {}", src.string());
        }
    }

    auto* mod = Mod::get();
    mod->setSavedValue<std::string>("default-tl-pack-name", folderName);

    // Add to Texture Loader's saved.json "applied" list once by default (so if a user
    // later removes/disables it in Texture Loader, we respect their choice).
    if (!mod->getSavedValue<bool>("registered-default-tl-pack", false)) {
        auto* tlMod = Loader::get()->getInstalledMod("geode.texture-loader");
        if (tlMod) {
            std::filesystem::path savedPath((tlMod->getSaveDir() / "saved.json").string());
            matjson::Value root = matjson::Value::object();

            if (std::filesystem::exists(savedPath, ec) && !ec) {
                std::ifstream in(savedPath);
                if (in.is_open()) {
                    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                    if (auto parsed = matjson::parse(content)) {
                        if (parsed.unwrap().isObject()) {
                            root = std::move(parsed.unwrap());
                        }
                    }
                }
            }

            if (!root.contains("applied") || !root["applied"].isArray()) {
                root["applied"] = matjson::Value::array();
            }

            std::string dstNorm = normalizePathForCompare(dst.string());
            bool alreadyApplied = false;
            for (auto const& item : root["applied"]) {
                if (item.isObject()) {
                    if (auto p = item.get<std::string>("path")) {
                        if (normalizePathForCompare(*p) == dstNorm) {
                            alreadyApplied = true;
                            break;
                        }
                    }
                }
            }

            if (!alreadyApplied) {
                matjson::Value entry = matjson::Value::object();
                entry["path"] = dst.string();
                root["applied"].asArray().unwrap().push_back(std::move(entry));

                std::filesystem::create_directories(savedPath.parent_path(), ec);
                std::ofstream out(savedPath);
                if (out.is_open()) {
                    out << root.dump(4);
                    log::info("Added bundled pack to Texture Loader applied list: {}", dst.string());
                } else {
                    log::warn("Failed to write Texture Loader saved.json: {}", savedPath.string());
                }
            }
            mod->setSavedValue<bool>("registered-default-tl-pack", true);
        } else if (copied) {
            log::warn("geode.texture-loader not installed; skipped saved.json registration.");
        }
    }

    return dst.string();
}
} // namespace

namespace kp {

FontManager& FontManager::get() {
    static FontManager instance;
    return instance;
}

void FontManager::setEnabled(bool enabled) {
    m_enabled = enabled;
}

void FontManager::setReplaceFonts(bool replace) {
    m_replaceFonts = replace;
}

void FontManager::setUseBundledPack(bool usePack) {
    if (m_useBundledPack != usePack) {
        m_useBundledPack = usePack;
    }
    syncBundledPackSearchPath();
}

void FontManager::syncBundledPackSearchPath() {
    auto* fileUtils = cocos2d::CCFileUtils::sharedFileUtils();
    if (!fileUtils) {
        return;
    }

    auto removeActive = [&]() {
        if (m_activePackDir.empty()) {
            return;
        }
        std::string normActive = normalizePathForCompare(m_activePackDir);
        auto paths = fileUtils->getSearchPaths();
        std::size_t before = paths.size();
        std::erase_if(paths, [&](std::string const& p) {
            return normalizePathForCompare(p) == normActive;
        });
        if (paths.size() != before) {
            fileUtils->setSearchPaths(paths);
            fileUtils->purgeCachedEntries();
            cocos2d::CCLabelBMFont::purgeCachedData();
            log::info("Removed bundled texture pack search path: {}", m_activePackDir);
        }
        m_activePackDir.clear();
        m_packFonts.clear();
    };

    if (!m_enabled || !m_useBundledPack) {
        removeActive();
        return;
    }

    // Auto-detect any subfolder containing pack.json under the mod's resources directory
    // (e.g. resources/GDKP_v2.209). This allows swapping the test pack anytime without code changes.
    auto resDir = Mod::get()->getResourcesDir();
    std::string detectedDir;
    if (auto iterRes = asp::fs::iterDir(resDir)) {
        for (auto const& entryRes : *iterRes) {
            if (!entryRes) continue;
            auto const& entry = *entryRes;
            if (!entry.isDir()) continue;
            if (asp::fs::exists(entry.path / "pack.json")) {
                detectedDir = entry.path.string();
                break;
            }
        }
    }

    if (detectedDir.empty()) {
        // After the initial move, look up the previously moved pack in Texture Loader's packs dir.
        std::string savedPackName = Mod::get()->getSavedValue<std::string>("default-tl-pack-name", "");
        if (!savedPackName.empty()) {
            auto tlCandidate = geode::dirs::getModConfigDir() / "geode.texture-loader" / "packs" / savedPackName;
            if (asp::fs::exists(tlCandidate / "pack.json")) {
                detectedDir = tlCandidate.string();
            }
        }
    } else {
        detectedDir = ensureRegisteredInTextureLoader(asp::fs::Path(detectedDir));
    }

    if (detectedDir.empty()) {
        removeActive();
        return;
    }

    std::string normDetected = normalizePathForCompare(detectedDir);
    if (!m_activePackDir.empty() && normalizePathForCompare(m_activePackDir) != normDetected) {
        removeActive();
    }

    if (m_activePackDir.empty()) {
        m_activePackDir = detectedDir;
        m_packFonts.clear();

        if (auto iterPack = asp::fs::iterDir(asp::fs::Path(detectedDir))) {
            for (auto const& entryRes : *iterPack) {
                if (!entryRes) continue;
                auto const& entry = *entryRes;
                if (!entry.isFile()) continue;
                auto ext = entry.path.extension();
                if (!ext || *ext != "fnt") continue;

                std::string_view stem = entry.path.stem().value_or("");
                if (stem.ends_with("-uhd")) stem.remove_suffix(4);
                else if (stem.ends_with("-hd")) stem.remove_suffix(3);
                if (!stem.empty()) {
                    m_packFonts.insert(fmt::format("{}.fnt", stem));
                }
            }
        }

        auto paths = fileUtils->getSearchPaths();
        bool alreadyPresent = std::any_of(paths.begin(), paths.end(), [&](std::string const& p) {
            return normalizePathForCompare(p) == normDetected;
        });
        if (!alreadyPresent) {
            paths.insert(paths.begin(), m_activePackDir);
            fileUtils->setSearchPaths(paths);
            fileUtils->purgeCachedEntries();
            cocos2d::CCLabelBMFont::purgeCachedData();
        }
        log::info("Applied bundled texture pack search path: {} ({} font(s))", m_activePackDir, m_packFonts.size());
    }
}

void FontManager::setLocale(std::string locale) {
    if (locale.empty()) {
        locale = "ko_KR";
    }
    if (m_locale != locale) {
        m_locale = std::move(locale);
        refreshAvailableFonts();
    }
}

void FontManager::refreshAvailableFonts() {
    m_localeFonts.clear();
    m_genericFonts.clear();
    m_modPathToOriginal.clear();
    m_charSetCache.clear();
    m_failedFonts.clear();

    auto resDir = Mod::get()->getResourcesDir();
    auto iterRes = asp::fs::iterDir(resDir);
    if (!iterRes) {
        log::warn("Failed to scan mod resources directory: {}", iterRes.unwrapErr());
        return;
    }

    auto const& modId = Mod::get()->getID();
    std::string const localeSuffix = "_" + m_locale;

    for (auto const& entryRes : *iterRes) {
        if (!entryRes) continue;
        auto const& entry = *entryRes;
        if (!entry.isFile()) continue;

        auto ext = entry.path.extension();
        if (!ext || *ext != "fnt") continue;

        auto fnameView = entry.path.filename();
        if (!fnameView) continue;

        std::string filename(fnameView->string());
        std::string_view stem = entry.path.stem().value_or("");

        enum class Quality { Base, Hd, Uhd } quality = Quality::Base;
        std::string_view cleanStem = stem;

        auto stripQuality = [&](std::string_view& s) {
            if (s.ends_with("-uhd")) {
                quality = Quality::Uhd;
                s.remove_suffix(4);
                return true;
            }
            if (s.ends_with("-hd")) {
                quality = Quality::Hd;
                s.remove_suffix(3);
                return true;
            }
            return false;
        };

        // Support both "<base>_<locale>-uhd.fnt" and "<base>-uhd_<locale>.fnt"
        bool strippedBeforeLocale = stripQuality(cleanStem);

        bool isLocaleSpecific = cleanStem.ends_with(localeSuffix) && cleanStem.size() > localeSuffix.size();
        if (isLocaleSpecific) {
            cleanStem.remove_suffix(localeSuffix.size());
        }

        if (!strippedBeforeLocale) {
            stripQuality(cleanStem);
        }

        if (cleanStem.empty()) continue;

        std::string modPath = fmt::format("{}/{}", modId, filename);
        std::string baseKey = fmt::format("{}.fnt", cleanStem);

        auto& targetMap = isLocaleSpecific ? m_localeFonts : m_genericFonts;
        auto& info = targetMap[baseKey];

        switch (quality) {
            case Quality::Base:
                info.hasBase = true;
                info.modPrefixedBase = modPath;
                break;
            case Quality::Hd:
                info.hasHd = true;
                info.modPrefixedHd = modPath;
                break;
            case Quality::Uhd:
                info.hasUhd = true;
                info.modPrefixedUhd = modPath;
                break;
        }

        m_modPathToOriginal[modPath] = baseKey;
        log::info(
            "  Registered {} font: {} -> {} ({})",
            isLocaleSpecific ? "locale" : "generic",
            baseKey,
            modPath,
            quality == Quality::Uhd ? "uhd" : (quality == Quality::Hd ? "hd" : "base")
        );
    }

    log::info(
        "FontManager loaded {} locale ({}) font(s) and {} generic font(s).",
        m_localeFonts.size(), m_locale, m_genericFonts.size()
    );
}

std::string FontManager::pickTargetPath(FontAvailability const& avail) const {
    if (avail.hasBase) {
        return avail.modPrefixedBase;
    }
    if (avail.hasUhd) {
        return avail.modPrefixedUhd;
    }
    return avail.modPrefixedHd;
}

std::string FontManager::lookupReplacement(std::string_view normalizedFontName) const {
    if (normalizedFontName == "gjFont19.fnt" && !isInWraithContext()) {
        return {};
    }
    std::string key(normalizedFontName);
    if (auto it = m_localeFonts.find(key); it != m_localeFonts.end()) {
        return pickTargetPath(it->second);
    }
    if (auto it = m_genericFonts.find(key); it != m_genericFonts.end()) {
        return pickTargetPath(it->second);
    }
    return {};
}

std::string FontManager::unwrapOriginalFont(char const* fontPath) const {
    if (!fontPath) {
        return {};
    }
    if (auto it = m_modPathToOriginal.find(fontPath); it != m_modPathToOriginal.end()) {
        return it->second;
    }
    return fontPath;
}

std::string FontManager::resolveFont(char const* originalFont) const {
    if (!originalFont || originalFont[0] == '\0') {
        return {};
    }

    std::string vanillaFont = unwrapOriginalFont(originalFont);
    if (!m_enabled || !m_replaceFonts || TranslationContext::shouldSkipFontReplacement()) {
        return vanillaFont;
    }

    std::string normalized = kp::utils::normalizeFontName(vanillaFont);
    if (std::string replacement = lookupReplacement(normalized); !replacement.empty()) {
        return replacement;
    }

    return vanillaFont;
}

bool FontManager::isExternalPackFont(std::string const& fontName) const {
    if (fontName.empty()) {
        return false;
    }
    auto* fileUtils = cocos2d::CCFileUtils::sharedFileUtils();
    if (!fileUtils) {
        return false;
    }

    std::string resolved = fileUtils->fullPathForFilename(fontName.c_str(), false);
    if (resolved.empty() || resolved == fontName) {
        return false;
    }

    std::string normResolved = normalizePathForCompare(std::move(resolved));
    std::string normModDir = normalizePathForCompare(Mod::get()->getResourcesDir().string());
    std::string normVanillaDir = normalizePathForCompare((geode::dirs::getGameDir() / "Resources").string());

    if (!normModDir.empty() && normResolved.starts_with(normModDir)) {
        return false;
    }
    if (!normVanillaDir.empty() && normResolved.starts_with(normVanillaDir)) {
        return false;
    }
    return true;
}

bool FontManager::hasHangulGlyphs(std::string const& fontPath) {
    auto const* charSet = getCharSet(fontPath);
    if (!charSet) {
        return false;
    }
    for (unsigned int cp : *charSet) {
        if ((cp >= 0xAC00 && cp <= 0xD7AF) || (cp >= 0x3130 && cp <= 0x318F)) {
            return true;
        }
    }
    return false;
}

std::string FontManager::resolveTexturePackFont(std::string_view normalizedFontName, std::string_view text) {
    constexpr std::string_view ext = ".fnt";
    if (!normalizedFontName.ends_with(ext)) {
        return {};
    }
    std::string_view stem = normalizedFontName.substr(0, normalizedFontName.size() - ext.size());

    // 1. Check if an active texture pack provides a locale-specific font (e.g. bigFont-uhd_ko_KR.fnt).
    std::string locCandidates[3] = {
        fmt::format("{}_{}.fnt", stem, m_locale),
        fmt::format("{}-uhd_{}.fnt", stem, m_locale),
        fmt::format("{}_{}-uhd.fnt", stem, m_locale),
    };
    for (auto const& cand : locCandidates) {
        if (isExternalPackFont(cand) && supportsText(cand, text)) {
            return cand;
        }
    }

    // 2. Check if an active texture pack overrides the base font AND includes Korean glyphs.
    std::string baseName(normalizedFontName);
    if (isExternalPackFont(baseName) && hasHangulGlyphs(baseName) && supportsText(baseName, text)) {
        return baseName;
    }

    return {};
}

std::unordered_set<unsigned int> const* FontManager::getCharSet(std::string const& modFontPath) {
    if (auto it = m_charSetCache.find(modFontPath); it != m_charSetCache.end()) {
        return &it->second;
    }
    if (m_failedFonts.contains(modFontPath)) {
        return nullptr;
    }

    auto* config = cocos2d::FNTConfigLoadFile(modFontPath.c_str());
    if (!config || !config->getCharacterSet()) {
        log::warn("Failed to read character set for font '{}'", modFontPath);
        m_failedFonts.insert(modFontPath);
        return nullptr;
    }

    auto const* srcSet = config->getCharacterSet();
    auto& cached = m_charSetCache[modFontPath];
    cached.insert(srcSet->begin(), srcSet->end());
    return &cached;
}

bool FontManager::supportsText(std::string const& modFontPath, std::string_view text) {
    if (text.empty()) {
        return true;
    }

    auto const* charSet = getCharSet(modFontPath);
    if (!charSet) {
        return false;
    }

    std::string_view cursor = text;
    uint32_t cp = 0;
    while (kp::utils::decodeNextUtf8(cursor, cp)) {
        // Control characters (\n, \r, \t) are layout instructions, not rendered glyphs.
        if (cp < 0x20) {
            continue;
        }
        if (!charSet->contains(cp)) {
            return false;
        }
    }
    return true;
}

std::string FontManager::resolveFontForText(char const* originalFont, std::string_view text) {
    if (!originalFont || originalFont[0] == '\0') {
        return {};
    }

    std::string vanillaFont = unwrapOriginalFont(originalFont);
    if (!m_enabled || !m_replaceFonts) {
        return vanillaFont;
    }

    // Inside level TextGameObjects, keep original GD fonts unless the text actually contains localized glyphs.
    if (TranslationContext::shouldSkipFontReplacement() && !kp::utils::containsLocalizedScript(text)) {
        return vanillaFont;
    }

    std::string normalized = kp::utils::normalizeFontName(vanillaFont);

    // Unified texture-pack mode: when the bundled pack search path is active and provides
    // this base font (e.g. bigFont-uhd.fnt), let Cocos2d-x and Happy Textures resolve it
    // directly for BOTH Korean and English text without per-string font switching.
    if (!m_activePackDir.empty() && m_packFonts.contains(normalized)) {
        return vanillaFont;
    }

    // Prioritize an active external texture pack's font whenever it supports Korean (or locale font).
    if (std::string packFont = resolveTexturePackFont(normalized, text); !packFont.empty()) {
        return packFont;
    }

    std::string candidate = lookupReplacement(normalized);

    if (!candidate.empty()) {
        // Unified font: always return the replacement font instead of switching back to
        // the vanilla English font for English-only strings.
        return candidate;
    }

    // Unbundled font (e.g. gjFont05.fnt) with localized script: prefer bigFont/chatFont, and never
    // fall back to a vanilla GD font that has zero localized glyphs even if a punctuation char is missing.
    if (kp::utils::containsLocalizedScript(text)) {
        std::string bigFallback = lookupReplacement("bigFont.fnt");
        if (!bigFallback.empty() && supportsText(bigFallback, text)) {
            return bigFallback;
        }
        std::string chatFallback = lookupReplacement("chatFont.fnt");
        if (!chatFallback.empty() && supportsText(chatFallback, text)) {
            return chatFallback;
        }
        if (!bigFallback.empty()) {
            return bigFallback;
        }
        if (!chatFallback.empty()) {
            return chatFallback;
        }
    }

    return vanillaFont;
}

bool FontManager::hasFont(std::string_view normalizedFontName) const {
    if (normalizedFontName == "gjFont19.fnt" && !isInWraithContext()) {
        return false;
    }
    std::string key(normalizedFontName);
    return m_localeFonts.contains(key) || m_genericFonts.contains(key);
}

} // namespace kp
