#include "UntranslatedScanner.hpp"
#include "TranslationManager.hpp"
#include "../hooks/text/TextHooks.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/CCTextInputNode.hpp>
#include <Geode/binding/CommentCell.hpp>
#include <Geode/binding/CustomSongWidget.hpp>
#include <Geode/binding/DailyLevelNode.hpp>
#include <Geode/binding/EditLevelLayer.hpp>
#include <Geode/binding/EndLevelLayer.hpp>
#include <Geode/binding/FriendRequestPopup.hpp>
#include <Geode/binding/GJAccountManager.hpp>
#include <Geode/binding/GJBaseGameLayer.hpp>
#include <Geode/binding/GJComment.hpp>
#include <Geode/binding/GJFriendRequest.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/GJLevelList.hpp>
#include <Geode/binding/GJMapPack.hpp>
#include <Geode/binding/GJMessageCell.hpp>
#include <Geode/binding/GJMessagePopup.hpp>
#include <Geode/binding/GJRequestCell.hpp>
#include <Geode/binding/GJScoreCell.hpp>
#include <Geode/binding/GJSearchObject.hpp>
#include <Geode/binding/GJUserMessage.hpp>
#include <Geode/binding/GJUserScore.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/GauntletLayer.hpp>
#include <Geode/binding/InfoLayer.hpp>
#include <Geode/binding/LeaderboardsLayer.hpp>
#include <Geode/binding/LevelBrowserLayer.hpp>
#include <Geode/binding/LevelCell.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/LevelInfoLayer.hpp>
#include <Geode/binding/LevelListCell.hpp>
#include <Geode/binding/LevelListLayer.hpp>
#include <Geode/binding/LevelPage.hpp>
#include <Geode/binding/MapPackCell.hpp>
#include <Geode/binding/MultilineBitmapFont.hpp>
#include <Geode/binding/PauseLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/ProfilePage.hpp>
#include <Geode/binding/ShareLevelLayer.hpp>
#include <Geode/binding/SongInfoObject.hpp>
#include <Geode/binding/TextArea.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/MDTextArea.hpp>
#include <Geode/ui/OverlayManager.hpp>
#include <Geode/ui/TextArea.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/base64.hpp>

#include <algorithm>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

namespace kp {

namespace {

class ScannerSchedulerTarget : public cocos2d::CCObject {
public:
    void onTick(float) {
        auto& tm = TranslationManager::get();
        if (tm.isEnabled() && tm.isLoggingUntranslated()) {
            UntranslatedScanner::get().scanNow();
        }
    }
};

class ProperNounContext {
public:
    class ScopeGuard {
    public:
        explicit ScopeGuard(ProperNounContext& ctx)
            : m_ctx(ctx), m_prevSize(ctx.m_stack.size()) {}

        ~ScopeGuard() {
            m_ctx.m_stack.resize(m_prevSize);
        }

        ScopeGuard(ScopeGuard const&) = delete;
        ScopeGuard& operator=(ScopeGuard const&) = delete;

    private:
        ProperNounContext& m_ctx;
        std::size_t m_prevSize;
    };

    void add(std::string_view text) {
        if (!text.empty()) {
            m_stack.emplace_back(text);
        }
    }

