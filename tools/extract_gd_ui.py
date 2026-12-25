#!/usr/bin/env python3
"""
Extract clean Geometry Dash in-game dialogue and UI strings from gd_strings.txt,
save to gd_ui_clean.txt, and compare against ko_KR.json's exact keys to output
missing_strings.txt.
"""

from __future__ import annotations

import json
import re
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent.parent
LANG_DIR = BASE_DIR / "resources" / "lang"
INPUT_FILE = LANG_DIR / "gd_strings.txt"
KO_JSON_FILE = LANG_DIR / "ko_KR.json"
OUTPUT_CLEAN_FILE = LANG_DIR / "gd_ui_clean.txt"
OUTPUT_MISSING_FILE = LANG_DIR / "missing_strings.txt"

# --- Compiled regexes ---

# GD in-game rich-text tags: <cg>, </c>, <d010>, <d02>, <s260>, </s>, <i050>, </i>
RE_GD_TAG = re.compile(r"<(?:c[a-z]|/c|[dsi]\d{2,4}|/[si])>")

# Repeated special characters (excluding ! and . which appear in dialogue like "PLEASE NO MORE!!!!!" or "...")
RE_REPEAT_SPECIAL = re.compile(r"([\{\}\[\]=_\-\*/#~`^|\\@\$%&+;:<>\'\"])\1{3,}")

# Gamepad SDL mapping lines
RE_GAMEPAD = re.compile(
    r"platform:(?:Windows|Linux|Mac OS X|Android|iOS)|^[0-9a-f]{32},", re.I
)

# GLSL shader lines & C-like shader code
RE_GLSL = re.compile(
    r"(?:"
    r"#(?:ifdef|ifndef|endif|define|version|pragma|extension)\b|"
    r"\b(?:gl_Position|gl_FragColor|gl_FragCoord|gl_PointCoord|"
    r"precision\s+(?:lowp|mediump|highp)|"
    r"(?:uniform|varying|attribute)\s+(?:float|int|bool|vec[234]|mat[234]|sampler2D|highp|mediump|lowp)|"
    r"void\s+main\s*\(|"
    r"texture2D\s*\(|"
    r"(?:vec|ivec|bvec|mat)[234]\s*\(|"
    r"PRECISION\s+vec|"
    r"targetVec|normalized[XY]|pinchedVec|_textureScale|_screenAspect|_shockWave|_shockLine|_cGTime|_cGStrength|_colmod|_rowmod)"
    r"|^//\s*(?:---|===|SHOCK|APPLY|Random|Adjust|radial|bulge|glitch|chromatic|sepia|gray|pixel|invert|hue|split|lens|pinch)"
    r"|^\s*(?:const\s+)?(?:float|int|vec[234]|mat[234]|bool)\s+[A-Za-z_]\w*\s*[=;]"
    r"|^\s*if\s*\(\s*_[A-Za-z0-9_]+"
    r"|^\s*return\s+(?:step|clamp|mix|vec[234]|fract|sin|cos|dot|length)\s*\("
    r")"
)

# Filenames & extensions
RE_FILENAME = re.compile(
    r"(?:^|[\s/\\])[\w.\-+@%]+\.(?:"
    r"png|jpg|jpeg|webp|bmp|gif|tga|pvr|ccz|dds|ico|svg|"
    r"plist|fnt|ttf|otf|woff2?|"
    r"ogg|mp3|wav|flac|m4a|bank|fsb|"
    r"json|xml|yaml|yml|toml|ini|cfg|conf|csv|tsv|dat|sav|bin|pak|zip|gz|tar|7z|"
    r"vsh|fsh|glsl|frag|vert|hlsl|fx|"
    r"dll|exe|pdb|lib|obj|o|a|so|dylib|sys|drv|"
    r"cpp|cxx|cc|hpp|hxx|hh|c|h|inl|cs|java|py|js|ts|php|html?|css|bat|cmd|ps1|sh|md|txt|log"
    r")(?:\b|$)",
    re.I,
)

# Standalone URLs, file paths (do NOT match prose sentences mentioning e.g. Newgrounds.com)
RE_URL_PATH = re.compile(
    r"(?:"
    r"^(?:https?://|ftp://|www\.|[A-Za-z]:\\|\\\\|\.\./|/[A-Za-z0-9_.\-]+/)"
    r"|^(?:[A-Za-z0-9\-]+\.)+(?:com|net|org|io|tv|gg|php)(?:/\S*)?$"
    r"|\.php(?:\?|$)"
    r")",
    re.I,
)

