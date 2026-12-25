#include <Geode/Geode.hpp>
#include <Geode/modify/CommentCell.hpp>
#include <Geode/modify/CustomSongWidget.hpp>
#include <Geode/modify/GJScoreCell.hpp>
#include <Geode/modify/LevelCell.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelListCell.hpp>
#include <Geode/modify/LevelListLayer.hpp>
#include <Geode/modify/ProfilePage.hpp>

#include "../../core/TranslationContext.hpp"

using namespace geode::prelude;

namespace {
struct LevelProperNounGuards {
    kp::TranslationContext::ProtectedStringGuard levelName;
    kp::TranslationContext::ProtectedStringGuard creatorName;

    explicit LevelProperNounGuards(GJGameLevel* level)
        : levelName(level ? level->m_levelName : std::string())
        , creatorName(level ? level->m_creatorName : std::string()) {}
};

struct ListProperNounGuards {
    kp::TranslationContext::ProtectedStringGuard listName;
    kp::TranslationContext::ProtectedStringGuard creatorName;
    kp::TranslationContext::ProtectedStringGuard listDesc;

    explicit ListProperNounGuards(GJLevelList* list)
        : listName(list ? list->m_listName : std::string())
        , creatorName(list ? list->m_creatorName : std::string())
        , listDesc(list ? list->m_listDesc : std::string()) {}
};
} // namespace

class $modify(KPLevelInfoLayerHook, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelInfoLayer");
        LevelProperNounGuards properNouns(level);
        return LevelInfoLayer::init(level, challenge);
    }

    void levelDownloadFinished(GJGameLevel* level) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelInfoLayer");
        LevelProperNounGuards properNouns(level);
        LevelInfoLayer::levelDownloadFinished(level);
    }

    void updateLabelValues() {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelInfoLayer");
        LevelProperNounGuards properNouns(this->m_level);
        LevelInfoLayer::updateLabelValues();
    }
};

class $modify(KPLevelCellHook, LevelCell) {
    void loadFromLevel(GJGameLevel* level) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelCell");
        LevelProperNounGuards properNouns(level);
        LevelCell::loadFromLevel(level);
    }

    void loadCustomLevelCell() {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelCell");
        LevelProperNounGuards properNouns(this->m_level);
        LevelCell::loadCustomLevelCell();
    }

    void loadLocalLevelCell() {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelCell");
        LevelProperNounGuards properNouns(this->m_level);
        LevelCell::loadLocalLevelCell();
    }
};

class $modify(KPCommentCellHook, CommentCell) {
    void loadFromComment(GJComment* comment) {
        kp::TranslationContext::ScopeGuard scopeGuard("CommentCell");
        kp::TranslationContext::ProtectedStringGuard commentGuard(
            comment ? comment->m_commentString : std::string()
        );
        kp::TranslationContext::ProtectedStringGuard userGuard(
            comment ? comment->m_userName : std::string()
        );
        CommentCell::loadFromComment(comment);
    }
};

class $modify(KPProfilePageHook, ProfilePage) {
    bool init(int accountID, bool ownProfile) {
        kp::TranslationContext::ScopeGuard scopeGuard("ProfilePage");
        return ProfilePage::init(accountID, ownProfile);
    }

    void loadPageFromUserInfo(GJUserScore* score) {
        kp::TranslationContext::ScopeGuard scopeGuard("ProfilePage");
        kp::TranslationContext::ProtectedStringGuard userGuard(
            score ? score->m_userName : std::string()
        );
        ProfilePage::loadPageFromUserInfo(score);
    }
};

class $modify(KPCustomSongWidgetHook, CustomSongWidget) {
    void updateSongInfo() {
        kp::TranslationContext::ScopeGuard scopeGuard("CustomSongWidget");
        std::string songName = this->m_songInfoObject ? this->m_songInfoObject->m_songName : std::string();
        std::string artistName = this->m_songInfoObject ? this->m_songInfoObject->m_artistName : std::string();
        std::string songByArtist = (!songName.empty() && !artistName.empty())
            ? (songName + " - " + artistName)
            : std::string();
        std::string artistBySong = (!songName.empty() && !artistName.empty())
            ? (artistName + " - " + songName)
            : std::string();
        kp::TranslationContext::ProtectedStringGuard songGuard(std::move(songName));
        kp::TranslationContext::ProtectedStringGuard artistGuard(std::move(artistName));
        kp::TranslationContext::ProtectedStringGuard songArtistGuard(std::move(songByArtist));
        kp::TranslationContext::ProtectedStringGuard artistSongGuard(std::move(artistBySong));
        CustomSongWidget::updateSongInfo();
    }
};

class $modify(KPGJScoreCellHook, GJScoreCell) {
    void loadFromScore(GJUserScore* score) {
        kp::TranslationContext::ScopeGuard scopeGuard("GJScoreCell");
        kp::TranslationContext::ProtectedStringGuard userGuard(
            score ? score->m_userName : std::string()
        );
        GJScoreCell::loadFromScore(score);
    }
};

class $modify(KPLevelListCellHook, LevelListCell) {
    void loadFromList(GJLevelList* list) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelListCell");
        ListProperNounGuards properNouns(list);
        LevelListCell::loadFromList(list);
    }
};

class $modify(KPLevelListLayerHook, LevelListLayer) {
    bool init(GJLevelList* list) {
        kp::TranslationContext::ScopeGuard scopeGuard("LevelListLayer");
        ListProperNounGuards properNouns(list);
        return LevelListLayer::init(list);
    }
};
