# 사용자 데스크톱을 점유하지 않는 작업대 검사

## 실행

저장소 루트에서 다음 명령을 실행한다. 기존 macOS 빌드 환경과 Metal 장치를 사용한다.

```sh
cmake --build app/build -j 8
ctest --test-dir app/build --output-on-failure
```

작업대 재생만 다시 돌릴 때는 `ctest --test-dir app/build -R '^offscreen_test$' -V`를 쓴다. 화면을 직접 비교하려면 아래 명령으로 BMP와 범위 PNG를 만든다. 출력 폴더는 호출자가 정한다.

```sh
app/build/workbench --preset wrong --script fix --shots '0:/tmp/g0.bmp,1:/tmp/g1.bmp,4:/tmp/g4.bmp' --crop-png /tmp/nn-crop.png
```

**[문서·소스]** 인자 없는 실행은 게임을 연다. 인자가 있는 실행은 기본적으로 창 없이 끝난다. 예를 들어 `--preset right --check`는 판정을 출력하고, `--headless`는 빈 작업대 한 프레임을 그린다. 사용자가 직접 창에서 프리셋을 열거나 표시 지연을 측정할 때만 `--interactive`를 지정한다. 자동 캡처와 `--interactive`를 함께 지정하거나, 자동 모드에서 표시 시각 CSV를 요청하면 창을 열기 전에 오류로 종료한다. 자동 모드는 기본 사용자 세션을 읽거나 쓰지 않는다. 명시한 `--state-dir`는 읽기 전용 입력이다.

## 검증 경로

| 확인할 질문 | 실행 방법과 증거 |
| --- | --- |
| 조작이 실제 게임 규칙을 거치는가? | **[문서·소스]** SDL 이벤트 서브시스템만 초기화한다. 클릭·드래그·키 입력을 프로세스 내부 큐에 넣고 실게임과 같은 이벤트 처리 함수에 전달한다. 오답 검사 → 선 선택 → 사례 왕복 → 부품 삭제 → 재연결 → 재검사를 통과해야 한다. [입력 처리](../../app/input.cpp) · [재생 시나리오](../../app/replay.mm) |
| 게임 렌더와 PNG가 맞는가? | **[문서·소스]** 작업대의 Metal 셰이더·게이트 아트·글꼴·블러·크롭 코드를 그대로 사용한다. 화면 대신 고정 1440×900pt, 2배율의 GPU 텍스처에 그린다. 카메라 버튼을 누르고 배선과 격자가 있는 400×210pt 범위를 그린 뒤 저장을 누른다. PNG의 모든 픽셀을 통과 프레임의 같은 좌표와 비교한다. [사례 5 화면](../../app/results/offscreen/case-5.png) · [검증한 범위 PNG](../../app/results/offscreen/board-crop.png) |
| 시스템 파란 링과 편집 스타일이 되살아났는가? | **[문서·소스]** 창에 붙이지 않은 AppKit 뷰에 실제 설정 패널과 상수 필드를 만든다. 설정 버튼 네 개의 시스템 링 설정, 0.55·1·1.8배 상수 필드의 컨트롤·셀 링, 베젤, 배경, 중앙 정렬, 글자 크기와 `−12.5` 값을 검사한다. 키보드 초점이 실제 이동할 때 보이는 잉크 윤곽은 전용 GUI 세션에서 확인한다. [회귀 검사](../../app/offscreen_test.mm) |
| 사용자가 계속 일할 수 있는가? | **[문서·소스]** CTest는 앱 테스트에 존재하지 않는 SDL 비디오 드라이버를 지정한다. 재생기는 각 프레임에서 SDL 비디오 비활성·AppKit 창 0개·자기 프로세스 비활성을 확인한다. 부모 테스트는 macOS 활성화 알림 중 해당 자식 PID가 전면에 오면 실패한다. 사용자가 다른 앱으로 전환하는 것은 허용한다. 테스트별 임시 폴더는 성공 시 지우고 실패 시 경로를 출력한다. |

