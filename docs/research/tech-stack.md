# 기술 선택과 성능 기준

작성일: 2026-11-26. 질문: 어떤 언어·엔진으로 만들고, "부드럽다"를 무엇으로 재며, macOS Steam 배포에 무엇이 필요한가?

## 1. 확인한 사실

### 개발 Mac (실측)

| 항목 | 값 | 확인 명령 |
| --- | --- | --- |
| 기종 | MacBook Pro, Apple M3 Pro (Mac15,6), 메모리 18 GB | `sysctl hw.model hw.memsize` |
| OS | macOS 27.2 (26B123) | `sw_vers` |
| 화면 | 내장 Liquid Retina XDR, 3024×1964 | `system_profiler SPDisplaysDataType` |
| 도구 | Xcode 26.2, Apple clang 17.0.0, CMake 4.2.3, Python 3.15.2. Rust, Godot, SDL3는 설치돼 있지 않음 | `xcodebuild -version` 등 |

화면 최대 주사율은 120 Hz다(**실측**: 스파이크의 `NSScreen.maximumFramesPerSecond`, 표시 간격 p50 8.33 ms, [first-playable §6](../../plans/first-playable.md#6-스파이크-결과-기록)).

### Steam macOS 배포 조건

| 사실 | 출처 | 라벨 |
| --- | --- | --- |
| 새 macOS 앱은 64비트이고 Apple 공증을 받아야 한다 | [Steamworks: Platforms](https://partner.steamgames.com/doc/store/application/platforms) | [문서·소스] |
| 권한 `com.apple.security.cs.disable-library-validation`(Steamworks·오버레이 라이브러리 로드), `com.apple.security.cs.allow-dyld-environment-variables`(오버레이 주입) 필요. `com.apple.security.app-sandbox`는 Steam과 함께 쓸 수 없다 | 같은 문서 | [문서·소스] |
| 새 OS 판은 비밀번호 걸린 beta 브랜치로 올려 시험한 뒤 기본 브랜치로 옮긴다 | 같은 문서 | [문서·소스] |
| 같은 문서의 "OS X 10.11 이상" 표기는 오래됐다. Steam 클라이언트는 2025-10-15부터 macOS 12 이상만 지원한다 | [MacRumors](https://www.macrumors.com/2025/08/06/STEAM-CLIENT-REQUIRES-MACOS-12-OCTOBER-15/) | [타인 평가: 보도] |
| Steam 하드웨어 설문의 macOS 비율은 2026년 7~9월 약 1.9~2.3% | 보도 요약: [TechLila](https://www.techlila.com/mac-gaming-statistics/), [Kinguin](https://www.kinguin.net/news/gaming-and-software/766/mac-vs-pc-for-gaming). Steam 설문 페이지는 이 세션에서 열리지 않음 | [타인 평가] |
| macOS 사용자 중 Apple Silicon 비율, macOS 버전 분포 | 확인 못 함 | **미확인** |

### 웹 기술과 Steam 오버레이

| 사실 | 출처 | 라벨 |
| --- | --- | --- |
| 브라우저 기술로 만든 게임에서는 인게임 오버레이가 지원되지 않는다. 브라우저가 렌더링을 별도 GPU 프로세스에서 하기 때문으로 설명된다 | [Steam 토론](https://steamcommunity.com/discussions/forum/10/591756872987476379/) | [타인 평가] |
| Electron + steamworks.js에서 Mac 오버레이가 동작하지 않았다는 보고 | [steamworks.js #50](https://github.com/ceifa/steamworks.js/issues/50) | [타인 평가] |
| Tauri에서 오버레이를 띄우려는 시도 이슈 | [tauri #6196](https://github.com/tauri-apps/tauri/issues/6196) | [타인 평가] |

### 라이브러리 기능

| 라이브러리 | 확인한 기능 | 출처 |
| --- | --- | --- |
| SDL3 | 창·입력·IME 영역 지정(`SDL_SetTextInputArea`), 이벤트 타임스탬프. GPU API(Metal 백엔드 포함)는 SDL 3.2부터 | [SDL_SetTextInputArea](https://wiki.libsdl.org/SDL3/SDL_SetTextInputArea). GPU API·이벤트 타임스탬프의 문서 쪽은 이 세션에서 열지 않음(**미확인**) |
| SDL_ttf 3 | FreeType + HarfBuzz 래퍼, 3.0 정식판에서 동적 글리프 캐시를 가진 텍스트 엔진 추가. `TTF_SetFontLanguage` 존재 | [GitHub](https://github.com/libsdl-org/SDL_ttf), [발표](https://discourse.libsdl.org/t/announcing-the-sdl-ttf-3-official-release/58268) |
| Dear ImGui | SDL3 백엔드 공식 제공. IME 위치를 SDL에 넘기는 경로가 있으나, 한 포팅의 주석은 SDL3에서 위치가 어긋난다고 적는다 | [imgui_impl_sdl3.h](https://github.com/ocornut/imgui/blob/master/backends/imgui_impl_sdl3.h), [imgui-beef 주석](https://github.com/maihd/imgui-beef/blob/master/ImGuiImplSDL3/src/ImGuiImplSDL3.bf) |
| Steamworks SDK | C++ 네이티브. 오버레이는 DirectX·OpenGL·Metal·Vulkan 게임에 걸리고, Steam에서 실행한 게임에 자동으로 붙는다. 개발 중에는 `SteamAPI_Init`이 그래픽 장치 생성보다 먼저 와야 한다. 프레임을 계속 그려야 한다 | [Steamworks: Overlay](https://partner.steamgames.com/doc/features/overlay) |
| Godot 4 | macOS 내보내기, 서명·공증 설정을 내보내기에 포함. Apple Silicon·Intel 범용 바이너리. GodotSteam GDExtension이 Steamworks 전체 API 제공(Mac universal) | [Godot 문서](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_macos.html), [GodotSteam](https://godotengine.org/asset-library/asset/2445), [Mac 내보내기 안내](https://godotsteam.com/tutorials/mac_export/) |
| 이전 MVP | SvelteKit 2, Svelte 5, Vite 7, Vitest 3, Playwright. 런타임 의존성 `html-to-image` 하나 | `MVP/package.json` |

## 2. 후보 비교 (같은 작은 퍼즐 기준)

기준 퍼즐: [campaign.md](../design/campaign.md)의 2-2 두 수 정렬. 부품 6종 이하, 노드 ≤ 10, 공개 사례 6개. 기준 동작: 부품 놓기, 끌어서 연결, 값 편집, 사례 넘기기, 전체 검사, 반례로 이동, 선 하나 탐침(예측 입력 + 실제 값).

평가는 **[설계자 해석]**이다. "비용"은 첫 플레이어블까지의 상대 크기다.

| 항목 | C++20 + SDL3 (+SDL_ttf, ImGui는 도구용) | Godot 4 (+GDExtension C++ 코어) | Rust + wgpu | Tauri 2 (기존 웹 UI) | Electron (기존 웹 UI) |
| --- | --- | --- | --- | --- | --- |
| macOS 빌드·공증 | CMake + Xcode 도구로 직접. 앱 번들·권한 파일을 손으로 만든다(중) | 내보내기 설정에 포함(하) | cargo-bundle 등 + 직접 서명(중) | 도구가 서명·공증 지원(하) | electron-builder 등(하) |
| Steam 오버레이 | Valve 문서가 Metal 지원을 명시. 실제 동작은 beta 브랜치에서 확인 | GodotSteam 사용 사례 많음 | wgpu Metal 백엔드라 같은 조건(확인 필요) | 동작 안 한다는 보고 | Mac에서 동작 안 한다는 보고 |
| 한글 조판·IME | SDL_ttf(HarfBuzz) + SDL IME. 조합 중 글자 표시는 직접(중~상) | 내장 텍스트 서버, IME 지원(하) | cosmic-text 등(중) | 브라우저 그대로(하) | 브라우저 그대로(하) |
| 그래프 캔버스 | 직접 그린다: 곡선, 히트 테스트, 확대(중) | GraphEdit 노드가 있으나 아트에 맞추려면 직접 그리기(중) | 직접(중~상) | 이전 MVP의 SVG 방식 재작성(하) | 같음(하) |
| 코어 테스트 | 순수 C++ 라이브러리, 창 없이 테스트(하) | 코어를 C++ GDExtension으로 두면 같음 | 순수 Rust(하) | TS 코어(하). 브리프는 로직을 새로 짜라고 함 | 같음 |
| 학습 중 편집 | 작업 스레드 + 스냅샷(직접 통제) | 스레드 API 있음, 엔진 루프와 맞춰야 함 | 같음 | 웹 워커 | 웹 워커 |
| 입력 지연 측정 | 이벤트 타임스탬프 → Metal present 콜백까지 직접 잴 수 있다 | 엔진 내부 단계가 가려진다 | 직접 | 브라우저 파이프라인이 가려진다 | 같음 |
| 이전 UI 자산 재사용 | 색·선 굵기·글꼴·SVG 조각 모양만 옮김 | 같음 | 같음 | 코드째 일부 재사용 가능 | 같음 |
| 팀 선호 | 사용자 지정 1순위 | — | — | — | — |

### 추천

**C++20 순수 코어 + SDL3 셸**로 시작한다. 근거:

1. 사용자가 C++를 1순위로 지정했다.
2. 코어(그래프, 평가, 판정, 학습)를 창 없는 C++ 라이브러리로 두면, 화면 층을 나중에 Godot로 바꿔도 코어는 그대로 쓴다. 결정의 되돌림 비용이 화면 층에 갇힌다.
3. 입력→화면 지연을 이벤트 타임스탬프부터 Metal present까지 직접 잴 수 있어, "부드럽다"를 측정하는 첫 목표와 맞는다.
4. 웹 셸(Tauri, Electron)은 Mac에서 Steam 오버레이가 안 된다는 보고가 있고, 브리프가 로직을 새로 짜라고 하므로 이전 코드 재사용 이득이 작다.

**가장 큰 위험**은 한글 입력(IME)과 텍스트다. 회로 이름 붙이기에 한글 입력이 들어간다.

**재검토 조건**: 화면 층을 Godot 4로 바꾸는 것은 **같은 Mac에서 같은 시험을 했을 때 SDL3 빌드는 실패하고 Godot 빌드는 통과할 때만**이다. 코어는 바꾸지 않는다.

| 시험 | 항목 | SDL3에서 막혔다고 보는 조건 | 그다음 |
| --- | --- | --- | --- |
| 한글 IME | 회로 이름 입력란에서 ① 조합 중인 글자가 입력란 안에 보인다, ② 받침을 고친다(예: "갑"을 쓰다 백스페이스로 "가"로 되돌림, "닭"처럼 겹받침), ③ Enter로 확정, ④ 저장 후 다시 열면 같은 이름이 보인다. 후보 창 위치가 입력란 옆인지도 본다 | 2일 작업 안에 ①~④ 중 하나라도 안 됨 | 같은 네 항목을 Godot 4 LineEdit으로 시험 |
| Steam 오버레이 | 먼저 확인: Steam 클라이언트에서 실행했는가(또는 `SteamAPI_RestartAppIfNecessary`), `SteamAPI_Init`이 Metal 장치 생성보다 먼저인가, Steam 설정에서 오버레이가 켜져 있는가, 앱 종류가 'Software'가 아닌가, 권한 파일에 두 항목이 있는가, macOS 개인정보 보호 권한(Steam에 손쉬운 사용·화면 기록을 주라는 사용자 답변이 있다, [Steam 토론](https://steamcommunity.com/discussions/forum/2/601900047372715021/) **[타인 평가]**). 그다음 Shift+Tab과 `ISteamUtils::IsOverlayEnabled`로 확인 | 위 점검을 모두 마친 뒤에도 beta 브랜치 설치본에서 오버레이가 뜨지 않음 | 같은 Steam 앱·같은 Mac에서 Godot + GodotSteam 빌드로 시험 |

근거: Valve 문서는 오버레이가 Metal을 지원하며, Steam에서 실행한 게임에 자동으로 걸리고, 개발 중에는 `SteamAPI_Init`이 그래픽 장치 초기화보다 먼저 와야 한다고 적는다. 또한 오버레이는 게임이 **프레임을 계속 그려야** 하며, 렌더링을 멈추거나 바뀐 부분만 그리는 방식은 지원하지 않는다고 적는다([Steamworks: Overlay](https://partner.steamgames.com/doc/features/overlay)) **[문서·소스]**. 따라서 전력을 아끼려고 정지 화면에서 렌더링을 멈추는 최적화는 오버레이가 열려 있는 동안 끈다.

## 3. 경계

```mermaid
flowchart LR
  subgraph UI[화면 스레드: SDL3]
    E[편집: 놓기·연결·값] --> V[보기 상태<br/>카메라·선택·탐침]
    V --> RD[렌더링: SDL_GPU/Metal]
  end
  subgraph CORE[순수 C++ 코어: 창 없음]
    G[회로 그래프<br/>검증·순환 거부] --> EV[평가<br/>double 기준]
    EV --> J[퍼즐 판정<br/>사례·한도·반례]
  end
  subgraph TR[학습 스레드]
    T[학습 실행<br/>시드·예산] --> S[결과 스냅샷]
  end
  E -- 편집 명령 --> G
  G -- 불변 그래프 스냅샷 --> EV
  G -- 불변 그래프 스냅샷 + 버전 --> T
  S -- 버전 붙은 결과 --> V
```

| 층 | 책임 | 하지 않는 것 | 시험 방법 |
| --- | --- | --- | --- |
| 회로 그래프 | 노드·포트·선, 입력 하나당 선 하나, 출력 분기 허용, 순환 거부, 실행 취소 단위 | 그리기, 시간 | 단위 테스트(이전 MVP의 `graph.test.ts` 규칙을 사양으로 옮김) |
| 평가·판정 | 한 사례의 모든 선 값, 공개 사례 전체 검사, 첫 반례, 부품·선 한도 | 학습 | 단위 테스트, 퍼즐마다 풀이·오답 고정 사례([campaign.md](../design/campaign.md)의 표) |
| 학습 실행 | 같은 그래프 스냅샷을 시드·예산으로 학습, 진행 중 결과를 버전과 함께 내보냄 | 그래프 수정 | 결정성 테스트(같은 시드 = 같은 결과), 복도 기준값([corridor_q.py](../design/scripts/corridor_q.py)) |
| 화면 | 입력 처리, 보기 상태, 렌더링, 소리 | 계산 규칙 | 측정 하네스(§4), 플레이테스트 |

규칙: 학습 스레드는 그래프를 고치지 않는다. 편집이 오면 화면은 즉시 새 그래프를 그리고, 진행 중 학습 결과에는 "옛 회로" 표시를 붙인다. 학습은 다음 판 경계에서 멈추고 새 스냅샷으로 다시 시작할지 플레이어가 정한다.

## 4. "부드럽다"의 측정 조건

모든 수치는 **목표**다. 실측값은 첫 플레이어블에서 기록한다.

### 측정 장면

| 장면 | 회로 크기 | 조작 |
| --- | --- | --- |
| S1 첫 퍼즐 | 노드 10, 선 9 | 부품 하나를 3초 동안 끌기, 선 하나를 끌어 연결 |
| S2 큰 회로 | 노드 200, 선 300 (이전 MVP 벤치와 같은 노드 수) | 같은 조작 + 확대·이동 |
| S3 학습 중 | S1 또는 복도 퍼즐 + 학습 스레드 실행 중(시드 20개 × 300판 반복) | 같은 조작 + 값 편집 |

### 지표와 목표

| 지표 | 정의 | 목표 |
| --- | --- | --- |
| 드래그 중 프레임 시간 | 드래그 동안 연속 present 간격 | S1·S2·S3 모두 p95 ≤ 화면 주기(120 Hz면 8.3 ms, 60 Hz면 16.7 ms), p99 ≤ 16.7 ms |
| 입력→화면 지연 | 사각형 좌표를 만든 SDL 이동 이벤트의 시각 → 해당 프레임의 Metal 표시 시각(`MTLDrawable.presentedTime`) | 개발 Mac 120 Hz 기준 p95 ≤ 33 ms, p99 ≤ 35 ms |
| 편집→값 반영 | 값 편집 확정 → 모든 선 값과 사례 판정이 새 값으로 그려진 프레임 | S1·S2에서 1프레임 안 |
| 학습 중 편집 반응 | S3에서 위 세 지표 | 학습이 없을 때와 같은 목표 |
| 전체 검사 | 버튼 → 첫 반례를 선택하고 통과 수를 그린 프레임. 사례 점 애니메이션(180 ms)은 따로 돌며 이 시간에 넣지 않는다 | S1·S2에서 ≤ 50 ms |

### 측정 방법

1. 앱 안 측정 하네스: 입력 이벤트 타임스탬프, 그 입력이 들어간 프레임 번호, present 콜백 시각을 링 버퍼에 남기고 CSV로 저장한다.
2. 자동 조작: 같은 드래그 경로를 스크립트로 재생해 회차마다 같은 입력을 준다(30회 × 3초).
3. 교차 검증: 휴대폰 240 fps 슬로모션으로 커서와 부품을 함께 촬영해, 하네스 값과 프레임 단위로 맞춘다(5회).
4. 기록 양식: `날짜 | Mac 기종 | 칩 | macOS 버전 | 화면 주사율 | 빌드 커밋 | 장면 | p50/p95/p99`. 기록 위치는 `plans/first-playable.md`의 측정 표.

## 5. CPU 기준과 GPU

- **정답 기준**: 코어의 평가·판정·학습 기준 구현은 CPU `double`이다. 퍼즐 판정(오차 ≤ 0.001)은 항상 이 구현으로 한다.
- **작업량 추정(설계자 해석)**: 첫 퍼즐 평가는 노드 10 × 사례 6 = 60번의 연산이다. 복도 학습은 시드 20 × 300판 × 5걸음 = 30,000번의 Q 갱신이다. 둘 다 CPU에서 밀리초 미만으로 예상되며, GPU 디스패치 오버헤드보다 작을 가능성이 크다. 따라서 **첫 플레이어블에는 GPU 계산을 넣지 않는다.**
- **손익분기 실험**(콘텐츠 확장 단계): 은닉층 학습 퍼즐을 기준으로 "회로 수 B × 사례 수 N × 노드 수 K"를 B ∈ {1, 20, 200, 2000}, N ∈ {16, 256, 4096}, K ∈ {10, 100, 1000}으로 바꾸며, CPU 한 스레드·CPU 여러 스레드·Metal 계산을 학습 1단계 벽시계 시간(데이터 복사 포함)으로 비교한다. GPU가 CPU 여러 스레드보다 2배 이상 빠른 영역이 플레이 중 실제로 생기는 퍼즐에만 도입한다.
- **CPU/GPU 비교 허용 오차(초안)**: 한 번의 순전파 값마다 `|gpu − cpu| ≤ 1e-5 + 1e-5·|cpu|`(GPU float32 기준). 학습은 궤적이 갈라질 수 있으므로 값 대신 결과를 비교한다: 같은 시드에서 퍼즐 통과/실패가 같아야 하고, 최종 손실 차이 ≤ 1e-3. 이 기준은 첫 GPU 실험에서 실제 오차 분포를 본 뒤 고친다.

## 6. 남은 확인

- Steam 하드웨어 설문 원 페이지의 macOS 버전·Apple Silicon 비율. 출시 후보의 최소 macOS를 이 값으로 정한다(현재 가정: macOS 13 이상, Apple Silicon 기본 + Intel 범용 바이너리 여부는 그때 결정).
- SDL3 GPU API와 이벤트 타임스탬프 문서.
- 이전 MVP 글꼴(DejaVu, Noto CJK)의 라이선스 파일(`MVP/static/fonts/v12/`) 조건 확인.
- 실제 작업대(S1)에서 드래그 입력→표시 p95 ≤ 33 ms를 반복 측정한다. 스파이크의 기본 순서 실측은 32.27 ms였다. [측정 조건과 재검토 기준](../../plans/first-playable.md#첫-플레이어블의-입력표시-목표)