    bool contains(std::string_view text) const {
        if (text.empty()) {
            return false;
        }
        for (auto const& item : m_stack) {
            if (item == text) {
                return true;
            }
        }
        return false;
    }

private:
    std::vector<std::string> m_stack;
};

void addUnpackedDescription(ProperNounContext& ctx, std::string const& rawDesc) {
    if (rawDesc.empty()) {
        return;
    }
    ctx.add(rawDesc);

    auto decoded = geode::utils::base64::decodeString(rawDesc, geode::utils::base64::Base64Variant::Url);
    if (decoded) {
        auto const& str = decoded.unwrap();
        if (!str.empty()) {
            bool printable = std::all_of(str.begin(), str.end(), [](unsigned char c) {
                return c >= 0x20 || c == '\n' || c == '\r' || c == '\t';
            });
            if (printable) {
                ctx.add(str);
            }
        }
    }
}

void addLevelProperNouns(ProperNounContext& ctx, GJGameLevel* level, bool allowMainOrUser = true) {
    if (!level || !allowMainOrUser) {
        return;
    }
    ctx.add(level->m_levelName);
    ctx.add(level->m_creatorName);
    ctx.add(level->m_tempName);
    addUnpackedDescription(ctx, level->m_levelDesc);
}

void addListProperNouns(ProperNounContext& ctx, GJLevelList* list) {
    if (!list) {
        return;
    }
    ctx.add(list->m_listName);
    ctx.add(list->m_creatorName);
    addUnpackedDescription(ctx, list->m_listDesc);
}

void addScoreProperNouns(ProperNounContext& ctx, GJUserScore* score) {
    if (!score) {
        return;
    }
    ctx.add(score->m_userName);
    ctx.add(score->m_customString);
}

void addSongProperNouns(ProperNounContext& ctx, SongInfoObject* song) {
    if (!song) {
        return;
    }
    ctx.add(song->m_songName);
    ctx.add(song->m_artistName);
    ctx.add(song->m_extraArtistNames);
    if (!song->m_songName.empty() && !song->m_artistName.empty()) {
        ctx.add(song->m_songName + " - " + song->m_artistName);
        ctx.add(song->m_artistName + " - " + song->m_songName);
    }
}

void addCommentProperNouns(ProperNounContext& ctx, GJComment* comment) {
    if (!comment) {
        return;
    }
    ctx.add(comment->m_commentString);
    ctx.add(comment->m_userName);
}

void addMessageProperNouns(ProperNounContext& ctx, GJUserMessage* msg) {
    if (!msg) {
        return;
    }
    ctx.add(msg->m_username);
    ctx.add(msg->m_title);
    ctx.add(msg->m_content);
}

bool isProperNounNodeID(std::string_view id, std::string_view parentId) {
    if (id.empty()) {
        return false;
    }
    if (parentId == "ModItem" && id == "title-label") {
        return true;
    }
    return id == "player-username" ||
           id == "username-label" ||
           id == "user-name" ||
           id == "username" ||
           id == "level-name" ||
           id == "level-name-label" ||
           id == "creator-name" ||
           id == "creator-name-label" ||
           id == "author-name" ||
           id == "song-name-label" ||
           id == "artist-name-label" ||
           id == "song-label" ||
           id == "artist-label" ||
           id == "list-name" ||
           id == "list-name-label" ||
           id == "pack-name" ||
           id == "comment-text" ||
           id == "comment-label" ||
           id == "version-label" ||
           id == "developers-menu" ||
           id == "developers-button";
}

void collectContextForNode(cocos2d::CCNode* node, ProperNounContext& ctx, cocos2d::CCNode*& skipChild) {
    if (auto* bgl = typeinfo_cast<GJBaseGameLayer*>(node)) {
        addLevelProperNouns(ctx, bgl->m_level);
        skipChild = bgl->m_objectLayer;
        return;
    }
    if (auto* cell = typeinfo_cast<LevelCell*>(node)) {
        addLevelProperNouns(ctx, cell->m_level);
        return;
    }
    if (auto* info = typeinfo_cast<LevelInfoLayer*>(node)) {
        addLevelProperNouns(ctx, info->m_level);
        return;
    }
    if (auto* page = typeinfo_cast<LevelPage*>(node)) {
        // Keep "Coming Soon!" (m_levelID <= 0) eligible while protecting real official level names.
        if (page->m_level && page->m_level->m_levelID.value() > 0) {
            addLevelProperNouns(ctx, page->m_level);
        }
        return;
    }
    if (auto* edit = typeinfo_cast<EditLevelLayer*>(node)) {
        addLevelProperNouns(ctx, edit->m_level);
        ctx.add(edit->m_levelName);
        addUnpackedDescription(ctx, edit->m_levelDesc);
        return;
    }
    if (auto* share = typeinfo_cast<ShareLevelLayer*>(node)) {
        addLevelProperNouns(ctx, share->m_level);
        return;
    }
    if (auto* daily = typeinfo_cast<DailyLevelNode*>(node)) {
        addLevelProperNouns(ctx, daily->m_level);
        return;
    }
    if (auto* gauntlet = typeinfo_cast<GauntletLayer*>(node)) {
        if (gauntlet->m_levels) {
            for (unsigned int i = 0; i < gauntlet->m_levels->count(); ++i) {
                addLevelProperNouns(
                    ctx,
                    typeinfo_cast<GJGameLevel*>(gauntlet->m_levels->objectAtIndex(i))
                );
            }
        }
        return;
    }
    if (auto* packCell = typeinfo_cast<MapPackCell*>(node)) {
        if (packCell->m_mapPack) {
            ctx.add(packCell->m_mapPack->m_packName);
            if (packCell->m_mapPack->m_levels) {
                for (unsigned int i = 0; i < packCell->m_mapPack->m_levels->count(); ++i) {
                    addLevelProperNouns(
                        ctx,
                        typeinfo_cast<GJGameLevel*>(packCell->m_mapPack->m_levels->objectAtIndex(i))
                    );
                }
            }
        }
        return;
    }
    if (auto* listCell = typeinfo_cast<LevelListCell*>(node)) {
        addListProperNouns(ctx, listCell->m_levelList);
        return;
    }
    if (auto* listLayer = typeinfo_cast<LevelListLayer*>(node)) {
        addListProperNouns(ctx, listLayer->m_levelList);
        return;
    }
    if (auto* commentCell = typeinfo_cast<CommentCell*>(node)) {
        addCommentProperNouns(ctx, commentCell->m_comment);
        return;
    }
    if (auto* profile = typeinfo_cast<ProfilePage*>(node)) {
        addScoreProperNouns(ctx, profile->m_score);
        if (profile->m_usernameLabel) {
            if (char const* s = profile->m_usernameLabel->getString(); s && s[0] != '\0') {
                ctx.add(s);
            }
        }
        if (auto* glm = GameLevelManager::sharedState()) {
            if (auto it = glm->m_accountIdToUsernameMap.find(profile->m_accountID);
                it != glm->m_accountIdToUsernameMap.end()) {
                ctx.add(it->second);
            }
        }
        return;
    }
    if (auto* scoreCell = typeinfo_cast<GJScoreCell*>(node)) {
        addScoreProperNouns(ctx, scoreCell->m_score);
        return;
    }
    if (auto* reqCell = typeinfo_cast<GJRequestCell*>(node)) {
        addScoreProperNouns(ctx, reqCell->m_score);
        return;
    }
    if (auto* reqPopup = typeinfo_cast<FriendRequestPopup*>(node)) {
        if (reqPopup->m_request) {
            ctx.add(reqPopup->m_request->m_message);
        }
        return;
    }
    if (auto* msgCell = typeinfo_cast<GJMessageCell*>(node)) {
        addMessageProperNouns(ctx, msgCell->m_message);
        return;
    }
    if (auto* msgPopup = typeinfo_cast<GJMessagePopup*>(node)) {
        addMessageProperNouns(ctx, msgPopup->m_message);
        return;
    }
    if (auto* infoLayer = typeinfo_cast<InfoLayer*>(node)) {
        addLevelProperNouns(ctx, infoLayer->m_level);
        addScoreProperNouns(ctx, infoLayer->m_score);
        addListProperNouns(ctx, infoLayer->m_levelList);
        return;
    }
    if (auto* songWidget = typeinfo_cast<CustomSongWidget*>(node)) {
        addSongProperNouns(ctx, songWidget->m_songInfoObject);
        return;
    }
    if (typeinfo_cast<PauseLayer*>(node)) {
        if (auto* pl = PlayLayer::get()) {
            addLevelProperNouns(ctx, pl->m_level);
        }
        return;
    }
    if (auto* endLayer = typeinfo_cast<EndLevelLayer*>(node)) {
        if (endLayer->m_playLayer) {
            addLevelProperNouns(ctx, endLayer->m_playLayer->m_level);
        }
        return;
    }
    if (auto* browser = typeinfo_cast<LevelBrowserLayer*>(node)) {
        if (browser->m_searchObject && !browser->m_searchObject->m_searchQuery.empty()) {
            ctx.add(browser->m_searchObject->m_searchQuery);
        }
        if (browser->m_levels) {
            for (unsigned int i = 0; i < browser->m_levels->count(); ++i) {
                auto* obj = browser->m_levels->objectAtIndex(i);
                if (auto* lvl = typeinfo_cast<GJGameLevel*>(obj)) {
                    addLevelProperNouns(ctx, lvl);
                } else if (auto* list = typeinfo_cast<GJLevelList*>(obj)) {
                    addListProperNouns(ctx, list);
                } else if (auto* pack = typeinfo_cast<GJMapPack*>(obj)) {
                    ctx.add(pack->m_packName);
                }
            }
        }
        return;
    }
    if (auto* lb = typeinfo_cast<LeaderboardsLayer*>(node)) {
        if (lb->m_userScores) {
            for (unsigned int i = 0; i < lb->m_userScores->count(); ++i) {
                addScoreProperNouns(
                    ctx,
                    typeinfo_cast<GJUserScore*>(lb->m_userScores->objectAtIndex(i))
                );
            }
        }
        return;
    }

    std::string_view nodeId = node->getID();
    if (nodeId == "ModsLayer" || nodeId.starts_with("geode.loader/popup-") || nodeId.starts_with("popup-")) {
        for (auto* mod : Loader::get()->getAllMods()) {
            if (!mod) continue;
            ctx.add(mod->getName());
            ctx.add(mod->getID());
            for (auto const& dev : mod->getDevelopers()) {
                ctx.add(dev);
            }
        }
    }
}

struct ScanState {
    TranslationManager& tm;
    ProperNounContext ctx;
    std::unordered_set<cocos2d::CCNode const*> visited;
    std::size_t addedCount = 0;