# MSVC mangled C++ symbols & RTTI
RE_MSVC_SYMBOL = re.compile(r"^\?.*@@|^\.\?A[VUW]|@@[A-Z0-9_@]*$|^\?\?[0-9_]")

# x86-64 assembly / machine code fragments, vtable pointers, IEEE-754 float constants
RE_X64_ASM = re.compile(
    r"(?:"
    r"[\$\\\|]|"  # x64 stack/reg offsets like D$(H, T$0H, |$8H, \$0H
    r"A_A[\^\]\\]|"  # x64 epilogues like A_A^A]A\_^]
    r"^(?:[@`ppxsHKX]\s?)?(?:U?S?V?W?A?T?A?U?A?V?A?W?)(?:H|I)$|"  # x64 prologues like VWAVH, UWAVH, SWATAWH, X AVH, K USI
    r"^(?:[A-Z]\s+)?[USVWAT]{3,}[HI]?$|"  # register push/pop combos: USAVI, ATAUH, SVAVH, UVAUH, etc.
    r"^[A-Za-z0-9\x20-\x2f\x3a-\x40\x5b-\x60\x7b-\x7e]{2,5}@$|"  # vtable pointers like dNg@, ^Qg@, ZOg@
    r"^d?\??f{2,}[^A-Za-z\s]?\??$|"  # IEEE-754 float constants like fff?, d?fff?, ff&?
    r"^\??[UV]{4,}[ADHI\?]?$|"  # float/bitmask constants like UUUUUU, ?UUUUUU, VUUUD, VUUUA, VUUUUUUUI
    r"^(?:[0-9A-Za-z][^A-Za-z0-9\s]){2,}"  # interleaved punctuation/chars like H8I;, u?E3, E#XI#XM#
    r")"
)

# C++ / GLFW / OpenGL / Windows / CRT / POSIX / Cocos2d internal errors & prefixes
RE_INTERNAL_ERROR_CI = re.compile(
    r"(?:"
    r"\b(?:GLFW|WGL|GLX|EGL|Vulkan|DirectInput|XInput|OpenGL|GLEW|Win32:|WinMM|DWM|HRESULT|HWND|HDC|HGLRC|WNDCLASS)\b|"
    r"\b(?:cocos2d|CCSprite|CCNode|CCLayer|CCMenu|CCScene|CCDirector|CCDictionary|CCArray|CCObject|CCLabel|CCAction|CCTexture|CCEGLView)\b|"
    r"\b(?:FMOD_|FMOD::|curl_|CURLOPT|OpenSSL|SSL_|TLSv|zlib|inflate|deflate|libpng|IEND|IHDR|IDAT)\b|"
    r"\b(?:std::|__cdecl|__stdcall|__fastcall|__thiscall|__vectorcall|__ptr64|__int64|wchar_t|nullptr)\b|"
    r"^(?:Unknown exception|bad allocation|bad array new length|bad cast|bad typeid|bad function call|bad weak ptr|"
    r"bad optional access|bad variant access|string too long|vector too long|deque too long|list too long|"
    r"map/set too long|unordered_map/set too long|invalid string position|"
    r"invalid (?:stoi|stoul|stoll|stoull|stof|stod|stold) argument|"
    r"(?:stoi|stoul|stoll|stoull|stof|stod|stold) argument out of range|"
    r"invalid vector subscript|invalid hash bucket count|invalid comparator|invalid null pointer|"
    r"iostream stream error|regex_error|future_error|system_error)$|"
    r"^(?:The GLFW library|There is no current context|Invalid argument for enum parameter|"
    r"Invalid value for parameter|Out of memory|The requested API|The requested format is unavailable|"
    r"A platform-specific error occurred|The specified window has no context|ERROR: UNKNOWN GLFW ERROR|"
    r"No window context|Context already|"
    r"Failed to (?:create|initialize|load|open|find|register|get|set|allocate|query|make|bind|compile|link)|"
    r"Unable to (?:create|initialize|load|open|find|register|get|set|allocate|query|make)|"
    r"Invalid (?:enum|operation|framebuffer|context|monitor|joystick|gamepad|key|scancode|cursor|window|parameter|argument|seek)|"
    r"Win32: |WGL: |EGL: |Vulkan: |GLX: )|"
    # Standard C / POSIX errno messages
    r"^(?:address family not supported|address in use|address not available|already connected|"
    r"argument list too long|argument out of domain|bad address|bad file descriptor|bad message|"
    r"broken pipe|connection aborted|connection already in progress|connection refused|connection reset|"
    r"cross device link|destination address required|device or resource busy|directory not empty|"
    r"executable format error|file exists|file too large|filename too long|function not supported|"
    r"host unreachable|identifier removed|illegal byte sequence|inappropriate io control operation|"
    r"interrupted|invalid argument|invalid seek|io error|is a directory|message size|network down|"
    r"network reset|network unreachable|no buffer space|no child process|no link|no lock available|"
    r"no message available|no protocol option|no space on device|no stream resources|"
    r"no such device or address|no such device|no such file or directory|no such process|"
    r"not a directory|not a socket|not a stream|not connected|not enough memory|not supported|"
    r"operation canceled|operation in progress|operation not permitted|operation not supported|"
    r"operation would block|owner dead|permission denied|protocol error|protocol not supported|"
    r"read only file system|resource deadlock would occur|resource unavailable try again|"
    r"result out of range|state not recoverable|stream timeout|text file busy|timed out|"
    r"too many files open in system|too many files open|too many links|too many symbolic link levels|"
    r"value too large|wrong protocol type|no error|unknown error)$"
    r")",
    re.I,
)

