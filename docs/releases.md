# 공개 빌드와 다음 마일스톤

[모든 릴리스](https://github.com/yoonhero/the-thinking-circuit/releases) · [빌드와 테스트](development.md)

각 릴리스의 **Assets**에서 기기에 맞는 ZIP과 같은 이름의 `.sha256`을 받는다. GitHub의 **Source code**는 그 빌드의 개발용 소스다. 각 태그의 README에 필요한 라이브러리, 빌드 명령과 실행 방법이 있다.

| Mac 사전 배포판 | 내용 | 소스 |
| --- | --- | --- |
| [E1 검수 후보 · 31 RC1](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.31-e1.rc1) | 반복 검사 최적화. 전용 저장 폴더 E1 Review 31. Apple Silicon·Intel, 영어 기본 | [`demo-v0.1.22-build.31-e1.rc1`](https://github.com/yoonhero/the-thinking-circuit/tree/demo-v0.1.22-build.31-e1.rc1) |
| [데모 0.1.22 · 30](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.30) | 공식 사운드트랙 Snap Fit 2. Apple Silicon·Intel, 영어 기본 | [`demo-v0.1.22-build.30`](https://github.com/yoonhero/the-thinking-circuit/tree/demo-v0.1.22-build.30) |
| [데모 0.1.22 · 29](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.29) | 선 하나에서 XOR까지. Apple Silicon·Intel, 영어 기본 | [`demo-v0.1.22-build.29`](https://github.com/yoonhero/the-thinking-circuit/tree/demo-v0.1.22-build.29) |
| [쇼케이스 0.1.17 · 20](https://github.com/yoonhero/the-thinking-circuit/releases/tag/showcase-v0.1.17-build.20) | S-1 마지막 다리, S-2 숫자를 읽는 회로. Apple Silicon, 한국어 기본 | [`showcase-v0.1.17-build.20`](https://github.com/yoonhero/the-thinking-circuit/tree/showcase-v0.1.17-build.20) |

**[문서·소스]** 모든 Mac 빌드는 Metal과 macOS 13 이상이 필요하다. 데모 빌드 29와 30은 진행 기록과 소리 설정을 공유한다. E1 후보와 쇼케이스는 각각 별도로 저장한다. 임시 서명했으며 Developer ID 서명과 Apple 공증은 없다. Gatekeeper가 실행을 차단할 수 있다. [Apple의 안내](https://support.apple.com/en-us/102445)를 참고한다.

**실측(Apple M3 Pro / macOS 27.3)** [빌드 31 RC1 소스](https://github.com/yoonhero/the-thinking-circuit/commit/097603d133fa03370421705bff815d54b5cf09d0)로 재현한 앱은 공개 ZIP의 앱과 일치했다. 회귀 검사 22종을 통과했다. 같은 회로를 다시 검사할 때 CPU 처리 시간의 중앙값 기준으로 빌드 30보다 2-1은 2.56배, 2-2는 2.70배, XOR은 1.53배 빨랐다. 1-2의 첫 검사 p95는 2.5% 늘었다. 과제별로 각 빌드에서 480회씩 측정했다. 입력부터 화면 표시까지의 지연과 실물 Intel Mac은 미확인이다. macOS 명령줄 검사에서 Gatekeeper가 앱을 거부했다.

**실측(Apple M3 Pro / macOS 27.3)** [빌드 30 소스](https://github.com/yoonhero/the-thinking-circuit/commit/26701767518e6636915e2599ca1de5afc156e290)로 재현한 앱이 로그인 없이 받은 ZIP의 앱과 일치했다. 회귀 검사 21종을 통과했다. [악보와 합성기](https://github.com/yoonhero/the-thinking-circuit/tree/demo-v0.1.22-build.30/film/snap_fit_2)로 재생성한 게임 음원 8곡은 모두 원본과 해시가 같다. 공개 ZIP을 풀어 Apple Silicon과 Rosetta에서 로비, 키보드 배선 수정과 신호 추적을 무창으로 실행했다. 서명 무결성은 통과했다. Gatekeeper가 실행 정책 검사에서 거부했고 공증 티켓이 없었다. 보안 설정을 유지한다.

**실측(Apple M3 Pro / macOS 27.3)** 데모 29와 쇼케이스 20의 새 복제본에서 앱을 다시 만들고 배포 ZIP의 앱과 파일을 대조했다. 데모 20종, 쇼케이스 21종의 회귀 검사를 통과했다. 쇼케이스는 두 회로에 각각 32,768개 입력을 넣어 정답과 대조했다. SDL 입력과 Metal 무창 재생으로 검사했다. Intel용 데모는 Rosetta에서 확인했다. 실물 Intel Mac과 브라우저에서 내려받은 앱의 Finder 첫 실행은 미확인이다.

## 언제 올리는가

**[설계자 해석]** 플레이어가 직접 확인할 수 있는 변화가 한 단위다. 매번 구현을 끝낼 때 아래 순서로 공개 단계를 정한다.

1. **커밋** — 기능과 회귀 검사를 함께 묶는다. 기여 범위만 선별해 깨끗한 브랜치에서 검증하고 일반 push로 올린다. 기본 브랜치의 다른 작업과 로컬 미완성 변경을 섞지 않는다.
2. **후보** — 새 과제, 입력 흐름, 판정, 저장 또는 성능 변화가 끝나면 실제 사용자가 여는 ZIP을 새 폴더에 푼다. 빈 저장부터 대표 경로, 실패 후 수정, 재시작·이어하기, 두 언어와 지원하는 입력 방식을 확인한다. 성능 주장은 전후 측정을 남긴다.
3. **공개 범위** — 공개 승인이 있는 빌드와 자산만 다룬다. 권리와 출처, 제삼자 고지, 개인 경로·키·저장·로그·불필요한 미디어를 검사한다. 실행 파일은 Releases에 둔다. 데모 30은 약 21.35 MiB, 데모 29는 약 24 MiB, 쇼케이스 20은 약 2.7 MiB다. 다음 번에 용량이 늘면 중복 리소스와 원본 촬영물부터 확인한다.
4. **버전** — 채널·앱 버전·빌드 번호로 고유한 태그를 단다. 예를 들어 `demo-v0.1.22-build.29`다. 다른 소스는 별도 태그로 추적한다. 태그에서 새로 빌드한 앱을 대조하고, 후보와 연결된 커밋·묶음 해시를 확인한다. Mac 태그는 해당 빌드와 재현에 필요한 소스를 추린 스냅숏이다. 변경을 본편으로 가져올 때는 해당 코드 변경만 검토한다.
5. **프리릴리스** — 초안에서 플레이 변화, 설치법, 대상 OS·아키텍처, 서명·공증, 저장 경로의 분리 여부, 검사 범위와 미검증 항목, 알려진 문제를 적는다. ZIP과 SHA-256을 붙인다. 첨부 후 태그·커밋·해시를 다시 확인하고 테스트판은 Pre-release로 공개한다. 공개 주소에서도 로그인 없이 받아 실행해 본다. 검증을 마친 정식판만 Latest로 지정한다.
6. **수정과 복구** — 이미 발행한 태그를 옮기거나 같은 이름의 ZIP을 바꾸지 않는다. 문제가 있으면 노트 상단에 알리고 이전 검증판이 있으면 안내 링크를 되돌린다. 데이터 손실 위험이 있으면 배포를 중지한다. 수정 커밋과 새 빌드 번호를 검증해 다시 발행한다.

**[문서·소스]** [Aseprite의 베타 표기](https://github.com/aseprite/aseprite/releases/tag/v1.3.18-beta3), [Godot의 안정판 릴리스](https://github.com/godotengine/godot/releases)와 [빌드별 배포](https://github.com/godotengine/godot-builds/releases), [GitHub의 릴리스 관리 절차](https://docs.github.com/en/repositories/releasing-projects-on-github/managing-releases-in-a-repository)를 참고했다.
