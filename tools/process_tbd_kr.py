#!/usr/bin/env python3
"""
Clean and restructure resources/lang/TBD_KR.json:
1. Remove code, shader, and internal non-UI strings.
2. Reconstruct split sentences into their exact full multiline C-strings from
   GeometryDash.exe (removing broken single-line fragments and polishing split
   Korean translations into seamless complete sentences).
3. Move all printf format-specifier entries (and dynamic C++ concatenated
   templates) into `"patterns"` using ECMAScript regex rules compatible with
   src/core/TranslationManager.cpp (`std::regex_match` + `$1`..`$N`).
"""

from __future__ import annotations

import json
import os
import re
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent.parent
LANG_DIR = BASE_DIR / "resources" / "lang"
TBD_KR_PATH = LANG_DIR / "TBD_KR.json"
KO_KR_PATH = LANG_DIR / "ko_KR.json"
EXE_PATH = Path(os.environ.get("GD_EXE", "GeometryDash.exe"))

RE_REAL_FMT = re.compile(
    r"%(?:\d+\$)?[+\-#0]*(?:\d+)?(?:\.\d+)?(?:ll|l|z)?[diufscxXeEgG]"
)

# --- 1. Code / internal / non-translatable strings to remove completely ---
CODE_AND_INTERNAL_DELETE = {
    # GLSL shader code
    "result *= _motionBlurMult; // 1/(9 - 20 * _blurFade)",
    # Internal fallback font / character whitelist / HTTP keys / placeholder
    "Thonburi",
    "AccountBackupURL",
    "AccountSyncURL",
    "0123456789 abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_.",
    "Temp",
    "coin",
    # Internal controller button keybind IDs & modifier prefixes
    "C2Back", "CBack", "C2Start", "CStart",
    "C2Down", "CDown", "C2Up",
    "CRRight", "CRLeft", "C2Right", "CRight", "C2Left", "CLeft",
    "CLDown", "CLUp", "CLRight", "CLLeft", "CRDown", "CRUp",
    "Shift+", "Alt+",
    # Pure non-verbal delay dots (no translatable text)
    ".<d010>.<d010>.<d010>.<d010>.",
    ".<d010>.<d010>.",
    ".<d030>.<d030>.",
    ".<d010>.<d010>.<d010>",
    "<d010>.<d010>.<d010>.",
    "<cl>.<d030>.<d030>.<d030></c>",
    "<cl>.<d010>.<d010>.<d010>.</c>",
    "<cl><d010>.<d010>.<d010>.</c>",
    # Pure format-only or untranslatable technical wrappers (key == value with no Korean text)
    "<cg>%s</c>",
    "<cl>%s</c>",
    "<cy>%s</c>",
    "<cy>%i:</c> %s",
    "SFX %i",
    "ID: %i",
    "BPM: %i",
    "BPM: %i (%i)",
    "   Rev: %i",
    "Rev. %i",
    "<cl>Discord:</c> @%s",
    "Start Pos %i: %s",
    "R: %i (%i- / %i+)",
    "SFX: <cg>",
    "CID: ",
    "LDM: ",
    "SFX: ",
    # Raw unusable C++ concatenation shards (replaced by full patterns below where applicable)
    "Delete <cg>",
    "</c> from the server?",
    "Delete the backup <cy>",
    "</c> from ",
    "Replace current keybinds with <cy>",
    "</c> actions from file?",
    " unknown skipped)</c>",
    "Updated: <cy>",
    "Pack ID: <cy>",
    "Visibility: <cy>",
    " ago</c>",
    " by <cg>",
    " - since ",
    " - top: ",
    " CASE",
    " Permanent",
    " (Read-Only)",
    " (Unlisted)",
    " (Friends Only)",
    " - Settings",
    " Autosave",
    " + Controller",
    "Case closed, ",
    "Overrides ",
    "Used by ",
    "Already used by ",
    "Advisor: Suggest ",
    "Joined ",
    "Last action: ",
    "Dismissed ",
    "Deleted ",
    "Queue muted ",
    "<cr>Unavailable:</c> ",
    "<cy>Invited:</c> ",
    "<cg>Added:</c> ",
    " and the <cr>case</c>",
    # Broken trailing-colon / prefix fragments that only exist inside dynamic concatenations
    "<co>Progress</c>: ",
    "ParticleC: ",
}