# Case-sensitive exact internal strings (so uppercase UI like "GENERIC", "No message" are preserved!)
EXACT_INTERNAL_EXCLUDE = {
    "generic",
    "iostream",
    "future",
    "system",
    "success",
    "no message",
    "GlobalAnimations",
    "LoginAccount",
    "BackupAccount",
    "SyncAccount",
    "zValue",
    "Genu",
    "ineI",
    "ntel",
}

# Internal identifiers: geometry.ach.*, snake_case keys, kGJ* constants, printf-only formats, etc.
RE_INTERNAL_KEY = re.compile(
    r"(?:"
    r"^geometry\.ach\.|"
    r"^[a-z]+(?:\.[a-z0-9_]+){2,}$|"  # dotted.internal.key
    r"^k(?:GJ|CC|GL|FMOD|Steam)[A-Z]\w*$|"  # kGJGame...
    r"^(?:GJ|CC|GL|FMOD|SFX|BG|FG|UI|BTN|BTN2|ID|KEY|VAR|OBJ|ANIM|SHADER|EFFECT)_[A-Za-z0-9_%]+$|"
    r"^[a-z][a-z0-9]*(?:_[a-z0-9%]+)+$|"  # snake_case like completed_filter, ws_%d_cy, a_position
    r"^_[a-zA-Z0-9_]+$|"  # leading underscore shader/member vars
    r"^m_[a-zA-Z0-9_]+$|"  # m_pMember
    r"^[a-z]{2,}[A-Z][A-Za-z0-9]*$|"  # camelCase single identifier like initWithFile, levelID, backButton
    r"^(?:%[+\-#0\s]?\d*(?:\.\d+)?[diuoxXfFeEgGaAcspn%]|[\s,;:/\-|_\[\]\(\)\{\}])*$"  # pure printf/symbols
    r")"
)

# Win32 / C / Steamworks API symbols & base64 alphabets
RE_API_SYMBOL = re.compile(
    r"^(?:"
    r"Steam[A-Z][A-Za-z]+\d{3}$|"  # SteamUtils011, SteamUser023, SteamParties002
    r"STEAM[A-Z0-9_]+$|"  # STEAMVIDEO_INTERFACE_V007
    r"ABCDEFGHIJKLMNOPQRSTUVWXYZ|"  # base64/alphanumeric tables
    r"abcdefghijklmnopqrstuvwxyz|"
    r"[A-Za-z]?0123456789(?:ABCDEF|abcdef)|"  # hex lookup tables like C0123456789ABCDEF
    r"(?:Get|Set|Create|Delete|Destroy|Close|Open|Read|Write|Query|Alloc|Free|Heap|Virtual|"
    r"Initialize|Uninitialize|Register|Unregister|Enum|Find|Load|Unload|Enter|Leave|Wait|Release|"
    r"Acquire|Sleep|Switch|Tls|Fls|LCMap|MultiByte|WideChar|IsDebugger|UnhandledException|RaiseException|"
    r"Rtl|Nt|Zw|Co|Ole|SH|Reg|Crypt|Cert|WinHttp|Internet|Http|WSA|WS|SteamAPI|"
    r"gl|wgl|egl|glfw|vk|al|alc|FMOD_|curl_|png_|jpeg_|unz|zip|gz|inflate|deflate)[A-Z][a-zA-Z0-9_]*$"
    r")"
)

