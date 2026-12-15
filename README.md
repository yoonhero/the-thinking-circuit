# The Thinking Circuit

The Thinking Circuit은 macOS용 회로 퍼즐 게임입니다. 덧셈, 뺄셈, ReLU로 두 수를 정렬하는 회로를 만들고, 직접 만든 정렬기를 꺼내 XOR을 풉니다.

![두 칸 정렬기의 예시를 보고 작업대로 돌아오는 모습](app/results/intro-2026-12-15/preview.gif)

## 첫 회로 만들기

1. **튜토리얼 시작**을 누르면 로고의 네 점이 XOR 표로 펼쳐집니다. 한 칸을 골라 보고 **전선 한 가닥**을 여세요.
2. 처음 여는 문제에서는 숫자가 입력에서 출력까지 움직입니다. **다른 입력**으로 값을 바꿔 보거나 **작업대로**를 눌러 바로 시작하세요.
3. 작은 원에서 네모까지 선을 긋고 `Space`로 검사하세요. ×가 뜨면 출력값을 눌러 좌우 방향키로 계산을 한 층씩 되짚을 수 있습니다.
4. **두 칸 정렬기**를 완성하면 회로에 이름을 붙여 저장하세요. 다음 문제인 **XOR**에서 방금 만든 조각을 꺼내 쓸 수 있습니다.

작업대 왼쪽 위의 **작업본 A**를 누르면 문제 목록과 작업본 A, B, C가 열립니다. 작업을 이어갈 때는 곧바로 회로가 보입니다. **예시**로 과제를 다시 보고, **힌트**로 다음에 연결할 곳을 확인할 수 있습니다.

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

다섯 문제를 통과하면 문제 목록에 **튜토리얼 완료**가 표시됩니다. **문턱과 기울기**와 **세 칸 정렬기**도 풀어 볼 수 있습니다. 설정에서 효과음을 켜거나 모션을 줄일 수 있습니다.

[첫 배선과 검사](app/results/intro-2026-12-15/first-wire.mp4) · [두 칸 정렬기의 예시와 힌트](app/results/intro-2026-12-15/first-visit.mp4) · [완성한 정렬기](app/results/intro-2026-12-15/sorter.png)

## 더 읽기

- [빌드와 테스트](docs/development.md) — 회로 코어만 검사하거나 macOS 작업대 전체를 검증하는 방법
- [캠페인 설계](docs/design/campaign.md) — 첫 배선부터 정렬기 재사용까지의 퍼즐 구성
- [문서 색인](docs/README.md) — 게임 디자인, 기술 조사, 구현 및 검증 기록
- [Trace 로고](docs/design/brand/thinking-circuit/type/07.svg) — 두 단어에 들어 있는 네 개의 i로 표현한 XOR 진리표