# --- 2. Hand-polished complete Korean translations for split multiline exact strings ---
# Keys are the EXACT null-terminated strings from GeometryDash.exe.
HAND_POLISHED_MULTILINE_EXACT: dict[str, str] = {
    "Create an <cg>account</c> to\ncompare scores\n <cl>Online</c>!": (
        "<cg>계정</c>을 만들어\n<cl>온라인</c>에서\n기록을 비교해 보세요!"
    ),
    "Create an <cg>account</c> to\ncompare scores\nwith <cl>Friends</c>!": (
        "<cg>계정</c>을 만들어\n<cl>친구</c>와 함께\n기록을 비교해 보세요!"
    ),
    "Subscribe to <cg>Geometry Dash Spotlight</c> on <cr>YouTube</c>\nto unlock this <cy>chest</c>!": (
        "<cr>YouTube</c>에서 <cg>Geometry Dash Spotlight</c>을 구독하고\n이 <cy>상자</c>를 해금하세요!"
    ),
    "Success! Leaderboard Moderator\naccess granted.": (
        "성공! 리더보드 관리자\n권한이 부여되었습니다."
    ),
    "Disabled by\nParental Controls": "자녀 보호 기능으로\n비활성화됨",
    "Enable Platformer\nSaves": "플랫포머 저장\n활성화",
    "No favorite saves\nin backup": "즐겨찾기 저장\n백업 제외",
    "Friends\nOnly": "친구\n전용",
    "Pitch\nSteps": "음높이\n단계",
    "Perf\nLog": "성능\n로그",
    "<cr>Death markers</c> stay visible in <cl>Practice mode</c>,\nfrom a <cy>Start pos</c>, or in your <cg>local created</c> levels.\nNormal runs use the <cp>Frequency</c> setting.": (
        "<cr>사망 마커</c>는 <cl>연습 모드</c>, <cy>Start Pos</c> 플레이,\n"
        "또는 <cg>로컬 제작</c> 레벨에서 계속 표시됩니다.\n"
        "일반 플레이에서는 <cp>빈도</c> 설정이 적용됩니다."
    ),
    "Accounts get points from blocked text (1 each, last 7 days)\nand player reports (3 each). When the points reach a threshold\na case opens and the account is added to the Moderation Queue.\n\n<cg>Reported</c> shows player reports. <cg>Filter</c> shows text caught by the filter:\nBlocked text was never sent, Censored text was sent with words starred.\nDim rows were already reviewed.\n\n<cg>History</c> shows all moderator actions on this account.\n\nBans and deletes do not close the case. Press <cg>Clear</c> when you are finished.\nThis clears the reports, closes the case and logs the result.": (
        "계정은 차단된 텍스트(최근 7일간 건당 1점)와\n"
        "플레이어 신고(건당 3점)로 점수가 누적됩니다. 점수가 기준치에 도달하면\n"
        "케이스가 열리고 해당 계정이 관리 대기열에 추가됩니다.\n\n"
        "<cg>신고됨</c>에는 플레이어 신고가, <cg>필터</c>에는 필터에 감지된 텍스트가 표시됩니다:\n"
        "차단된 텍스트는 전송되지 않았으며, 검열된 텍스트는 일부 단어가 별표(*) 처리되어 전송되었습니다.\n"
        "흐리게 표시된 항목은 이미 검토가 완료된 내역입니다.\n\n"
        "<cg>기록</c>에는 이 계정에 대한 모든 관리자 조치 내역이 표시됩니다.\n\n"
        "차단이나 삭제만으로는 케이스가 종료되지 않습니다. 검토가 끝나면 <cg>초기화</c>를 누르세요.\n"
        "신고를 정리하고 케이스를 종료한 뒤 결과를 기록합니다."
    ),
    "Leaderboard Moderators review player <cy>stats</c> and remove invalid scores from the <cy>leaderboards</c>.\n<cl>--------------------</c>\n<cy>Leaderboard Moderators can only manage the leaderboards.\nThey cannot rate levels or moderate content.</c>": (
        "리더보드 관리자는 플레이어 <cy>통계</c>를 검토하고 부정한 기록을 <cy>리더보드</c>에서 제거합니다.\n"
        "<cl>--------------------</c>\n"
        "<cy>리더보드 관리자는 리더보드 관리만 할 수 있습니다.\n"
        "레벨 레이팅이나 콘텐츠 관리는 할 수 없습니다.</c>"
    ),
    "<cg>Local Markers:</c> Your deaths.\n<cl>Label counts your deaths near that spot.</c>\n \n<cr>Global Markers:</c> Online players.\n": (
        "<cg>로컬 마커:</c> 본인의 사망 위치.\n"
        "<cl>라벨은 해당 지점 부근에서의 본인 사망 횟수를 표시합니다.</c>\n \n"
        "<cr>글로벌 마커:</c> 온라인 플레이어들의 사망 위치.\n"
    ),
    "Ignore the selected <cg>requests</c>?\n<cy>They won't be notified.\nChange your mind under Ignored.</c>": (
        "선택한 <cg>요청</c>을 무시하시겠습니까?\n"
        "<cy>상대방에게는 알림이 가지 않습니다.\n"
        "무시됨 탭에서 언제든 변경할 수 있습니다.</c>"
    ),
    "Ignore this request?\n<cy>They won't be notified.\nChange your mind under Ignored.</c>": (
        "이 요청을 무시하시겠습니까?\n"
        "<cy>상대방에게는 알림이 가지 않습니다.\n"
        "무시됨 탭에서 언제든 변경할 수 있습니다.</c>"
    ),
    "Ignore this?\n<cy>They won't be notified.\nChange your mind under Ignored.</c>": (
        "이 항목을 무시하시겠습니까?\n"
        "<cy>상대방에게는 알림이 가지 않습니다.\n"
        "무시됨 탭에서 언제든 변경할 수 있습니다.</c>"
    ),
    "Clear this conversation?\n<cy>Your message history will be permanently deleted.\nFriends can still message you. Non-friends will need to send a new message request.</c>": (
        "이 대화를 비우시겠습니까?\n"
        "<cy>메시지 기록이 영구적으로 삭제됩니다.\n"
        "친구는 계속 메시지를 보낼 수 있으며, 친구가 아닌 경우 새 메시지 요청을 보내야 합니다.</c>"
    ),
    "This will clear <cr>all</c> platformer saves, <cy>including favorites</c>.\nContinue?": (
        "<cy>즐겨찾기를 포함한</c> <cr>모든</c> 플랫포머 저장 데이터가 초기화됩니다.\n계속하시겠습니까?"
    ),
    "This will clear platformer saves on all <cy>non-favorite</c> levels.\nContinue?": (
        "<cy>즐겨찾기가 아닌</c> 모든 레벨의 플랫포머 저장 데이터가 초기화됩니다.\n계속하시겠습니까?"
    ),
}

# Skip these leading-\n fragment-only C-strings (they are concatenated onto other strings at runtime)
SKIP_LEADING_NL_EXACT = {
    "\n<co>Progress</c>: ",
    "\nInvited users join when they accept.",
    "\nParticleC: ",
    "</c> from the server?\n<cy>(It will no longer be available online)</c>",
}