# Compound C++ class/layer names (must have a prefix before the suffix, so bare "Object", "Font", "Texture", "Helper" are kept!)
RE_CPP_CLASS_NAME = re.compile(
    r"^[A-Z][A-Za-z0-9]{2,}(?:"
    r"Layer|Object|Manager|Delegate|Node|Sprite|Popup|Alert|Cell|Widget|Controller|"
    r"Protocol|Interface|Handler|Callback|Listener|Factory|Builder|Parser|Reader|Writer|"
    r"Buffer|Stream|Socket|Thread|Mutex|Pool|Cache|Matrix|Vector|Program|Atlas|Batch|"
    r"Engine|Service|Client|Server|Provider|Store|Params|Context"
    r")$"
)

# Allowed uppercase/mixed UI keys with underscore (explicitly seen in GD editor)
ALLOWED_UNDERSCORE_UI = {
    "Start_R", "Start_G", "Start_B", "Start_A",
    "End_R", "End_G", "End_B", "End_A",
}

# Known lowercase single-word GD UI / vault / dialogue strings
ALLOWED_LOWERCASE_SINGLE = {
    "level", "levels", "coin", "gauntlet", "x360:", "<1min",
    "custom...", "nevermind...", "ehehehehehe...",
    # Vault / Chamber / Wraith codes & clues present in GD
    "ahead", "ariver", "avolcano", "blockbite", "darkness", "finalboss",
    "gandalfpotter", "givemehelper", "hunger", "lenny", "neverending",
    "pogchamp", "river", "robotop", "silence", "sparky", "spooky",
    "thechickenisonfire", "thechickenisready", "volcano",
}

# Known vowel-less acronyms / slang / abbreviations used in GD UI & dialogue
KNOWN_ACRONYMS = {
    "UFO", "SFX", "FPS", "RGB", "HSV", "BG", "MG", "FG", "ID", "GD", "FX",
    "2D", "3D", "HD", "SD", "UI", "VS", "XP", "HP", "BPM", "HEX", "MSG", "TXT",
    "OK", "TV", "PC", "LDM", "CBS", "NCS", "MVP", "FNF", "RTX", "CCW", "CW",
    "NG", "GG", "DR", "PLS", "SHH", "ZZZ", "NT", "DM", "DMS", "VIP", "BTW",
    "OMG", "WTF", "LOL", "TBH", "IMO", "AFK", "BRB", "RNG", "BGM", "GID", "CID",
    "UID", "P1", "P2", "G1", "G2", "L1", "L2", "T1", "T2", "T3", "T4",
    "B1", "B2", "B3", "B4", "B5", "HZ", "DB", "MS", "PX", "PT", "MB", "GB", "KB",
    "GFX", "VFX", "BTN", "CH", "XY", "II", "III", "IV", "VI", "VII", "VIII", "IX",
    "MG2", "X1", "X2", "X3", "X4",
}

# Short (2-3 char) real UI tokens
ALLOWED_SHORT_UI = {
    "OK", "Ok", "Yes", "YES", "No", "NO", "All", "Any", "New", "Add", "End",
    "Off", "OFF", "On", "ON", "Top", "Max", "Min", "FPS", "SFX", "HSV", "RGB",
    "HEX", "UFO", "Map", "Set", "Use", "Day", "Age", "Buy", "Low", "Mid", "Out",
    "Run", "Fix", "Tag", "Key", "Pos", "Rot", "Dir", "Col", "BG", "MG", "FG",
    "G1", "G2", "P1", "P2", "L1", "L2", "T1", "T2", "T3", "T4", "B1", "B2",
    "B3", "B4", "B5", "NA", "N/A", "x1", "x2", "x3", "x4", "CW", "CCW", "LDM",
    "NCS", "CBS", "MVP", "GG!", "FNF", "RTX",
}

# Common valid 1-2 letter English/UI words (for distinguishing real short phrases from binary table rows)
COMMON_SHORT_WORDS = {
    "a", "i", "x", "y", "z", "t", "b", "m",
    "am", "an", "as", "at", "be", "by", "do", "go", "he", "hi", "if", "in",
    "is", "it", "me", "my", "no", "of", "oh", "ok", "on", "or", "so", "to",
    "up", "us", "vs", "we", "gg", "ng", "cw", "id", "bg", "mg", "fg", "p1",
    "p2", "ui", "pc", "tv", "hd", "sd", "2d", "3d", "fx", "gd", "xp", "hp",
    "dm", "ch", "xy", "ii", "iv", "vi", "ix", "na",
}


