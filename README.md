# Korean Patch

Geode SDK v6.1.0 (`Geometry Dash 2.2091`, C++23) 기반 한국어 번역 모드입니다.

## Build & Deploy
Geometry Dash를 종료한 상태에서 아래 중 하나를 실행하세요:
- [deploy.bat](deploy.bat) 실행
- 또는 `cmake --build build --config RelWithDebInfo --target Korean_Patch_PACKAGE`

## Directory Structure
- `resources/fonts/` — 로케일별 한글 비트맵 폰트(`.fnt`, 단일 페이지 `.png`)
- `resources/lang/` — JSON 번역 사전(`ko_KR.json` 등)
- `resources/spritesheets/` — 텍스트 이미지 버튼용 번역 스프라이트 시트(`TranslatedFrames_<locale>.plist/.png`)
- `src/` — 코어 매니저(`FontManager`, `TranslationManager`, `TranslationContext`) 및 UI/텍스트 훅

## License & Credits
- This project is licensed under the **GNU General Public License v3.0** ([LICENSE](LICENSE)).
- Based in part on ideas and reference assets from [gdlocalisation/gdl-geode](https://github.com/gdlocalisation/gdl-geode) (GPL-3.0) by **GDL Team** (`@jaan2897` and contributors), used under GPL-3.0 with permission from `@jaan2897`.