# --- 3. Hand-crafted patterns for split/multiline/concatenated/special format templates ---
# (Includes exact regex + natural Korean replacement with verified $1..$N indices!)
HAND_CRAFTED_PATTERNS: list[tuple[str, str]] = [
    # --- Reconstructed C++ concatenated dynamic strings ---
    (
        r"^Delete <cg>([^<]+)</c> from the server\?\n<cy>\(It will no longer be available online\)</c>$",
        "서버에서 <cg>$1</c>을(를) 삭제하시겠습니까?\n<cy>(온라인에서 더 이상 이용할 수 없게 됩니다)</c>",
    ),
    (
        r"^Delete the backup <cy>([^<]+)</c> from (.+)\?\n<cy>This cannot be undone\.</c>$",
        "$2의 백업 <cy>$1</c>을(를) 삭제하시겠습니까?\n<cy>이 작업은 되돌릴 수 없습니다.</c>",
    ),
    (
        r"^Delete the backup <cy>([^<]+)</c> from (.+)\?$",
        "$2의 백업 <cy>$1</c>을(를) 삭제하시겠습니까?",
    ),
    (
        r"^Replace current keybinds with <cy>(-?\d+)</c> actions from file\? <cr>\((-?\d+) unknown skipped\)</c>$",
        "현재 단축키를 파일의 <cy>$1</c>개 동작으로 교체하시겠습니까? <cr>(알 수 없는 항목 $2개 건너뜀)</c>",
    ),
    (
        r"^Replace current keybinds with <cy>(-?\d+)</c> actions from file\?$",
        "현재 단축키를 파일의 <cy>$1</c>개 동작으로 교체하시겠습니까?",
    ),
    (r"^Updated: <cy>([^<]+)</c>$", "업데이트: <cy>$1</c>"),
    (r"^Pack ID: <cy>([^<]+)</c>$", "팩 ID: <cy>$1</c>"),
    (r"^Visibility: <cy>([^<]+)</c>$", "공개 범위: <cy>$1</c>"),
    (r"^Overrides (.+)$", "덮어씀: $1"),
    (r"^Used by (.+)$", "사용 중: $1"),
    (r"^Already used by (.+)$", "이미 사용 중: $1"),
    (r"^Advisor: Suggest (.+)$", "어드바이저 추천: $1"),
    (r"^Joined (.+)$", "가입: $1"),
    (r"^Last action: (.+)$", "마지막 조치: $1"),
    (r"^Dismissed (.+)$", "기각됨: $1"),
    (r"^Deleted (.+)$", "삭제됨: $1"),
    (r"^Queue muted (.+)$", "대기열 뮤트됨 $1"),
    (r"^<cr>Unavailable:</c> (.+)$", "<cr>불가:</c> $1"),
    (r"^<cy>Invited:</c> (.+)$", "<cy>초대됨:</c> $1"),
    (r"^<cg>Added:</c> (.+)$", "<cg>추가됨:</c> $1"),

    # --- Reconstructed multiline format strings (with split sentences completed naturally) ---
    (
        r"^You need <cl>(-?\d+)</c> more <cy>keys</c> to\nunlock this (.+)$",
        "이 $2을(를) 해금하려면\n<cy>열쇠</c>가 <cl>$1</c>개 더 필요합니다",
    ),
    (
        r"^You need a <cy>key</c> to\nunlock this (.+)$",
        "이 $1을(를) 해금하려면\n<cy>열쇠</c>가 필요합니다",
    ),
    (
        r"^Do you want to <cg>buy</c> this <co>([^<]+)</c>\nfor <cy>([^<]+)</c> (.+)\?$",
        "<cy>$2</c> $3(으)로 이 <co>$1</c>을(를)\n<cg>구매</c>하시겠습니까?",
    ),
    (
        r"^Do you want to <cg>unlock</c><co>([^<]+)</c>\nfor <cy>([^<]+)</c> (.+)\?$",
        "<cy>$2</c> $3(으)로 <co>$1</c>을(를)\n<cg>해금</c>하시겠습니까?",
    ),
    (
        r"^Alright, alright\.<d010> If you collect\n<cy>(-?\d+)</c> <cl>Diamonds</c> I will let you in\.$",
        "알았어, 알았다고.<d010> <cl>다이아몬드</c> <cy>$1</c>개를\n모아 오면 들여보내 줄게.",
    ),
    (
        r"^<cr>I have big things planned\nfor you<d020></c> <cl>([^<]+)</c>\.$",
        "<cr>널 위해 큰 계획을\n세워 뒀거든<d020></c> <cl>$1</c>.",
    ),
    (
        r"^Collect <cy>(-?\d+)</c> more <cg>keys?</c>,<d020>\nand I will let you pass\.$",
        "<cg>열쇠</c>를 <cy>$1</c>개 더 모아 오면,<d020>\n지나가게 해줄게.",
    ),
    (
        r"^Leave this group chat\?\n<cy>Ownership will pass to the member who\nhas been here the longest\.</c>\n<cl>You can only rejoin if ([^<]+) invites you back\.</c>$",
        "이 그룹 채팅에서 나가시겠습니까?\n<cy>방장 권한은 이 채팅방에 가장 오래\n머무른 멤버에게 넘어갑니다.</c>\n<cl>$1이(가) 다시 초대해야만 재참여할 수 있습니다.</c>",
    ),
    (
        r"^Leave this group chat\?\n<cl>You can only rejoin if ([^<]+) invites you back\.</c>$",
        "이 그룹 채팅에서 나가시겠습니까?\n<cl>$1이(가) 다시 초대해야만 재참여할 수 있습니다.</c>",
    ),
    (
        r"^Clear this conversation\?\n<cy>Your message history will be permanently deleted\.\n([^<]+) can still message you unless you block or unfriend them\.</c>$",
        "이 대화를 비우시겠습니까?\n<cy>메시지 기록이 영구적으로 삭제됩니다.\n차단하거나 친구를 삭제하지 않는 한 $1님은 계속 메시지를 보낼 수 있습니다.</c>",
    ),
    (
        r"^Leave this conversation\?\n<cy>Your message history will be permanently deleted\.\n([^<]+) will need to send you a new message request to contact you again\.</c>$",
        "이 대화에서 나가시겠습니까?\n<cy>메시지 기록이 영구적으로 삭제됩니다.\n$1님이 다시 연락하려면 새 메시지 요청을 보내야 합니다.</c>",
    ),
    (
        r"^Followers: <cg>([^<]+)</c>\nFollowing: <cy>([^<]+)</c>\n<cy>Follower counts update once per hour\.\nA new follow can take up to an hour to show\.</c>$",
        "팔로워: <cg>$1</c>\n팔로잉: <cy>$2</c>\n<cy>팔로워 수는 1시간마다 업데이트됩니다.\n새 팔로우는 반영되기까지 최대 1시간이 걸릴 수 있습니다.</c>",
    ),
    (
        r"^You need an <cl>account</c> to (.+)\.\nYou can create one for free in the <cy>main menu</c>\.$",
        "$1 기능을 이용하려면 <cl>계정</c>이 필요합니다.\n<cy>메인 메뉴</c>에서 무료로 계정을 만들 수 있습니다.",
    ),
    (
        r"^Thank you for registering\.\nA confirmation email has been sent to your inbox <cy>([^<]+)</c>\.\nPlease <cg>activate</c> your account\.$",
        "회원가입해 주셔서 감사합니다.\n확인 이메일이 <cy>$1</c> 주소로 발송되었습니다.\n계정을 <cg>활성화</c>해 주세요.",
    ),
    (
        r"^Thank you for logging in\.\nYou have now linked your account:\n<cg>([^<]+)</c>$",
        "로그인해 주셔서 감사합니다.\n계정이 연동되었습니다:\n<cg>$1</c>",
    ),
    (
        r"^Are you sure you want to <cg>unlink</c> from the account <cl>([^<]+)</c>\?\n<cy>Unlinking will delete all data from this device\.</c>$",
        "<cl>$1</c> 계정의 <cg>연동을 해제</c>하시겠습니까?\n<cy>연동을 해제하면 이 기기의 모든 데이터가 삭제됩니다.</c>",
    ),
    (
        r"^Are you sure you want to <cr>remove</c> <cy>([^<]+)</c> from your friends list\?\nYour <cl>direct messages</c> with them will close\.$",
        "친구 목록에서 <cy>$1</c>을(를) <cr>삭제</c>하시겠습니까?\n해당 사용자와의 <cl>다이렉트 메시지</c>가 닫힙니다.",
    ),
    (
        r"^Are you sure you want to block <cg>([^<]+)</c>\?\n<cg>([^<]+)</c> will no longer be able to:\n- <cy>View your profile</c>\n- <cl>Send messages</c>\n- <cp>Send friend requests</c>\n- <cr>Messages from this user will be removed</c>\nYou will leave <cy>group chats</c> they own or group chats with only the two of you\. Other shared group chats are not affected\.$",
        "<cg>$1</c>을(를) 차단하시겠습니까?\n차단하면 <cg>$2</c>은(는) 더 이상 다음을 할 수 없습니다:\n- <cy>내 프로필 보기</c>\n- <cl>메시지 보내기</c>\n- <cp>친구 요청 보내기</c>\n- <cr>이 사용자의 메시지가 삭제됩니다</c>\n상대방이 방장인 <cy>그룹 채팅</c>이나 단둘이 있는 그룹 채팅에서 나가게 됩니다. 함께 참여 중인 다른 그룹 채팅에는 영향이 없습니다.",
    ),
    (
        r"^Are you sure you want to block <cg>([^<]+)</c>\?\n<cg>([^<]+)</c> will no longer be able to:\n- <cy>View your profile</c>\n- <cl>Send messages</c>\n- <cp>Send friend requests</c>\n- <cr>Messages from this user will be removed</c>$",
        "<cg>$1</c>을(를) 차단하시겠습니까?\n차단하면 <cg>$2</c>은(는) 더 이상 다음을 할 수 없습니다:\n- <cy>내 프로필 보기</c>\n- <cl>메시지 보내기</c>\n- <cp>친구 요청 보내기</c>\n- <cr>이 사용자의 메시지가 삭제됩니다</c>",
    ),
    (
        r"^Are you sure you want to block <cg>([^<]+)</c>\?\nThey will no longer be able to:\n-View your <cy>profile</c>\.\n-Send you a <cl>friend request</c>\.\n-Send you <cp>messages</c>, and all older messages from them will be <cr>deleted</c>\.$",
        "<cg>$1</c>을(를) 차단하시겠습니까?\n차단하면 상대방은 더 이상 다음을 할 수 없습니다:\n-내 <cy>프로필</c> 보기.\n-<cl>친구 요청</c> 보내기.\n-<cp>메시지</c> 보내기(이전 메시지는 모두 <cr>삭제</c>됩니다).",
    ),
    (
        r"^Allow <cg>([^<]+)</c> on <cy>Trending</c>\?\nOnly creators with a rated or sent level trend by default\.$",
        "<cg>$1</c>의 <cy>인기 급상승</c> 노출을 허용하시겠습니까?\n기본적으로 레이팅되었거나 추천된 레벨이 있는 제작자만 인기 급상승에 노출됩니다.",
    ),
    (
        r"^Ban <cg>([^<]+)</c> from <cy>Trending</c>\?\nTheir levels leave the tab now and stay out until allowed again\.$",
        "<cg>$1</c>의 <cy>인기 급상승</c> 노출을 차단하시겠습니까?\n해당 사용자의 레벨은 즉시 탭에서 제외되며, 다시 허용될 때까지 노출되지 않습니다.",
    ),
    (
        r"^Apply <cr>all bans</c> to <cg>([^<]+)</c> <cr>permanently</c>\?\nCovers comments, uploads and messages\.$",
        "<cg>$1</c>에게 <cr>모든 차단</c>을 <cr>영구적으로</c> 적용하시겠습니까?\n댓글, 업로드 및 메시지가 모두 포함됩니다.",
    ),
    (
        r"^Apply <cr>all bans</c> to <cg>([^<]+)</c> for <cy>([^<]+)</c>\?\nCovers comments, uploads and messages\.$",
        "<cg>$1</c>에게 <cy>$2</c> 동안 <cr>모든 차단</c>을 적용하시겠습니까?\n댓글, 업로드 및 메시지가 모두 포함됩니다.",
    ),
    (
        r"^Apply a <cr>permanent</c> message ban to <cg>([^<]+)</c>\?\nBlocks messages and friend requests\.$",
        "<cg>$1</c>의 메시지 전송을 <cr>영구 차단</c>하시겠습니까?\n메시지 및 친구 요청을 차단합니다.",
    ),
    (
        r"^Unmute <cg>([^<]+)</c>\?\nThey show up in the moderation queue again\.$",
        "<cg>$1</c>의 뮤트를 해제하시겠습니까?\n관리 대기열에 다시 표시됩니다.",
    ),
    (
        r"^Mute <cg>([^<]+)</c> in the <cy>moderation queue</c>\?\nReports still count, the account just gets no queue row\.$",
        "<cy>관리 대기열</c>에서 <cg>$1</c>을(를) 뮤트하시겠습니까?\n신고는 계속 누적되지만 대기열 목록에는 표시되지 않습니다.",
    ),
    (
        r"^Close the case on <cg>([^<]+)</c>\?\nClears the reports and the case\. What happened\?$",
        "<cg>$1</c>의 케이스를 종료하시겠습니까?\n신고와 케이스를 정리합니다. 어떤 조치를 취하셨나요?",
    ),
    (
        r"^Close the case on <cg>([^<]+)</c>\?\nEvery pick (.+)\. What happened\?$",
        "<cg>$1</c>의 케이스를 종료하시겠습니까?\n모든 선택지는 $2. 어떤 조치를 취하셨나요?",
    ),
    (
        r"^Close the case on <cg>([^<]+)</c>\?\nNothing to clear, this just logs the review\.$",
        "<cg>$1</c>의 케이스를 종료하시겠습니까?\n정리할 항목이 없으며 검토 내역만 기록됩니다.",
    ),
    (
        r"^Delete <cr>all</c> level, list and SFX comments from <cg>([^<]+)</c>\?\nProfile posts stay\. Cannot be undone\.$",
        "<cg>$1</c>의 <cr>모든</c> 레벨, 리스트 및 SFX 댓글을 삭제하시겠습니까?\n프로필 게시물은 유지됩니다. 이 작업은 되돌릴 수 없습니다.",
    ),
    (
        r"^Delete <cr>all</c> profile posts from <cg>([^<]+)</c>\?\nLevel comments stay\. Cannot be undone\.$",
        "<cg>$1</c>의 <cr>모든</c> 프로필 게시물을 삭제하시겠습니까?\n레벨 댓글은 유지됩니다. 이 작업은 되돌릴 수 없습니다.",
    ),
    (
        r"^Delete <cy>(-?\d+)</c> old backups?\?\n<cy>Keeps the newest (-?\d+) for each level\.</c>$",
        "오래된 백업 <cy>$1</c>개를 삭제하시겠습니까?\n<cy>각 레벨별로 최신 $2개만 유지합니다.</c>",
    ),
    (
        r"^Delete <cy>(-?\d+)</c> selected (.+?) by <cg>([^<]+)</c>\?\nThe text is removed from the server\. Cannot be undone\.$",
        "선택한 <cy>$1</c>개의 $2(<cg>$3</c> 작성)을(를) 삭제하시겠습니까?\n해당 텍스트가 서버에서 삭제되며 되돌릴 수 없습니다.",
    ),
    (
        r"^Delete <cy>(-?\d+)</c> selected backups? \((.+)\)\?\n<cy>This cannot be undone\.</c>$",
        "선택한 백업 <cy>$1</c>개 ($2)를 삭제하시겠습니까?\n<cy>이 작업은 되돌릴 수 없습니다.</c>",
    ),
    (
        r"^Delete all <cy>(-?\d+)</c> backups? \((.+)\)\?\n<cy>This cannot be undone\.</c>$",
        "모든 백업 <cy>$1</c>개 ($2)를 삭제하시겠습니까?\n<cy>이 작업은 되돌릴 수 없습니다.</c>",
    ),
    (
        r'^Delete this <cy>([^<]+)</c> by <cg>([^<]+)</c>\? Cannot be undone\.\n"([\s\S]+)"$',
        '이 <cy>$1</c>(<cg>$2</c> 작성)을(를) 삭제하시겠습니까? 되돌릴 수 없습니다.\n"$3"',
    ),
    (
        r"^Dismiss the reports on <cy>(-?\d+)</c> selected items? by <cg>([^<]+)</c>\?\nThe reports are removed, the content stays\. Cannot be undone\.$",
        "선택한 <cy>$1</c>개 항목(<cg>$2</c> 작성)의 신고를 기각하시겠습니까?\n신고는 제거되고 콘텐츠는 유지됩니다. 이 작업은 되돌릴 수 없습니다.",
    ),
    (
        r"^<cy>(-?\d+)</c> selected on this page\.\nDismiss keeps the text, Delete removes it\.$",
        "이 페이지에서 <cy>$1</c>개 선택됨.\n기각은 텍스트를 유지하고, 삭제는 텍스트를 제거합니다.",
    ),
    (
        r"^Everything by <cg>([^<]+)</c>\.\nTick rows on Reported or Filter to pick single items\.$",
        "<cg>$1</c>의 모든 항목.\n개별 항목을 선택하려면 신고됨 또는 필터 탭에서 항목을 체크하세요.",
    ),
    (
        r"^Make <cy>([^<]+)</c> the owner of this group chat\?\n<cy>Only the owner can kick members\.</c>$",
        "<cy>$1</c>님을 이 그룹 채팅의 방장으로 지정하시겠습니까?\n<cy>방장만 멤버를 내보낼 수 있습니다.</c>",
    ),
    (
        r"^Report (.+?) for:([\s\S]+)\nFalse reports may result in action against your own account\.$",
        "$1 신고 사유:$2\n허위 신고 시 본인 계정에 제재가 가해질 수 있습니다.",
    ),
    (
        r"^Sound pack #(-?\d+) was not found on the server\.\nUploaded as a new pack: <cy>(-?\d+)</c>$",
        "서버에서 사운드 팩 #$1을(를) 찾을 수 없습니다.\n새 팩으로 업로드됨: <cy>$2</c>",
    ),
    (
        r"^Sound pack uploaded\.\nPack ID: <cy>(-?\d+)</c>$",
        "사운드 팩이 업로드되었습니다.\n팩 ID: <cy>$1</c>",
    ),
    (
        r"^Stop notifications from <cg>([^<]+)</c>\?\nYou stay friends / followers\. Unmute from the Muted tab in your friends list\.$",
        "<cg>$1</c>의 알림을 끄시겠습니까?\n친구/팔로워 상태는 유지됩니다. 친구 목록의 알림 꺼짐 탭에서 다시 켤 수 있습니다.",
    ),
    (
        r"^There is a <cy>new</c> (.+) available\.\nSkip the current level and load the next\?$",
        "<cy>새로운</c> $1이(가) 있습니다.\n현재 레벨을 건너뛰고 다음 레벨을 불러오시겠습니까?",
    ),
    (
        r"^Unlock this (.+?) level for <cy>(-?\d+)</c> <cj>([^<]+)</c>\?\n([\s\S]+)$",
        "이 $1 레벨을 <cy>$2</c>개의 <cj>$3</c>로 해금하시겠습니까?\n$4",
    ),
    (
        r"^Uploaded: <cy>([^<]+) ago</c>\nUpdated: <cy>([^<]+) ago</c>$",
        "업로드: <cy>$1 전</c>\n업데이트: <cy>$2 전</c>",
    ),
    (
        r"^<cg>Scan complete\.</c>\nDiamonds: <cc>(-?\d+)</c>, Required: <cy>(-?\d+)</c>$",
        "<cg>스캔 완료.</c>\n다이아몬드: <cc>$1</c>, 필요: <cy>$2</c>",
    ),
    (
        r"^Backup failed\. Error code: (-?\d+)\n([\s\S]+)$",
        "백업에 실패했습니다. 오류 코드: $1\n$2",
    ),
    (
        r"^Backup failed\. Please try again later\.\n([\s\S]+)$",
        "백업에 실패했습니다. 잠시 후 다시 시도해 주세요.\n$1",
    ),
    (
        r"^You have reached the upper max limit of <cg>(-?\d+)</c> objects\. This limit can be removed completely, but it is <cr>not</c> recommended\. Levels with object count above this limit will display a <co>warning</c> when played online\.\n<cy>Unoptimized levels that use too many objects have a lower chance of being rated and featured\.</c>$",
        "최대 오브젝트 상한인 <cg>$1</c>개에 도달했습니다. 이 제한을 완전히 해제할 수 있지만 권장하지 <cr>않습니다</c>. 이 제한을 초과한 레벨은 온라인 플레이 시 <co>경고</c>가 표시됩니다.\n<cy>오브젝트를 지나치게 많이 사용한 미최적화 레벨은 레이팅 및 피처드될 확률이 낮아집니다.</c>",
    ),
    (
        r"^<cy>Stars:</c> (.+)\n<cb>Moons:</c> (.+)\n<cf>Diamonds:</c> (.+)\n<co>Secret Coins:</c> (.+)\n<cc>User Coins:</c> (.+)\n<cr>Demons:</c> (.+)$",
        "<cy>별:</c> $1\n<cb>달:</c> $2\n<cf>다이아몬드:</c> $3\n<co>비밀 코인:</c> $4\n<cc>유저 코인:</c> $5\n<cr>데몬:</c> $6",
    ),
    (
        r"^<cg>Game Version</c>: (.+)\n<cl>Objects</c>: (.+)\n<cy>Uploaded</c>: (.+)\n<cy>Updated</c>: (.+)$",
        "<cg>게임 버전</c>: $1\n<cl>오브젝트</c>: $2\n<cy>업로드</c>: $3\n<cy>업데이트</c>: $4",
    ),
    (
        r"^(.+) since <cy>([^<]+)</c>\n\((.+)\)$",
        "<cy>$2</c>부터 $1\n($3)",
    ),
    (
        r"^([\s\S]+)\.\n\n<cl>Reason: ([^<]+)</c>$",
        "$1.\n\n<cl>사유: $2</c>",
    ),
    (
        r"^([\s\S]+)\n<cg>Creator Points:</c> (.+)$",
        "$1\n<cg>크리에이터 포인트:</c> $2",
    ),
    (
        r"^([\s\S]+)\nOriginal: <cy>(-?\d+)</c>$",
        "$1\n원본: <cy>$2</c>",
    ),
    (
        r"^([\s\S]+)\n(.+) Requested: <cy>(-?\d+)</c>$",
        "$1\n$2 요청: <cy>$3</c>",
    ),
    (
        r"^Layer: (.+)\nZ: (.+)\n?$",
        "레이어: $1\nZ: $2",
    ),
    (
        r"^\n\nGame: (.+)\n\nUserID: (.+)\n\nAccount: (.+)\n\nPlatform: (-?\d+)\n\nVersion: (-?\d+) - (-?\d+)$",
        "\n\n게임: $1\n\n사용자 ID: $2\n\n계정: $3\n\n플랫폼: $4\n\n버전: $5 - $6",
    ),
    # --- Single-line patterns needing special placeholder handling (reordered / plural s? / greedy %s%s) ---
    (r"^(.+) since <cy>([^<]+)</c>$", "<cy>$2</c>부터 $1"),
    (r"^Session (-?\d+) / (-?\d+)(.*)$", "세션 $1 / $2$3"),
    (r"^Session (-?\d+)(.*)$", "세션 $1$2"),
    (r"^Version (-?\d+)(.*)$", "버전 $1$2"),
    (
        r"^Delete <cy>(-?\d+)</c> selected (.+?) by <cg>([^<]+)</c>\?$",
        "선택한 <cy>$1</c>개의 $2(<cg>$3</c> 작성)을(를) 삭제하시겠습니까?",
    ),
    (
        r"^Dismiss the reports on <cy>(-?\d+)</c> selected items? by <cg>([^<]+)</c>\?$",
        "선택한 <cy>$1</c>개 항목(<cg>$2</c> 작성)의 신고를 기각하시겠습니까?",
    ),
    (
        r"^Delete <cy>(-?\d+)</c> selected backups? \((.+)\)\?$",
        "선택한 백업 <cy>$1</c>개 ($2)를 삭제하시겠습니까?",
    ),
    (
        r"^Delete all <cy>(-?\d+)</c> backups? \((.+)\)\?$",
        "모든 백업 <cy>$1</c>개 ($2)를 삭제하시겠습니까?",
    ),
    (r"^Viewed by (.+?) (.+) ago$", "$1님이 $2 전에 조회함"),
    (r"^From (-?\d+)%  \((-?\d+) runs\)$", "$1%부터  ($2회 시도)"),
    (r"^Best: (-?\d+)%$", "최고: $1%"),
    (r"^<cp>Normal</c>: (-?\d+)%$", "<cp>일반</c>: $1%"),
    (r"^<co>Practice</c>: (-?\d+)%$", "<co>연습</c>: $1%"),
    (r"^<cj>Leaderboard</c>: (-?\d+)%$", "<cj>리더보드</c>: $1%"),
    (r"^<cp>Best</c>: (-?\d+)%$", "<cp>최고 기록</c>: $1%"),
    (r"^Order: (-?\d+),(-?\d+)\n?$", "순서: $1,$2"),
    (r"^Backup failed\. Error code: (-?\d+)$", "백업에 실패했습니다. 오류 코드: $1"),
    (r"^<cp>In Editor</c>: (.+)$", "<cp>에디터 시간</c>: $1"),
    (r"^<cp>Editor \(C\)</c>: (.+)$", "<cp>에디터 (사본)</c>: $1"),
    (r"^<cg>Total Attempts</c>: (-?\d+)$", "<cg>총 시도</c>: $1"),
    (r"^<co>Practice Attempts</c>: (-?\d+)$", "<co>연습 시도</c>: $1"),
    (r"^<cb>Clicks</c> \(best att\.\): (-?\d+)$", "<cb>클릭</c> (최고 시도): $1"),
    (r"^<cr>Time</c> \(best att\.\): (-?\d+)s$", "<cr>시간</c> (최고 시도): $1초"),
    (r"^<cl>Total Jumps</c>: (-?\d+)$", "<cl>총 점프</c>: $1"),
    (r"^<cb>Best Time</c>: (.+)$", "<cb>최고 시간</c>: $1"),
    (r"^<co>Best Points</c>: (.+)$", "<co>최고 점수</c>: $1"),
]