def word_looks_valid(w: str) -> bool:
    """Check whether an alphabetic word looks like a real English word or known acronym."""
    if len(w) == 1:
        return True
    if re.search(r"[AEIOUYaeiouy]", w):
        return True
    up = w.upper()
    if up in KNOWN_ACRONYMS:
        return True
    if re.fullmatch(r"Z+", up) or re.fullmatch(r"HM+", up):  # zzzZZZ, Hmmmmmm
        return True
    return False


def is_clean_text_section_string(s: str) -> bool:
    """Strict filter for short SSO inline string literals embedded in the .text code section."""
    stripped = s.strip()
    if len(stripped) < 4 or len(stripped) > 24:
        return False

    # Reject leading/trailing whitespace artifacts in .text (e.g. ' AAAAAAAAA!')
    if s != stripped:
        return False

    # No real .text SSO UI string contains digits
    if re.search(r"\d", stripped):
        return False

    # Reject repeated 4+ identical uppercase letters (jump-table / NOP padding like AAAAAAA, UUUUUUU, FFFFFF)
    if re.search(r"([A-Z])\1{3,}", stripped):
        return False

    # Reject glued x64 register suffixes (e.g. 'Block IDH', 'Banned: H', 'Re: H', 'Ignore YH', 'ROOMD', 'CAVED', 'CITYD')
    if re.search(r"(?:[A-Z:\s])[HL]$", stripped):
        return False
    if stripped.isupper() and stripped.endswith("D") and len(stripped) <= 6:
        return False

    # Reject 4-letter opcode fragments ending in 3 consonants (e.g. 'Ewdd')
    if len(stripped) == 4 and re.search(r"[^AEIOUYaeiouy]{3}$", stripped):
        return False

    # Must consist strictly of letters, spaces, and basic punctuation (no digits, no quotes/symbols)
    if not re.fullmatch(r"[A-Z][A-Za-z \-:!\?]+", stripped):
        return False

    # Reject colon/punct followed by anything other than end-of-string
    if re.search(r"[:!\?].+", stripped):
        return False

    words = re.findall(r"[A-Za-z]+", stripped)
    if not words:
        return False

    for idx_w, w in enumerate(words):
        # Single-letter words only allowed as final coordinate axis like 'PosVar X'
        if len(w) == 1:
            if not (idx_w == len(words) - 1 and w in {"X", "Y", "Z"}):
                return False
            continue
        if not word_looks_valid(w):
            return False
        # Each word in .text must be TitleCase, lowercase (non-first word), ALLCAPS (>=4 chars or known acronym),
        # or clean 2-part PascalCase (like AccelRad, AccelTan, PosVar, StartRad)
        if not (
            re.fullmatch(r"[A-Z][a-z]+", w)
            or (idx_w > 0 and w.islower() and len(w) >= 2)
            or (w.isupper() and (len(w) >= 4 or w in KNOWN_ACRONYMS))
            or re.fullmatch(r"[A-Z][a-z]{2,}[A-Z][a-z]{2,}", w)
        ):
            return False

    # Reject 4-letter all-caps random register/opcode combos unless clearly an English word
    if len(words) == 1 and len(stripped) <= 4 and stripped.isupper():
        return False

    return True


