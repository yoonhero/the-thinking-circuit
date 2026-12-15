# The Thinking Circuit

The Thinking Circuit은 macOS용 회로 퍼즐 게임입니다. 덧셈, 뺄셈, ReLU로 두 수를 정렬하는 회로를 만들고, 직접 만든 정렬기를 꺼내 XOR을 풉니다.

![첫 과제에서 단자를 연결하고 통과한 뒤 다음 과제가 열리는 모습](app/results/examples-2026-12-15/start.gif)

## 첫 회로 만들기

1. **튜토리얼 시작**을 누르면 과제 지도가 열립니다. 왼쪽 첫 과제인 **전선 한 가닥**을 누르세요.
2. 숫자가 어디로 가는지 보세요. **다음 입력**을 누르면 다른 예시가 나오고, 왼쪽 화살표로 이전 예시를 볼 수 있습니다. **작업대로**를 누르면 방금 고른 숫자로 시작합니다.
3. 작은 원에서 네모까지 선을 긋고 `Space`로 검사하세요. 통과한 뒤 **다음 과제 선택**을 누르면 지도에 새 길이 열립니다. 잠긴 과제에 잠시 마우스를 올리거나 클릭하면 열리는 조건이 보입니다.
4. **두 칸 정렬기**를 완성하면 **정렬기 저장**을 눌러 회로에 이름을 붙이세요. **XOR**에서 로고의 네 점을 눌러 입력과 출력을 살펴보고, 방금 만든 정렬기를 꺼내 사용하세요.

**이어하기**는 마지막 회로를 엽니다. 기존 풀이를 남기고 다시 시작하려면 시작 화면에서 **과제 지도**를 여세요. 모든 본편 과제에 공통으로 빈 작업본이 있으면 오른쪽 아래에 **처음부터 · 빈 작업본 B**처럼 표시됩니다.

작업대 왼쪽 위의 **작업본 A**에서 지도와 문제별 작업본 A·B·C를 열 수 있습니다. **힌트**로 다음에 연결할 곳을 확인하세요.

**예시**를 열면 작업 중인 회로를 그대로 두고 다른 입력을 살펴볼 수 있습니다. 같은 움직임을 한 번 더 보려면 오른쪽 위 **다시 보기**를 누르세요. 모션 줄이기를 켜면 바로 결과가 보입니다.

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

다섯 문제를 통과하면 지도에 **튜토리얼 완료**가 표시됩니다. 아래로 갈라지는 **문턱과 기울기**와 **세 칸 정렬기**는 선택 연습입니다. 설정에서 효과음을 켜거나 모션을 줄일 수 있습니다.

[첫 배선부터 XOR까지 플레이 영상](app/results/examples-2026-12-15/first-play.mp4) · [과제 지도](app/results/examples-2026-12-15/map.png) · [빼는 순서](app/results/examples-2026-12-15/exchange.gif) · [정렬기 저장과 XOR](app/results/examples-2026-12-15/sorter-xor.mp4)

## 더 읽기

- [빌드와 테스트](docs/development.md) — 회로 코어만 검사하거나 macOS 작업대 전체를 검증하는 방법
- [캠페인 설계](docs/design/campaign.md) — 첫 배선부터 정렬기 재사용까지의 퍼즐 구성
- [문서 색인](docs/README.md) — 게임 디자인, 기술 조사, 구현 및 검증 기록
- [Trace 로고](docs/design/brand/thinking-circuit/type/07.svg) — 두 단어에 들어 있는 네 개의 i로 표현한 XOR 진리표