# Format keys already covered by HAND_CRAFTED_PATTERNS (so we don't duplicate them via auto-conversion)
HAND_COVERED_FMT_KEYS = {
    "%s since <cy>%s</c>",
    "Session %i / %i%s%s",
    "Session %i%s%s",
    "Version %i%s%s",
    "Delete <cy>%i</c> selected %s%s by <cg>%s</c>?",
    "Dismiss the reports on <cy>%i</c> selected item%s by <cg>%s</c>?",
    "Delete <cy>%i</c> selected backup%s (%s)?",
    "Delete all <cy>%i</c> backup%s (%s)?",
    "Viewed by %s %s ago",
    "From %i%%  (%i runs)",
    "Best: %i%%",
    "Gridsize: %d",  # subsumed by Gridsize: %.1f -> ^Gridsize: (-?[0-9.]+)$
    "<cp>Normal</c>: %i%%",
    "<co>Practice</c>: %i%%",
    "<cj>Leaderboard</c>: %i%%",
    "<cp>Best</c>: %i%%",
    # Split half-fragments of multiline format strings now handled in HAND_CRAFTED_PATTERNS
    "Do you want to <cg>buy</c> this <co>%s</c>",
    "Do you want to <cg>unlock</c><co>%s</c>",
    "for <cy>%s</c> %s?",
    "for you<d020></c> <cl>%s</c>.",
    "You need <cl>%i</c> more <cy>keys</c> to",
    "unlock this %s",
    "Collect <cy>%i</c> more <cg>key%s</c>,<d020>",
    "%s can still message you unless you block or unfriend them.</c>",
    "%s will need to send you a new message request to contact you again.</c>",
    "<cy>%i</c> <cl>Diamonds</c> I will let you in.",
}