def is_clean_gd_string(s: str, line_idx: int, rdata_start: int) -> bool:
    """Return True if `s` looks like a genuine Geometry Dash UI or dialogue string."""
    if not s:
        return False

    # Reject non-printable / non-ASCII bytes
    if any(ord(c) < 32 or ord(c) > 126 for c in s):
        return False

    stripped = s.strip()
    if len(stripped) < 2:
        return False

    # Reject heavily padded shader/indent lines
    if s.startswith("    ") or s.endswith("    "):
        return False

    # Exact case-sensitive internal excludes
    if stripped in EXACT_INTERNAL_EXCLUDE:
        return False

    # Repeated special characters (e.g. }}}}, ====)
    if RE_REPEAT_SPECIAL.search(stripped):
        return False

    # Gamepad mappings
    if RE_GAMEPAD.search(stripped):
        return False

    # GLSL shaders
    if RE_GLSL.search(s):
        return False

    # Filenames & standalone URLs/paths
    if RE_FILENAME.search(stripped):
        return False
    if RE_URL_PATH.search(stripped):
        return False

    # MSVC symbols & RTTI
    if RE_MSVC_SYMBOL.search(stripped):
        return False

    # Internal C++ / GLFW / OpenGL / CRT / POSIX errors
    if RE_INTERNAL_ERROR_CI.search(stripped):
        return False

    # --- Positive fast-path: GD rich-text tags (<cg>, <d010>, <i050>, <s260>, etc.) ---
    if RE_GD_TAG.search(stripped):
        text_no_tags = RE_GD_TAG.sub("", stripped).strip()
        if re.search(r"[A-Za-z]", text_no_tags) or "..." in text_no_tags:
            return True
        return False

    # x64 assembly / vtable pointers / float constants
    if RE_X64_ASM.search(s) or RE_X64_ASM.search(stripped):
        return False

    # Expressive sleeping/onomatopoeia strings like "zzzZZZZ", "zzzzzzZZZZZZZZZ", "zzzZZZ..."
    if re.fullmatch(r"z+Z+\.{0,3}", stripped):
        return True

    # Special allowlist for known UI labels with underscores or lowercase
    if stripped in ALLOWED_UNDERSCORE_UI or stripped in ALLOWED_LOWERCASE_SINGLE:
        return True

    # Parenthesized lowercase UI tags like "(high)", "(low)"
    if re.fullmatch(r"\([a-z]{2,15}\)", stripped):
        return True

    # Reject internal keys (snake_case, camelCase, geometry.ach.*, etc.)
    if RE_INTERNAL_KEY.search(stripped):
        return False

    # Reject Win32 / Steamworks / C API symbol names & alphabets
    if RE_API_SYMBOL.search(stripped):
        return False

    # Must contain at least one ASCII letter
    if not re.search(r"[A-Za-z]", stripped):
        return False

    # Reject strings starting with junk symbols (allow normal UI openers)
    if not re.match(r'^[A-Za-z0-9("\'\[\+\-\.\?!#\*<:]', stripped):
        return False

    # Strict path for .text section (short SSO inline literals only)
    if line_idx < rdata_start:
        return is_clean_text_section_string(s)

    # --- .rdata / .data section ---

    # Reject binary/data-table garbage like '5 X9 X= XA 8', 'E!XI!XM!XQ!8', '6mEi', '6IJi', '0H*I'
    if re.search(r"[A-Z][!=?\"\]#][A-Z]|[0-9][a-z][A-Z][a-z]|[0-9][A-Z]{2}[a-z]|[0-9][A-Z]\*[A-Z]", stripped):
        return False

    # Reject hard code/binary symbols anywhere in non-tagged strings
    if re.search(r"[\{\}~`^|\\@\$]", stripped):
        # Exception: @handle mentions in social media help text / Discord handle
        if "@" in stripped and not re.search(r"[\{\}~`^|\\\$]", stripped) and " " in stripped:
            pass
        else:
            return False

    # Reject angle brackets in non-tagged strings unless comparison like "Moons > Stars" or "<1min"
    if "<" in stripped or ">" in stripped:
        if not (re.search(r"\b[A-Za-z]+\s+[<>]\s+[A-Za-z]+\b", stripped) or re.search(r"<\d+", stripped)):
            return False

    # Reject C/code syntax patterns
    if re.search(r";\s*$|==|!=|<=|>=|\|\||&&|->|::|\(\s*\)|\{\s*\}|/\*|\*/", stripped):
        return False

    n = len(stripped)
    alpha = sum(c.isalpha() for c in stripped)
    spaces = stripped.count(" ")

    # Reject strings with too few letters overall
    if (alpha + spaces) / n < 0.45 and not re.search(r"[A-Za-z]{3,}", stripped):
        return False

    # --- Multi-word strings (contains space) ---
    if " " in stripped:
        words = re.findall(r"[A-Za-z]+", stripped)
        if not words:
            return False
        # Reject C++ declarations
        if re.match(
            r"^(?:class|struct|enum|union|public:|private:|protected:|virtual |static |const |unsigned |signed |void |int |float |double |char )",
            stripped,
        ):
            return False
        # Reject short binary-table fragments like ".z h", "6 yk", 'b IJ"', "5 X9 X= XA 8", "U XY X] Xa 8"
        tokens = stripped.split()
        # Every alphabetic word is <= 2 chars AND none is a common short word / math formula
        if all(len(w) <= 2 for w in words):
            # Allow formulas like "T = (A + B) x M" or real short phrases like "NO NO NO NO!!!"
            has_weird_token = any(
                re.search(r"(?:^[.\d][^A-Za-z]?$|[A-Za-z]\d|\d[A-Za-z]|[A-Za-z][\]=\"#])", t)
                for t in tokens
            )
            if has_weird_token:
                return False
            real_short = sum(1 for w in words if w.lower() in COMMON_SHORT_WORDS)
            if real_short / len(words) < 0.6:
                return False
            # Reject 2-token tiny strings starting with '.' or digit + non-word like '.z h', '6 yk'
            if len(tokens) == 2 and re.match(r"^[.\d]", tokens[0]) and not re.fullmatch(r"\d+", tokens[0]):
                return False
        # Reject if too few words look like valid English words/acronyms
        valid_words = sum(1 for w in words if word_looks_valid(w))
        if valid_words / len(words) < 0.55:
            return False
        if alpha < 2:
            return False
        return True

    # --- Single-token strings (no spaces) ---

    # Reject all-lowercase single words (eliminates 2,000+ profanity & weak-password blacklist entries
    # and internal lowercase property keys like 'order', 'width', 'height', 'animations')
    if stripped.islower():
        if stripped.endswith(("...", "!", "?")):
            return True
        return False

    letters_only = re.sub(r"[^A-Za-z]", "", stripped)
    if len(letters_only) < 2:
        return False

    # Short 2-3 char tokens
    if len(stripped) <= 3:
        return stripped in ALLOWED_SHORT_UI

    # Reject 4-char binary/internal camelCase & PascalCase garbage:
    # e.g. 'pUrt', 'fReq', 'iUrt', 'fLoi', 'nXpi', 'fZti', 'vHvi', 'fYnj', 'fIqk', 'fIgl', 'FlRi'
    if len(stripped) == 4 and (
        re.fullmatch(r"[a-z][A-Z][a-z]{2}", stripped)
        or re.fullmatch(r"[A-Z][a-z][A-Z][a-z]", stripped)
    ):
        return False

    # Reject digit-prefixed 4-char binary fragments like '6-Si', '6Kuk', '0H*I'
    if re.fullmatch(r"\d[\-\*]?[A-Z][a-z]{1,2}|\d[A-Za-z]\*[A-Za-z]", stripped):
        return False

    # Reject compound C++ class names (e.g. LevelEditorLayer, PlayerObject, GJAccountManager)
    if RE_CPP_CLASS_NAME.search(stripped):
        return False

    # Reject known SDK/framework prefixes (GJ*, CC*, GL*, etc.)
    if re.match(r"^(?:GJ|CC|GL|FMOD|SDL|GLFW|VK|CURL|PNG|JPG|XML|JSON|HTTP|SSL|TCP|UDP|WIN|NT|RTL)[A-Z]", stripped):
        return False

    # Reject binary/float garbage tokens:
    # - starts with digit + mixed-case letters without hyphen/slash (e.g. 6mEi, 6IJi, 6MEk, 6Kuk, 6iAl)
    if re.match(r"^\d+[a-z]+[A-Z]|^\d+[A-Z]{2,}[a-z]", stripped):
        return False
    # - digits sandwiched inside all-caps garbage (e.g. PA43SA)
    if re.fullmatch(r"[A-Z]{1,3}\d{2,}[A-Z]{1,3}", stripped):
        return False
    # - weird internal question mark or '#' inside single token
    if "?" in stripped and not stripped.endswith(("?", "?!", "!?")):
        return False
    if "#" in stripped and not stripped.startswith("#"):
        return False
    # - very long unspaced strings (base64 / alphabets)
    if len(stripped) > 28 and "-" not in stripped:
        return False

    # Must look like a valid word/acronym (contains vowel or known acronym or Hmmm/zzz)
    if not word_looks_valid(letters_only):
        # Allow short editor property codes like "RGBOff:", "SFXGroup:", "Tol+-:"
        if not re.search(r"(?:RGB|SFX|LDM|CBS|NCS|CW|CCW|ID|Off|Ref|Tol)", stripped):
            return False

    # Reject commas or internal periods (except trailing '.' / '...')
    if "," in stripped:
        return False
    if "." in stripped and not stripped.endswith(("...", ".")):
        return False

    # Accept clean single-token UI patterns:
    if (
        stripped.isupper()
        or re.fullmatch(r"[\(\[]?[A-Z][a-z]+(?:[\-'][A-Za-z]+)*(?:[:!?\.\)\]]|\.{3}|!\?|\?!|!+)?", stripped)
        or re.fullmatch(r"[A-Z][A-Za-z0-9]*(?:[:!?\+\-\/]+[A-Za-z0-9]*)*", stripped)
        or re.fullmatch(r"[a-z][A-Z][a-z]{3,}[:!?]?", stripped)  # e.g. yStep, xStep, xStep!, xVexis (len >= 5)
        or re.fullmatch(r"[0-9]+[A-Za-z\-]+[:!?]?", stripped)  # e.g. 2-Player
    ):
        # Final sanity: reject 3+ humps PascalCase unless it's a GD editor property label
        humps = re.findall(r"[A-Z][a-z]+", stripped)
        if len(humps) >= 3:
            if not re.search(
                r"(?:ID[12]?|RGB|Off|Ref|High|Low|Force|Group|Rad|Tan|Mode|Stick[XY]|Step|Warp|Snap|Steer|Shine|Fade|Scale|Speed|Time|Color|Anim)[:!?]?$",
                stripped,
            ):
                if not re.fullmatch(r"(Rub)+", stripped):
                    return False
        return True

    return False