    void tryRecord(std::string_view text) {
        if (text.empty() || ctx.contains(text)) {
            return;
        }
        if (tm.recordUntranslated(text)) {
            ++addedCount;
        }
    }

    void visit(cocos2d::CCNode* node, std::string_view parentId = {}) {
        if (!node || !visited.insert(node).second) {
            return;
        }
        if (typeinfo_cast<GameObject*>(node)) {
            return;
        }

        std::string_view nodeId = node->getID();
        if (isProperNounNodeID(nodeId, parentId)) {
            return;
        }

        ProperNounContext::ScopeGuard scopeGuard(ctx);
        cocos2d::CCNode* skipChild = nullptr;
        collectContextForNode(node, ctx, skipChild);

        if (auto* input = typeinfo_cast<CCTextInputNode*>(node)) {
            tryRecord(input->m_caption);
            bool isEmpty = !input->m_textField ||
                           !input->m_textField->getString() ||
                           input->m_textField->getString()[0] == '\0';
            if (isEmpty && input->m_textLabel) {
                if (char const* labelStr = input->m_textLabel->getString()) {
                    tryRecord(labelStr);
                }
            }
            return;
        }

        if (auto* gInput = typeinfo_cast<geode::TextInput*>(node)) {
            if (auto* ph = gInput->getPlaceholderLabel()) {
                tryRecord(ph->getText());
            }
            if (auto* cap = gInput->getCaptionLabel()) {
                tryRecord(cap->getText());
            }
            return;
        }

        if (auto* tf = typeinfo_cast<cocos2d::CCTextFieldTTF*>(node)) {
            if (char const* placeholder = tf->getPlaceHolder()) {
                tryRecord(placeholder);
            }
            return;
        }

        if (auto* ta = typeinfo_cast<TextArea*>(node)) {
            std::string raw = kp::hooks::getRecordedTextAreaString(ta);
            if (raw.empty() && ta->m_label) {
                raw = kp::hooks::getRecordedMultilineFontString(ta->m_label);
            }
            tryRecord(raw);
            return;
        }

        if (auto* mbf = typeinfo_cast<MultilineBitmapFont*>(node)) {
            tryRecord(kp::hooks::getRecordedMultilineFontString(mbf));
            return;
        }

        if (auto* sta = typeinfo_cast<geode::SimpleTextArea*>(node)) {
            tryRecord(sta->getText());
            return;
        }

        if (auto* md = typeinfo_cast<geode::MDTextArea*>(node)) {
            tryRecord(md->getText());
            return;
        }

        if (auto* gLabel = typeinfo_cast<geode::Label*>(node)) {
            tryRecord(gLabel->getText());
            return;
        }

        if (auto* bmf = typeinfo_cast<cocos2d::CCLabelBMFont*>(node)) {
            if (char const* str = bmf->getString()) {
                tryRecord(str);
            }
            return;
        }

        if (auto* proto = typeinfo_cast<cocos2d::CCLabelProtocol*>(node)) {
            if (char const* str = proto->getString()) {
                tryRecord(str);
            }
        }

        if (auto* children = node->getChildren()) {
            for (unsigned int i = 0; i < children->count(); ++i) {
                auto* child = static_cast<cocos2d::CCNode*>(children->objectAtIndex(i));
                if (child && child != skipChild) {
                    visit(child, nodeId);
                }
            }
        }
    }
};

} // namespace

UntranslatedScanner& UntranslatedScanner::get() {
    static UntranslatedScanner instance;
    return instance;
}

void UntranslatedScanner::start() {
    if (m_started) {
        return;
    }
    m_started = true;

    geode::Loader::get()->queueInMainThread([]() {
        static geode::Ref<ScannerSchedulerTarget> target = new ScannerSchedulerTarget();
        if (auto* director = cocos2d::CCDirector::sharedDirector()) {
            if (auto* scheduler = director->getScheduler()) {
                scheduler->scheduleSelector(
                    schedule_selector(ScannerSchedulerTarget::onTick),
                    target.data(),
                    0.4f,
                    false
                );
            }
        }
    });
}

void UntranslatedScanner::requestScan() {
    auto& tm = TranslationManager::get();
    if (!tm.isEnabled() || !tm.isLoggingUntranslated() || m_scanQueued || m_scanning) {
        return;
    }
    m_scanQueued = true;
    geode::Loader::get()->queueInMainThread([this]() {
        m_scanQueued = false;
        scanNow();
    });
}

void UntranslatedScanner::scanNow() {
    auto& tm = TranslationManager::get();
    if (!tm.isEnabled() || !tm.isLoggingUntranslated() || m_scanning) {
        return;
    }

    m_scanning = true;
    struct ResetGuard {
        bool& flag;
        ~ResetGuard() { flag = false; }
    } resetGuard{m_scanning};

    ScanState state{tm, {}, {}, 0};

    if (auto* gm = GameManager::sharedState()) {
        state.ctx.add(gm->m_playerName);
    }
    if (auto* am = GJAccountManager::sharedState()) {
        state.ctx.add(am->m_username);
    }
    if (auto* pl = PlayLayer::get()) {
        addLevelProperNouns(state.ctx, pl->m_level);
    }
    if (auto* lel = LevelEditorLayer::get()) {
        addLevelProperNouns(state.ctx, lel->m_level);
    }

    if (auto* director = cocos2d::CCDirector::sharedDirector()) {
        if (auto* scene = director->getRunningScene()) {
            if (auto* transition = typeinfo_cast<cocos2d::CCTransitionScene*>(scene)) {
                state.visit(transition->m_pInScene);
            }
            state.visit(scene);
        }
        if (auto* notifNode = director->getNotificationNode()) {
            state.visit(notifNode);
        }
    }
    if (auto* overlay = geode::OverlayManager::get()) {
        state.visit(overlay);
    }

    if (state.addedCount > 0) {
        tm.flushUntranslatedIfDirty();
    }
}

} // namespace kp