def find_full_cstrings(exe_bytes: bytes, needle: str) -> list[str]:
    """Find exact null-terminated printable ASCII C-strings containing `needle` on line boundaries."""
    nb = needle.encode("utf-8")
    results: set[str] = set()
    start = 0
    while True:
        pos = exe_bytes.find(nb, start)
        if pos == -1:
            break
        start = pos + 1
        before = exe_bytes[pos - 1] if pos > 0 else 0
        after = exe_bytes[pos + len(nb)] if pos + len(nb) < len(exe_bytes) else 0
        if before in (0, 10, 13) and after in (0, 10, 13):
            lo = exe_bytes.rfind(b"\x00", 0, pos) + 1
            hi = exe_bytes.find(b"\x00", pos + len(nb))
            if hi == -1:
                hi = len(exe_bytes)
            chunk = exe_bytes[lo:hi]
            if all(b in (9, 10, 13) or (32 <= b <= 126) for b in chunk):
                results.add(chunk.decode("utf-8"))
    return sorted(results)


def escape_ecmascript(text: str) -> str:
    """Escape regex metacharacters for C++ std::regex ECMAScript."""
    out = []
    for ch in text:
        if ch in r"\.^$*+?()[]{}|":
            out.append("\\" + ch)
        else:
            out.append(ch)
    return "".join(out)


