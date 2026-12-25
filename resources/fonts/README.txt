Place your localized BMFont files (.fnt and single-page .png) in this directory.

Supported locale-specific naming formats (both orders work):
- <base>-uhd_<locale>.fnt  (e.g. bigFont-uhd_ko_KR.fnt, chatFont-uhd_ko_KR.fnt, goldFont-uhd_ko_KR.fnt)
- <base>_<locale>-uhd.fnt  (e.g. bigFont_ko_KR-uhd.fnt, chatFont_ko_KR-uhd.fnt, goldFont_ko_KR-uhd.fnt)
- -hd and base (no suffix) variants are also supported.

Fallback behavior:
1. Locale-specific font (<base> + <locale>) is preferred first, then generic <base>.fnt (e.g. bigFont-uhd.fnt).
2. If a string contains characters not present in the bundled font, it automatically falls back to the original GD font (when no localized script like Hangul/CJK is present).
3. Make sure the `page id=0 file="..."` line inside each .fnt matches its .png filename.
