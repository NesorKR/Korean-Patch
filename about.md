# Korean Patch

Geometry Dash 한국어 로컬라이제이션 패치 모드입니다.

## Features
- 번들 한글 비트맵 폰트(`bigFont`, `goldFont`, `chatFont` 등) 지원 및 미지원 문자 감지 시 원본 폰트 자동 폴백
- `ko_KR.json` 기반 UI/설정/팝업/온라인 브라우저/게임플레이 번역 (레벨명·제작자·유저명·댓글 등 고유 명사 보호)
- UTF-8 멀티바이트 색상 태그(`TextArea` / `MultilineBitmapFont`) 및 줄바꿈 보정
- 로케일별 번역 스프라이트 시트 오버라이드 지원

## Credits & License
- Licensed under **GNU General Public License v3.0 (GPL-3.0)** — see [LICENSE](LICENSE).
- UTF-8 `MultilineBitmapFont` rendering approach, sprite sheet override pattern, and English UI string extraction reference were adapted from **[GDL (Geometry Dash Localization)](https://github.com/gdlocalisation/gdl-geode)** by **GDL Team** (`@jaan2897` and contributors), with permission from `@jaan2897`.