def printf_to_pattern(en: str, kr: str) -> tuple[str, str]:
    """Convert a single-line printf-style (EN, KR) pair into (ECMAScript regex, $1..$N replace)."""
    # Detect plural `%s` attached directly to a word (e.g. `backup%s`, `item%s`, `user%s`, `save%s`, `DM%s`, `request%s`, `group chat%s`, `comment%s`, `key%s`)
    re_tok = re.compile(
        r"%%|%(?:\d+\$)?[+\-#0]*(?:\d+)?(?:\.\d+)?(?:ll|l|z)?[diufscxXeEgG]"
    )

    regex_parts: list[str] = ["^"]
    group_count = 0
    last = 0
    for m in re_tok.finditer(en):
        literal = en[last : m.start()]
        regex_parts.append(escape_ecmascript(literal))
        tok = m.group(0)
        if tok == "%%":
            regex_parts.append("%")
        elif tok == "%s" and m.start() > 0 and en[m.start() - 1].isalpha():
            # Plural suffix like `backup%s`, `user%s`, `DM%s`, `save%s` -> non-capturing `s?`
            regex_parts.append("s?")
        else:
            group_count += 1
            after_char = en[m.end() : m.end() + 4]
            if tok.endswith(("i", "d")):
                regex_parts.append(r"(-?\d+)")
            elif tok.endswith("u"):
                regex_parts.append(r"(\d+)")
            elif tok.endswith(("f", "e", "g", "F", "E", "G")):
                regex_parts.append(r"(-?[0-9.]+)")
            elif after_char.startswith("</c>"):
                regex_parts.append(r"([^<]+)")
            elif m.end() < len(en) and en[m.end()] in ("'", '"'):
                q = en[m.end()]
                regex_parts.append(f"([^{q}]+)")
            elif m.end() < len(en) and en[m.end()] == ")":
                regex_parts.append(r"([^)]+)")
            elif m.end() < len(en) and en[m.end()] == " ":
                # Non-greedy if followed by more words
                regex_parts.append(r"(.+?)")
            else:
                regex_parts.append(r"(.+)")
        last = m.end()

    regex_parts.append(escape_ecmascript(en[last:]))
    regex_parts.append("$")
    regex_str = "".join(regex_parts)

    # Convert KR format specifiers to $1, $2, ... (and %% -> %)
    # First escape any literal '$' in KR as '$$'
    kr_escaped = kr.replace("$", "$$")
    kr_parts: list[str] = []
    kr_idx = 0
    last = 0
    for m in re_tok.finditer(kr_escaped):
        kr_parts.append(kr_escaped[last : m.start()])
        tok = m.group(0)
        if tok == "%%":
            kr_parts.append("%")
        else:
            kr_idx += 1
            # If next char is ASCII digit, use ${N} so std::regex/TranslationManager doesn't read 2 digits
            next_ch = kr_escaped[m.end() : m.end() + 1]
            if next_ch.isdigit():
                kr_parts.append(f"${{{kr_idx}}}")
            else:
                kr_parts.append(f"${kr_idx}")
        last = m.end()
    kr_parts.append(kr_escaped[last:])
    replace_str = "".join(kr_parts)

    assert kr_idx == group_count, (
        f"Capture count mismatch for {en!r} -> {kr!r}: "
        f"regex groups={group_count}, replace refs={kr_idx}"
    )
    return regex_str, replace_str