def detect_rdata_start(lines: list[str]) -> int:
    """Dynamically locate the start of .rdata (right around the gamepad table / GLFW errors)."""
    for i, line in enumerate(lines):
        if "platform:Windows" in line or "The GLFW library is not initialized" in line:
            return i
    return 0


def detect_import_table_start(lines: list[str], rdata_start: int) -> int:
    """Dynamically locate the start of the MSVC import/RTTI section at the tail of .rdata."""
    import_start = len(lines)
    for i in range(len(lines) - 1, rdata_start, -1):
        if lines[i].startswith("?") and "@cocos2d@@" in lines[i]:
            import_start = i
    return import_start


def main() -> None:
    print(f"Reading: {INPUT_FILE}")
    with INPUT_FILE.open("r", encoding="utf-8", errors="replace") as f:
        raw_lines = [line.rstrip("\r\n") for line in f]

    rdata_start = detect_rdata_start(raw_lines)
    import_start = detect_import_table_start(raw_lines, rdata_start)
    print(f"Total raw lines: {len(raw_lines):,}, .rdata start: {rdata_start:,}, import/RTTI start: {import_start:,}")

    seen: set[str] = set()
    cleaned: list[str] = []

    for idx, line in enumerate(raw_lines):
        if idx >= import_start:
            break
        if line in seen:
            continue
        if is_clean_gd_string(line, idx, rdata_start):
            seen.add(line)
            cleaned.append(line)

    OUTPUT_CLEAN_FILE.write_text("\n".join(cleaned) + "\n", encoding="utf-8")
    print(f"Saved {len(cleaned):,} clean strings to {OUTPUT_CLEAN_FILE}")

    # Compare against ko_KR.json exact keys
    with KO_JSON_FILE.open("r", encoding="utf-8") as f:
        ko_data = json.load(f)
    exact_keys: set[str] = set(ko_data.get("exact", {}).keys())

    raw_set = set(raw_lines)
    exact_in_raw = exact_keys & raw_set
    captured_exact = exact_in_raw & seen
    missed_exact = sorted(exact_in_raw - seen)

    print(f"\n--- Recall check vs ko_KR.json exact keys ---")
    print(f"ko_KR.json exact keys total:         {len(exact_keys):,}")
    print(f"Present verbatim in gd_strings.txt:  {len(exact_in_raw):,}")
    print(f"Captured in gd_ui_clean.txt:         {len(captured_exact):,} ({len(captured_exact)/max(1,len(exact_in_raw))*100:.2f}%)")
    print(f"Missed from gd_ui_clean.txt:         {len(missed_exact):,}")
    if missed_exact:
        print(f"Missed exact keys: {missed_exact}")

    # Missing strings = cleaned strings NOT in ko_KR.json exact keys
    missing = [s for s in cleaned if s not in exact_keys]
    OUTPUT_MISSING_FILE.write_text("\n".join(missing) + "\n", encoding="utf-8")
    print(f"\nSaved {len(missing):,} missing strings to {OUTPUT_MISSING_FILE}")

    def show_samples(name: str, items: list[str], count: int = 25) -> None:
        print(f"\n=== {name} (total={len(items):,}) ===")
        print(f"-- FRONT (0..{count}) --")
        for s in items[:count]:
            print(f"  {s}")
        mid = len(items) // 2
        print(f"-- MIDDLE ({mid}..{mid+count}) --")
        for s in items[mid:mid+count]:
            print(f"  {s}")
        print(f"-- END ({max(0, len(items)-count)}..{len(items)}) --")
        for s in items[-count:]:
            print(f"  {s}")

    show_samples("gd_ui_clean.txt", cleaned, 25)
    show_samples("missing_strings.txt", missing, 25)


if __name__ == "__main__":
    main()