**실측(M3 Pro / macOS 27.2, 2026-11-26)** Release 빌드 `c52b4dc22b5c`에서 CTest 6/6, 새 오프스크린 검사 연속 5회 통과. 창 0개, 작업대 전면 전환 관찰 0회. 사례 5에서 4/6, 선택선 값 0 → 4 → 0, 수정 후 선 9개로 6/6. 범위 PNG 800×420의 336,000픽셀이 일치했다. [검사 코드](../../app/offscreen_test.mm)

**2026-11-27 추가 · [문서·소스]** `composer_test`는 실제 저장 작업면의 AppKit 입력·선택 액션과 디스크 저장을 연결한다. 백그라운드 전용 프로세스에서 표시된 창·키 창·전면 활성화가 없는지 검사한다. `--shots` 실행에서는 분리된 뷰를 래스터화하고 저장된 회로를 제품의 무창 Metal CLI로 다시 그린다. CTest 7/7 통과. [실행 결과와 화면](../../plans/first-playable.md#회로-이름과-단자-직접-편집)

## 도구 선택과 실제 OS 입력

**2026-11-30 추가 · [문서·소스]** `ctest --test-dir app/build -R '^focus_test$' --output-on-failure`는 상수·검색·이름·단자의 Tab/Shift+Tab과 조합 중 명령 위임을 검사한다. 실제 공유 field editor와 firstResponder를 확인하기 위해 **화면에 표시하지 않는 NSWindow 객체**를 사용한다. `orderFront`, `makeKeyWindow`, 앱 활성화, 시스템 입력을 호출하지 않는다. 실행 시작·종료에 비표시·비키 창·프로세스 비활성을 확인하고, 실행 중 활성화 알림도 감시한다. 재생기의 창 0개 조건과 이 테스트의 비표시 창 조건은 구분한다. 합성 입력을 제품 핸들러에 전달하는 검사이며 실제 두벌식·OS 키 입력 검사를 대신하지 않는다. 전체 CTest 16/16 통과. [후속 결과와 제품 화면](native-ux-acceptance-2026-11-27.md#2026-11-30-후속-필드-이동과-진행-중-편집-보호)

- **[문서·소스]** SDL 프로젝트도 이벤트 큐에 테스트 이벤트를 넣어 검증한다. 게임의 클릭·키 회귀에 같은 방식을 적용했다. SDL이 제공하는 오프스크린 비디오 드라이버의 자동 프레임 저장은 소프트웨어 렌더링용이다. 이 게임은 Apple의 Metal 오프스크린 렌더 패스 예제처럼 출력 텍스처를 직접 지정한다. [SDL 이벤트 테스트](https://github.com/libsdl-org/SDL/blob/main/test/testautomation_events.c) · [SDL 프레임 저장 조건](https://wiki.libsdl.org/SDL3/SDL_HINT_VIDEO_OFFSCREEN_SAVE_FRAMES) · [Apple Metal 예제](https://developer.apple.com/documentation/metal/customizing-render-pass-setup)
- **[설계자 해석]** 한글 IME, 네이티브 파일 선택창의 확정·취소, 실제 Tab 이동은 독립된 macOS GUI 세션 대상이다. XCUITest의 일반 앱 실행은 앱을 전면에 둔다. 별도 Mac이나 Tart 게스트에서 입력을 보내고 결과 파일을 회수하는 구조가 맞다. 이번 실행 범위는 로컬 무창 검사이며 게스트의 Metal 지원과 GUI E2E는 미검증이다. [Apple의 앱 실행 상태](https://developer.apple.com/documentation/xcuiautomation/xcuiapplication/state-swift.property) · [Tart의 macOS 게스트와 SSH](https://tart.run/quick-start/)
- **[설계자 해석]** S1 입력→표시 지연에는 물리 디스플레이의 표시 시각이 필요하다. 전용 실기기에서 측정하며 오프스크린 GPU 완료 시각을 S1 값으로 기록하지 않는다.
