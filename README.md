# The Thinking Circuit

![The Thinking Circuit · Trace](docs/design/brand/thinking-circuit/type/07.svg)

**직접 만든 회로가 다음 문제의 조각이 됩니다.**

숫자 두 개를 순서대로 내보내는 회로를 만들어 보세요. 회로에 이름을 붙여 보관하면 다음 작업대에서 정렬기 하나로 꺼내 쓸 수 있습니다. 틀리는 입력이 있다면 그 사례만 골라 신호를 한 층씩 재생하고 되감을 수 있습니다.

[작업대 화면](docs/design/brand/workbench.png) · [브랜드 원본과 사용 기준](docs/design/brand/thinking-circuit/type/README.md) · [설계와 검증 기록](docs/README.md)

## Codex Cloud에서 이어가기

2026-12-14 · **[문서·소스]** 사용자가 [07 Trace](docs/design/brand/thinking-circuit/type/07.svg)를 선택했다. 가로로 쓴 The와 배선 모양의 g와 t, i의 점으로 만든 XOR 배열 ○ ● / ● ○를 유지한다. 02와의 혼합안은 선택하지 않았다.

- 네이티브 앱에는 아직 Neuristor가 남아 있다. 다음 작업은 `app/art`와 `app/scripts/render_brand.sh`, `app/workbench.cpp`, `app/platform.mm`, `app/gate_art_test.mm`에서 표지·아이콘·표시명과 검증을 함께 점검하는 것이다. 작업대 헤더에 로고를 추가하지 않는다. 저장 경로를 유지한다. 출시 전 서체 사용권 확인이 남아 있다.
- [AGENTS.md](AGENTS.md)와 [설계 결정](plans/redesign.md)을 먼저 읽는다. 과거 MVP 백업과 로컬 빌드는 저장소에 포함되지 않는다. Linux에서는 아래 코어 테스트를 실행한다. SDL3·Metal·AppKit 통합 검증은 macOS에서 진행한다.

```sh
cmake -S core -B /tmp/ttc-core-check -DCMAKE_BUILD_TYPE=Debug
cmake --build /tmp/ttc-core-check
ctest --test-dir /tmp/ttc-core-check --output-on-failure
```

## macOS에서 실행


Xcode, CMake, Python 3, nlohmann-json이 필요합니다. 첫 구성 시 CMake가 SDL3와 SDL3_ttf 소스를 내려받습니다.

```sh
cmake -S app -B app/build -DCMAKE_BUILD_TYPE=Release
cmake --build app/build -j 10
app/build/workbench
```

회로를 그림으로 저장할 때는 창 상단의 캡처 버튼을 이용하세요. 문제 번호와 작업본을 누르면 다른 작업본을 선택할 수 있습니다.

## 검증

```sh
ctest --test-dir app/build --output-on-failure
```

게임 코드는 [app](app), 회로 평가와 판정은 [core](core)에 있습니다. 기존 설계 자료와 로컬 저장 폴더에는 개발명 NN Complete가 남아 있습니다.
