# The Thinking Circuit

The Thinking Circuit은 macOS용 회로 퍼즐 게임입니다. 덧셈, 뺄셈, ReLU로 두 수를 정렬하는 회로를 만들고, 직접 만든 정렬기를 꺼내 XOR을 풉니다.

![두 칸 정렬기에 3과 1을 넣으면 위쪽에 1, 아래쪽에 3이 나온다](app/results/header-2026-12-15/sorter.png)

## 첫 회로 만들기

1. **튜토리얼 시작**을 누르고 로고에서 펼쳐진 네 점을 눌러 보세요. **전선 한 가닥**을 누르면 작업대가 열립니다.
2. 왼쪽의 작은 원에서 오른쪽 네모까지 선을 끌고 `Space`로 검사하세요. **예시**를 열면 작업 중인 배선을 그대로 둔 채 입력을 바꿔 볼 수 있습니다.
3. 틀린 사례에 ×가 표시됩니다. 출력값을 누르고 좌우 방향키로 계산을 한 층씩 되짚어 보세요.
4. **두 칸 정렬기**를 완성하면 회로에 이름을 붙여 저장하세요. 다음 문제인 **XOR**에서 방금 만든 조각을 꺼내 쓸 수 있습니다.

문제마다 작업본 A, B, C가 있습니다. **문제 목록 → 시작 화면**에서 기존 작업을 이어가거나, 공통으로 비어 있는 작업본에 튜토리얼을 새로 시작할 수 있습니다.

## macOS에서 실행하기

현재 개발 중인 버전은 소스에서 빌드합니다. macOS 13 이상을 대상으로 하며 Xcode, Git, CMake 3.24 이상, Python 3, nlohmann_json 3.10 이상이 필요합니다. Homebrew에서는 JSON 라이브러리를 `nlohmann-json`으로 설치할 수 있습니다.

저장소 루트에서 아래 명령을 실행하세요. 처음 구성할 때 SDL3와 SDL3_ttf 소스를 내려받으므로 인터넷 연결이 필요합니다.

```sh
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B app/build -DCMAKE_BUILD_TYPE=Release
cmake --build app/build --parallel 10
app/build/workbench
```

## 튜토리얼 데모

처음부터 플레이하려면 위 구성 단계 후 `cmake --build app/build --target demo --parallel 10`을 실행하고 `app/build/The Thinking Circuit Demo.app`을 여세요. 앱과 같은 폴더에 ZIP도 생성됩니다. 데모는 일반 작업대와 별도로 진행 상황을 저장합니다.

다섯 문제를 통과하면 **튜토리얼 완료**가 표시됩니다. 문제 목록에는 **문턱과 기울기**와 **세 칸 정렬기**도 있습니다. 설정에서 효과음을 켜거나 모션을 줄일 수 있습니다.

[처음 배선하고 힌트 열기](app/results/header-2026-12-15/header.mp4) · [다섯 문제의 검사와 오답 수정](app/results/header-2026-12-15/play.mp4) · [처음부터 XOR까지 플레이한 기록](app/results/verdict-2026-12-15/walk.mp4)

## 더 읽기

- [빌드와 테스트](docs/development.md) — 회로 코어만 검사하거나 macOS 작업대 전체를 검증하는 방법
- [캠페인 설계](docs/design/campaign.md) — 첫 배선부터 정렬기 재사용까지의 퍼즐 구성
- [문서 색인](docs/README.md) — 게임 디자인, 기술 조사, 구현 및 검증 기록
- [Trace 로고](docs/design/brand/thinking-circuit/type/07.svg) — 두 단어에 들어 있는 네 개의 i로 표현한 XOR 진리표
