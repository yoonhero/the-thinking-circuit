# The Thinking Circuit Demo · Steam 등록 자료

**[문서·소스]** 이 폴더는 제작자용입니다. 압축을 풀고 `index.html`을 열면 예고편과 플레이 화면, 상점 이미지를 볼 수 있습니다. `reviewer-en.txt`에는 모든 풀이가 들어 있으므로 상점 소개에 붙이지 마세요. 플레이어에게 보낼 앱은 이 폴더에 없습니다.

## 상점에 넣을 파일

| 항목 | 파일 | 용도 |
| --- | --- | --- |
| 데모 소개 | `store-ko.txt`, `store-en.txt` | 짧은 소개와 긴 소개를 각각 복사. 인터페이스 언어는 영어와 한국어를 선택 |
| 플레이 화면 | `screenshots/01`부터 `06`까지 | 게임 중 화면. 연령 적합성 표시를 직접 검토 |
| 예고편 | `trailer/The-Thinking-Circuit-Demo.mp4`, `trailer/poster.png` | 게임플레이 영상과 해당 영상에서 뽑은 포스터 |
| 데모 상점 | `art/header.png`, `small.png`, `main.png`, `vertical.png` | 주홍색 DEMO가 붙은 타이틀 |
| 데모 라이브러리 | `art/library-*.png` | capsule, header, hero, logo. 배경과 로고를 따로 올리고 로고를 가운데 정렬 |
| 아이콘 | `art/shortcut.png`, `art/app.jpg` | 바로가기, 앱 아이콘 순서 |
| 본편 출시 예정 페이지 | `base-art/` | DEMO가 없는 본편용 이미지. 본편 소개와 출시 계획은 별도 확정 |
| 빌드 심사 | `reviewer-en.txt` | 영어 버튼 이름과 진행 순서가 있는 영문 검토 메모 |

