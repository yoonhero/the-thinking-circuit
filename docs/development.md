# 빌드와 테스트

**[문서·소스]** [회로 코어](../core/CMakeLists.txt)는 C++20으로 회로를 평가하고 입력 사례별로 결과를 판정한다. [macOS 앱](../app/CMakeLists.txt)은 이 코어를 포함하며 SDL3, Metal, AppKit을 사용한다. 모든 명령은 저장소 루트에서 실행한다.

## 회로 코어

CMake 3.24 이상과 C++20 및 UndefinedBehaviorSanitizer를 지원하는 컴파일러가 필요하다. macOS에서 여러 SDK가 설치돼 있다면 먼저 `export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"`로 Xcode의 SDK를 선택한다.

```sh
cmake -S core -B core/build -DCMAKE_BUILD_TYPE=Debug
cmake --build core/build
ctest --test-dir core/build --output-on-failure
```

**[문서·소스]** `graph_test`는 그래프의 연결과 계산을, `judge_test`는 퍼즐 판정을 검사한다. Linux에서 코어만 다룰 때도 이 경로를 사용한다. 작업대 렌더링과 입력은 이 검사 범위에 포함되지 않는다.

## macOS 작업대

[실행 안내](../README.md#macos에서-실행하기)에 따라 앱을 빌드한 뒤 실행한다.

```sh
ctest --test-dir app/build --output-on-failure
```

**[문서·소스]** 앱의 테스트에는 코어 검사도 포함된다. [창을 열지 않는 검증 방법](local/focus-free-testing.md)에서 자동 입력과 화면 캡처의 범위를 확인할 수 있다. 실제 키보드 입력기와 표시 지연은 별도 실기기 검증이 필요하다.

## 튜토리얼 데모

**[문서·소스]** 저장소 루트에서 아래 명령을 실행하면 일반 작업대와 동일한 게임 코드를 macOS 앱으로 묶는다.

```sh
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B app/build -DCMAKE_BUILD_TYPE=Release
cmake --build app/build --target demo --parallel 10
```

[패키징 스크립트](../app/scripts/package_demo.sh)는 `app/build/The Thinking Circuit Demo.app`에 아이콘과 라이브러리 고지를 넣고 로컬용 임시 서명을 한다. ZIP을 임시 폴더에 다시 풀어 서명을 확인하고 시작 화면과 Metal 무창 키보드 검사를 통과하면 `app/build/The Thinking Circuit Demo.zip`을 남긴다. Developer ID 서명과 공증은 포함하지 않는다.

**[문서·소스]** [실행 진입점](../app/workbench.cpp)에서 데모는 `~/Library/Application Support/The Thinking Circuit/Demo/`, 일반 작업대는 `~/Library/Application Support/NN Complete/Workbench/`를 사용한다. 문제별 작업본과 보관함은 `campaign.json`, 환경 설정은 `settings.json`에 기록한다.

**[문서·소스]** 기본 실행은 [시작 화면과 과제 지도](local/tutorial-lobby-2026-12-14.md)에서 시작한다. `--script lobby`는 표지, 지도, 잠금 안내, 첫 과제 예시, 작업대, 복귀한 표지를 기록한다. 저장본이 있으면 지도를 열고 키보드로 초점을 옮긴 뒤 표지에서 마지막 작업을 이어 연다. 일반 `--shot`은 작업대를 직접 캡처한다.

```sh
SDL_VIDEO_DRIVER=no-video-allowed app/build/workbench --script lobby --shots '0:/tmp/lobby.bmp,1:/tmp/map.bmp,2:/tmp/lock.bmp,3:/tmp/preview.bmp,4:/tmp/board.bmp,5:/tmp/return.bmp'
```

**[문서·소스] 실측(Apple M3 Pro / macOS 27.3, 2026-12-15)**　데모 0.1.12 빌드 13의 arm64 Release ZIP에서 임시 서명과 실행 파일을 확인했다. 개발판과 압축을 푼 데모에서 새 게임, 기존 진행의 사본, 오답 수정을 포함한 BMP 12쌍이 일치했다. Launch Services로 무창 실행한 시작 화면, [과제 지도](../app/results/examples-2026-12-15/map.png), 작업대도 대조했다. CTest 18개를 각각 3회 통과했다. 작업 전후 진행과 설정 파일의 SHA-256이 같았다. [예시 전환과 재생](local/tutorial-lobby-2026-12-14.md#입력을-바꿔-다시-보기)에 시연과 검증 범위를 기록했다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.3, 2026-12-15)**　데모 0.1.11 빌드 12의 arm64 Release ZIP을 임시 위치에 풀고 임시 서명과 실행 파일을 확인했다. 새 진행과 기존 저장 사본, 반례 수정까지 무창 개발 빌드와 데모의 BMP 12쌍이 일치했다. Launch Services로도 무창 실행해 [시작 화면](../app/results/paper-2026-12-15/title.png), [과제 지도](../app/results/paper-2026-12-15/map.png), 첫 작업대의 BMP를 대조했다. CTest 18개가 3회씩 통과했다. 기존 진행 파일과 설정 파일의 SHA-256은 변경 전후 동일했다. [첫 플레이 점검과 시연 범위](local/tutorial-lobby-2026-12-14.md#첫-플레이-점검)에 입력 경로를 기록했다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.3, 2026-12-15)**　데모 0.1.10 빌드 11의 arm64 Release ZIP을 풀어 임시 서명을 확인했다. 새 진행, 기존 진행의 사본, 반례와 수정까지 개발 빌드와 데모의 BMP 12쌍이 같았다. Launch Services로도 무창 실행해 [표지](../app/results/map-2026-12-15/cover.png), [지도](../app/results/map-2026-12-15/map.png), 첫 작업대의 BMP가 일치했다. CTest 18개를 각각 3회 실행해 모두 통과했다. 기존 저장과 설정의 SHA-256은 작업 전후 같았다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1, 2026-12-15)**　데모 0.1.9 빌드 10의 arm64 Release ZIP을 풀어 임시 서명과 실행 파일을 확인했다. macOS Launch Services와 직접 실행한 앱의 로비가 일치했다. [첫 과제 소개](local/tutorial-lobby-2026-12-14.md#처음-여는-과제), 작업대, 로비 복귀, 기존 진행 상황의 사본으로 이어하기, `--preset wrong --script fix`의 4/6과 6/6 화면을 개발 빌드와 바이트 단위로 대조했다. 원본 진행 상황과 설정 파일의 SHA-256은 교체 전후 동일했다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1, 2026-12-14)**　초기 데모의 압축을 푼 arm64 Release 앱을 macOS Launch Services와 실행 파일 경로에서 각각 무창으로 열었다. [첫 화면](../app/results/demo-2026-12-14/start.png)의 원본 BMP가 일치했다. [캠페인 검사](../app/campaign_test.mm)에서 SDL 포인터·키보드 이벤트로 [튜토리얼 완료](../app/results/demo-2026-12-14/finish.png)까지 진행하고 정렬기 입력만 배선한 저장본을 데모에서 다시 열었다. CTest 18개가 통과했다. 실제 시스템 입력과 스피커 청취는 미확인이다.

## 코드와 기록

- [회로 계산](../core/graph.cpp)과 [판정](../core/judge.cpp)
- [과제 지도](../app/stage_map.cpp), [시작 화면과 과제 예시](../app/intro.cpp)
- [문제별 작업본과 저장](../app/session.cpp), [튜토리얼](../app/tutorial.cpp), [계산 재생](../app/playback.cpp)
- [진행 상태와 다음 작업](../plans/redesign.md#다음-작업), [설계·검증 기록](README.md)
