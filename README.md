# The Thinking Circuit

**직접 만든 회로가 다음 문제의 조각이 됩니다.**

The Thinking Circuit은 숫자가 흐르는 길을 설계하는 macOS용 퍼즐 게임입니다. 처음에는 선 하나로 숫자를 옮깁니다. 덧셈, 뺄셈, ReLU를 조합해 두 수를 정렬하는 회로를 만들고, 그 정렬기를 다시 꺼내 XOR에 도전합니다.

![두 수 정렬 작업대에서 입력 3과 1이 회로를 지나 위쪽에 1, 아래쪽에 3으로 출력되는 모습](docs/design/brand/workbench.png)

## 첫 회로 만들기

1. 왼쪽의 둥근 출력 단자에서 오른쪽의 네모난 입력 단자까지 선을 끕니다.
2. `Space`를 눌러 모든 입력 사례를 검사합니다. 틀린 사례를 고르면 계산을 한 층씩 재생하거나 되감아 값이 달라진 지점을 찾을 수 있습니다.
3. 다른 풀이를 시험하려면 상단에서 작업본을 바꿉니다. 문제마다 세 가지 풀이를 따로 보관할 수 있습니다.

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

첫 신호부터 XOR까지 다섯 문제를 통과하면 **튜토리얼 완료**가 표시됩니다. 문제 목록에서 **뉴런 하나**와 **세 수 정렬**도 연습할 수 있습니다. 효과음은 설정의 소리 메뉴에서 켤 수 있습니다.

## 더 읽기

- [빌드와 테스트](docs/development.md) — 회로 코어만 검사하거나 macOS 작업대 전체를 검증하는 방법
- [캠페인 설계](docs/design/campaign.md) — 첫 배선부터 정렬기 재사용까지의 퍼즐 구성
- [문서 색인](docs/README.md) — 게임 디자인, 기술 조사, 구현 및 검증 기록
- [Trace 로고](docs/design/brand/thinking-circuit/type/07.svg) — 두 단어에 들어 있는 네 개의 i로 표현한 XOR 진리표