**[설계자 해석]** 첫 공개에는 본편 페이지에 데모 다운로드 버튼을 연결하는 방식을 권합니다. 독립 데모 페이지를 운영한다면 데모에서 경험할 수 있는 범위만 소개하세요. [Valve 데모 안내](https://partner.steamgames.com/doc/store/application/demos) · [이미지 규격](https://partner.steamgames.com/doc/store/assets) · [이미지의 문구 규칙](https://partner.steamgames.com/doc/store/assets/rules) · [예고편 규격](https://partner.steamgames.com/doc/store/trailer)

## Steamworks 준비 순서

1. **[문서·소스]** 본편 앱을 만들고 본편 관리 화면의 **All associated packages, DLC, demos and tools → Add Demo**에서 데모를 생성합니다. 데모 유형이 **Demo**이고 General Application Settings의 연결 대상이 본편 App ID인지 확인합니다. 데모에 macOS Depot을 만들고 테스트할 패키지에서 그 Depot을 받을 수 있는지 확인합니다. [Valve 데모 설정](https://partner.steamgames.com/doc/store/application/demos) · [플랫폼](https://partner.steamgames.com/doc/store/application/platforms)
2. **[문서·소스]** macOS 실행 항목은 설치 루트의 `The Thinking Circuit Demo.app`입니다. 인수는 비웁니다. 앱 번들을 지정해야 Apple Silicon에서 해당 빌드를 우선 선택할 수 있습니다. [SteamPipe와 실행 옵션](https://partner.steamgames.com/doc/sdk/uploading)
3. **[문서·소스]** 싱글 플레이어, 영어·한국어 인터페이스, 마우스 또는 트랙패드와 키보드, 로컬 자동 저장을 표시합니다. Steam Cloud, 도전 과제, 컨트롤러 및 본편으로의 저장 이전은 지원 대상으로 표시하지 않습니다.
4. **[문서·소스] 목표** macOS 13 이상, Metal, 64비트 arm64 및 x86_64. 작업대는 최소 1100 × 720 포인트의 창을 사용합니다. **사용자 확인 필요** 최저 기종과 메모리는 실기기에서, 설치 용량은 공증한 최종 Depot에서 확인합니다. 64비트와 공증 여부는 검증한 시점에 각각 표시하세요. [Mac 설정](https://partner.steamgames.com/doc/store/application/platforms)
5. **[문서·소스]** 앱 내 생성형 AI 호출은 없습니다. AI 도구의 도움을 받은 플레이어용 문구, 그래픽, 효과음 및 상점 번역의 실제 제작 내역을 점검하고 해당 범위를 Content Survey에 기재합니다. 제품명과 로고, 글자 원본, 배포 자산의 사용 권리도 소유자가 검토해야 합니다. [콘텐츠 설문](https://partner.steamgames.com/doc/gettingstarted/contentsurvey) · [심사](https://partner.steamgames.com/doc/store/review_process)

## Mac 앱을 준비할 때

**[문서·소스]** 소규모 테스트용 임시 서명 ZIP은 Steam에 올릴 수 없습니다. Steam용 앱 사본에 Developer ID Application 인증서, Hardened Runtime, 보안 타임스탬프를 적용합니다. Steam 오버레이용 권한은 `tools/steam-entitlements.plist`에 있습니다. App Sandbox를 켜지 마세요. 별도로 직접 배포할 Mac 앱에는 이 오버레이 권한을 사용하지 않습니다. [Mac용 Steam 권한](https://partner.steamgames.com/doc/store/application/platforms) · [Apple 서명 요건](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution)

**[문서·소스]** 서명한 앱을 ZIP으로 묶어 Apple 공증을 신청하고 Accepted 결과와 로그를 확인합니다. 티켓은 앱에 부착합니다. 서명 이후 앱 내부를 수정하면 다시 서명하고 공증해야 합니다. Apple 인증 정보는 본인의 키체인에 둡니다. [Apple 공증과 티켓 부착](https://developer.apple.com/documentation/security/customizing-the-notarization-workflow)

## SteamPipe 미리보기

**[문서·소스]** 이 폴더의 `tools/prepare.py`는 Mac에서 실행하는 로컬 준비 도구입니다. Python 3와 Xcode 명령줄 도구가 필요합니다. `steam-preview` 하위 명령의 인수 순서입니다.

| 인수 | 값 |
| --- | --- |
| 첫 번째 경로 | Steam 전용 서명과 공증을 마친 `The Thinking Circuit Demo.app` |
| 두 번째 경로 | 아직 존재하지 않는 출력 폴더 |
| `--base-id` | 본편 App ID |
| `--demo-id` | 본편과 다른 데모 App ID |
| `--depot-id` | 데모에 속한 macOS Depot ID |

숫자 형식과 두 App ID의 구분은 로컬에서 검사합니다. 실제 소유권과 앱 연결은 Steamworks에서 대조하세요. 검사가 끝나면 `content/`에 앱 하나, 별도로 `build-output/`과 `preview.vdf`가 만들어집니다. 이 도구는 Steam에 로그인하지 않습니다. SDK의 SteamPipe에서 해당 VDF로 미리보기를 실행하면 파일 목록과 로그만 생성됩니다. `Preview`는 1이고 `SetLive`는 없습니다. [Valve 빌드 스크립트](https://partner.steamgames.com/doc/sdk/uploading)

## 공개 직전

- **[설계자 해석] 사용자 확인 필요** 생성한 파일 목록에서 앱 외부의 자료와 개인 파일이 없는지 확인합니다. 실제 업로드는 별도로 승인한 뒤 데모 App ID로 진행합니다. 비공개 베타에서 새 계정 설치, 실행, Shift+Tab 오버레이, 한글 이름 입력, 소리, 전체 화면, 재시작 후 이어하기, 마지막 XOR까지 확인합니다.
- **[문서·소스]** 본편보다 데모를 먼저 공개하려면 본편 페이지가 Coming Soon으로 공개돼 있어야 합니다. 데모 상점과 빌드의 체크리스트 및 심사를 마친 뒤 공개합니다. 공개 후 본편 상점 페이지를 다시 게시하고 일반 사용자에게 다운로드 버튼이 보이는지 확인합니다. [데모 공개 절차](https://partner.steamgames.com/doc/store/application/demos)