def main() -> None:
    import sys

    src_path = Path(sys.argv[1]) if len(sys.argv) > 1 else TBD_KR_PATH
    raw_tbd = json.loads(src_path.read_text(encoding="utf-8"))
    if "exact" in raw_tbd and isinstance(raw_tbd["exact"], dict):
        raise SystemExit(f"{src_path} is already restructured with 'exact'/'patterns'.")

    ko_data = json.loads(KO_KR_PATH.read_text(encoding="utf-8"))
    ko_exact: dict[str, str] = ko_data.get("exact", {})
    exe_bytes = EXE_PATH.read_bytes()

    # Step 1: Map every TBD_KR key against GeometryDash.exe null-terminated C-strings
    multiline_groups: dict[str, set[str]] = {}
    standalone_keys: set[str] = set()

    for k in raw_tbd:
        if "\n" in k:
            standalone_keys.add(k)
            continue
        fulls = find_full_cstrings(exe_bytes, k)
        if not fulls or k in fulls:
            standalone_keys.add(k)
        for fs in fulls:
            if fs != k and "\n" in fs:
                multiline_groups.setdefault(fs, set()).add(k)

    # Fragment-only keys: exist ONLY as split lines inside multiline C-strings (never standalone in exe)
    all_ml_frags = set().union(*multiline_groups.values()) if multiline_groups else set()
    fragment_only_keys = all_ml_frags - standalone_keys

    # Classify multiline groups
    reconstructed_exact: dict[str, str] = {}
    reconstructed_from_ko_skipped = 0
    reconstructed_exact_count = 0

    for fs in sorted(multiline_groups):
        # If already translated in ko_KR.json exact (and actually translated, not k == v), skip
        if fs in ko_exact and ko_exact[fs] != fs:
            reconstructed_from_ko_skipped += 1
            continue
        # Skip if already present verbatim in raw_tbd (e.g. from ko_KR.json bottom tail)
        if fs in raw_tbd:
            continue
        # Skip leading-\n concatenation shards
        if fs in SKIP_LEADING_NL_EXACT:
            continue
        # Format-specifier multiline strings are handled in HAND_CRAFTED_PATTERNS
        if RE_REAL_FMT.search(fs):
            continue
        # Use hand-polished translation if provided, otherwise join line translations cleanly
        if fs in HAND_POLISHED_MULTILINE_EXACT:
            reconstructed_exact[fs] = HAND_POLISHED_MULTILINE_EXACT[fs]
            reconstructed_exact_count += 1
        else:
            out_lines: list[str] = []
            for ln in fs.split("\n"):
                if ln == "" or ln == " ":
                    out_lines.append(ln)
                elif ln in raw_tbd:
                    out_lines.append(raw_tbd[ln])
                elif ln in ko_exact:
                    out_lines.append(ko_exact[ln])
                else:
                    out_lines.append(ln)
            reconstructed_exact[fs] = "\n".join(out_lines)
            reconstructed_exact_count += 1

    # Step 2: Build clean `exact` and `patterns`
    new_exact: dict[str, str] = {}
    patterns_seen: set[str] = set()
    new_patterns: list[dict[str, str]] = []

    def add_pattern(regex_str: str, replace_str: str) -> None:
        if regex_str not in patterns_seen:
            patterns_seen.add(regex_str)
            new_patterns.append({"regex": regex_str, "replace": replace_str})

    deleted_code_count = 0
    dropped_fragment_count = 0
    moved_fmt_count = 0

    for k, v in raw_tbd.items():
        # Delete code / internal / non-UI strings
        if k in CODE_AND_INTERNAL_DELETE:
            deleted_code_count += 1
            continue

        # Drop single-line fragments that only existed because `strings` split `\n`
        if k in fragment_only_keys:
            dropped_fragment_count += 1
            continue

        # Move format-specifier entries to patterns
        if RE_REAL_FMT.search(k):
            moved_fmt_count += 1
            if k in HAND_COVERED_FMT_KEYS:
                continue
            regex_str, replace_str = printf_to_pattern(k, v)
            add_pattern(regex_str, replace_str)
            continue

        # Keep clean standalone exact entries
        new_exact[k] = v

    # Add reconstructed new multiline exact strings
    for fs, tr in reconstructed_exact.items():
        if fs not in new_exact:
            new_exact[fs] = tr

    # Add all hand-crafted multiline / concatenated / special patterns
    for regex_str, replace_str in HAND_CRAFTED_PATTERNS:
        add_pattern(regex_str, replace_str)

    # Sort patterns so longer / more specific / multiline patterns always precede shorter general ones
    def pattern_priority(p: dict[str, str]) -> tuple[int, int, int]:
        r = p["regex"]
        has_nl = 1 if r"\n" in r or "\n" in r else 0
        # Penalize broad catch-all wildcards like `(.+)` or `(.*)`
        broad_wildcards = r.count("(.*)") * 3 + r.count("(.+)") * 2 + r.count("(.+?)")
        literal_len = len(re.sub(r"\([^)]+\)", "", r))
        return (-has_nl, broad_wildcards, -literal_len)

    new_patterns.sort(key=pattern_priority)

    # Step 3: Validate EVERY pattern before writing!
    for idx, p in enumerate(new_patterns):
        rx_str = p["regex"]
        rep_str = p["replace"]
        compiled = re.compile(rx_str)
        # Verify all $N / ${N} references are valid group indices
        for m in re.finditer(r"\$\$|\$\{(\d+)\}|\$(\d+)", rep_str):
            if m.group(0) == "$$":
                continue
            gnum = int(m.group(1) or m.group(2))
            assert 1 <= gnum <= compiled.groups, (
                f"Invalid group ref ${gnum} (max {compiled.groups}) in pattern[{idx}]: {p}"
            )
        # Verify no leftover printf specifiers in regex or replace
        assert not RE_REAL_FMT.search(rx_str), f"Leftover printf in regex: {rx_str}"
        assert not RE_REAL_FMT.search(rep_str), f"Leftover printf in replace: {rep_str}"

    # Verify ZERO printf specifiers remain in exact!
    leftover_fmt_in_exact = [k for k in new_exact if RE_REAL_FMT.search(k)]
    assert not leftover_fmt_in_exact, f"Leftover printf keys in exact: {leftover_fmt_in_exact[:10]}"

    result = {
        "exact": new_exact,
        "patterns": new_patterns,
    }

    with TBD_KR_PATH.open("w", encoding="utf-8", newline="\n") as f:
        json.dump(result, f, ensure_ascii=False, indent=4)
        f.write("\n")

    print("=== TBD_KR.json transformation complete ===")
    print(f"Original flat entries:                {len(raw_tbd):,}")
    print(f"Deleted code/internal/shard entries:  {deleted_code_count:,}")
    print(f"Dropped split single-line fragments:  {dropped_fragment_count:,}")
    print(f"  (of which already in ko_KR exact):  {reconstructed_from_ko_skipped:,} multiline groups")
    print(f"Reconstructed new multiline exact:    {reconstructed_exact_count:,}")
    print(f"Moved format entries -> patterns:     {moved_fmt_count:,}")
    print(f"Final exact entries:                  {len(new_exact):,}")
    print(f"Final patterns entries:               {len(new_patterns):,}")


if __name__ == "__main__":
    main()
