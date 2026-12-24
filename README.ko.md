<picture>
  <source media="(prefers-reduced-motion: reduce)" srcset="docs/media/title.png">
  <img src="docs/media/title.gif" alt="The Thinking Circuit. 빼기 조각에 꽂힌 두 선을 맞바꾸면 1 − 3이 3 − 1로 바뀌고, 답도 −2에서 2가 됩니다." width="100%">
</picture>

<p align="center">
  <a href="#예고편">예고편</a> ·
  <a href="docs/media/README.md#gameplay">플레이&nbsp;영상</a> ·
  <a href="#windows-소스-빌드">Windows 소스 빌드</a> ·
  <a href="#mac에서-시작하기">Mac&nbsp;테스트판</a> ·
  <a href="README.md" lang="en">English</a>
</p>

**The Thinking Circuit** 데모의 마지막 문제에서 쓸 수 있는 조각은 딱 두 개입니다. 하나는 빼기 기호. **다른 하나에는 내가 지은 이름이 적혀 있죠.**

바로 앞 문제에서 만든 정렬기입니다. 작은 수는 위로, 큰 수는 아래로 보내려고 이리저리 선을 옮겨 가며 만든 회로를 이제는 통째로 집어다 쓸 수 있습니다.

이 둘로 **XOR**을 만들 수 있을까요? 두 입력에는 각각 0이나 1이 들어옵니다. 두 값이 다를 때만 1이 나오면 됩니다.

## 마지막 한 가닥

정렬기를 만들기 전에 먼저 두 수 중 큰 쪽을 골라내야 합니다. 가운데 꺾인 조각이 **ReLU**입니다. 양수는 그대로 통과하고 음수는 0이 됩니다.

더하기 기호에 필요한 수는 2입니다. 마침 ReLU 끝에 2가 있네요. 여기서 빈 네모까지 선을 이으면, 나중에 위아래 숫자가 뒤바뀌어도 답이 맞을까요?

![3 − 1의 결과인 2가 ReLU를 지나고, 더하기 조각에는 1이 들어오는 선과 비어 있는 네모가 보입니다.](app/results/release-0.1.17/try-ko.png)

<details>
<summary><strong>(1, 3) 보기</strong></summary>

이번에는 1에서 3을 빼니 −2가 나옵니다. ReLU를 지나면 0이 되죠. 아래쪽 선에는 이미 3이 흐르고 있으니, 아까 그 자리에 선을 꽂으면 3 + 0이 됩니다.

![입력을 뒤집은 작업대. ReLU가 −2를 0으로 바꾸고, 더하기 조각 위에는 3 + □ = 3이 표시됩니다.](app/results/release-0.1.17/changed-ko.png)

</details>

작업대에서 **동그라미**를 잡고 **네모**까지 선을 끕니다. <kbd>Space</kbd>를 누르면 모든 입력을 한꺼번에 검사합니다. 틀린 사례를 골라 **계산 보기**를 열고 <kbd>←</kbd>와 <kbd>→</kbd>로 한 단계씩 오가며 어느 선에서 값이 달라졌는지 살펴보세요.

전선 한 가닥으로 시작해 XOR까지 다섯 문제를 풉니다. [과제 지도](app/results/release-0.1.17/map-ko.png) 아래쪽의 연습 문제 두 개는 원할 때 풀면 됩니다. 문제마다 세 가지 풀이를 따로 보관할 수 있습니다. 왼쪽 위 집 아이콘을 누르면 현재 회로를 저장하고 시작 화면으로 돌아갑니다. **이어하기**를 누르면 마지막으로 보던 입력까지 그대로 열립니다. [조작 영상 · 9초 MP4](app/results/release-0.1.17/navigation-ko.mp4?raw=1)

## 예고편

처음 들리는 네 음을 기억해 보세요. 16초에 정렬기가 이 음들을 두 개씩 짝지어 낮은 음부터 다시 연주합니다.

https://github.com/user-attachments/assets/2af16a62-0262-4786-8c1e-fe8db3d8d4f8

[예고편&nbsp;·&nbsp;32초&nbsp;MP4](docs/media/trailer.mp4?raw=1) · [플레이&nbsp;·&nbsp;46초](docs/media/README.md#gameplay) · [세로판&nbsp;·&nbsp;10초](docs/media/README.md#one-move)

## Windows 소스 빌드

현재 공개 릴리스에 Windows 실행 파일은 없습니다. GitHub의 **Code → Download ZIP**으로 소스를 받아 압축을 푸세요. [MSYS2 UCRT64에서 빌드 도구를 준비](docs/development.md#소스-빌드)한 뒤 `app`과 `core`가 보이는 폴더에서 실행합니다. 처음 구성할 때 라이브러리와 글꼴을 내려받습니다.

```sh
cmake -S app -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --target demo --parallel 4
```

빌드가 끝나면 `build-win/`의 `The-Thinking-Circuit-Windows-x64.zip`을 모두 풀고 `art` 폴더 옆의 **The Thinking Circuit Demo.exe**를 여세요. **Settings**의 **Language** 항목에서 **한국어로 전환**을 누른 뒤 **튜토리얼 시작 → 전선 한 가닥 → 작업대로**를 선택합니다.

Ctrl + Z로 편집을 취소하고 Ctrl + G로 다음 문제에서도 쓸 회로를 보관함에 넣습니다. 진행 기록과 설정은 `%APPDATA%\The Thinking Circuit\Demo`에 저장됩니다. [Windows 플레이 화면](app/results/windows-0.1.17/sort-ko.png) · [Mac과 Windows 사이에 저장본 옮기기](docs/development.md#저장본-옮기기)

Windows 실행 파일은 서명하지 않았습니다. Linux에서 교차 빌드하고 Wine 10에서 실행했으며 Windows 실기기 빌드와 동작은 아직 확인하지 못했습니다. [빌드와 조작법](docs/development.md#windows-x64-데모) · [이식 조사와 검증 기록](docs/research/windows-port.md)

## Mac에서 시작하기

- [**튜토리얼 데모 · 빌드 30** · Apple Silicon과 Intel](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.30) — 전선 한 가닥부터 시작해 직접 만든 정렬기로 XOR을 풀어 보세요. 과제에 따라 **Snap Fit 2**의 여덟 곡이 흐릅니다.
- [**별도 시험판 · E1 빌드 31 RC1**](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.31-e1.rc1) — 같은 회로를 여러 입력으로 반복 검사하는 속도를 개선했습니다. 빌드 29·30의 작업본은 그대로 두고 새로 시작합니다.
- [**픽셀 쇼케이스** · Apple Silicon](https://github.com/yoonhero/the-thinking-circuit/releases/tag/showcase-v0.1.17-build.20) — H와 8에서 가운데 한 칸을 지우면 무엇이 달라질까요?

빌드 30은 빌드 29의 작업본과 소리 설정을 이어 씁니다. 쇼케이스는 진행 상황을 따로 저장합니다. 세 Mac 테스트판 모두 임시 서명본으로 Apple 공증이 없습니다. macOS 27.3 명령줄 검사에서 Gatekeeper가 빌드 30과 31 RC1을 모두 거부했습니다. 보안 설정을 그대로 두세요. [공식 음악이 포함된 태그에서 직접 빌드하기](https://github.com/yoonhero/the-thinking-circuit/blob/demo-v0.1.22-build.30/README.md#build-this-version)

### 기본 브랜치에서 빌드하기

Metal을 지원하는 macOS 13 이상 환경에 Xcode, Git, Python 3, CMake 3.24 이상이 필요합니다. 처음 구성할 때 CMake가 SDL3와 SDL3_ttf를 내려받습니다. nlohmann_json 3.10 이상이 설치돼 있으면 사용하고, 없으면 3.11.3을 내려받습니다. Homebrew에서는 `brew install cmake nlohmann-json`으로 두 패키지를 미리 설치할 수 있습니다.

```sh
git clone https://github.com/yoonhero/the-thinking-circuit.git
cd the-thinking-circuit
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B app/build -DCMAKE_BUILD_TYPE=Release
cmake --build app/build --target demo --parallel 8
```

`app/build/`에서 **The Thinking Circuit Demo.app**을 여세요. [**Settings → Language → 한국어로 전환**](app/results/release-0.1.17/settings-en.png)을 누르고 **튜토리얼 시작 → 전선 한 가닥 → 작업대로** 순서로 들어가세요. 저장 위치는 `~/Library/Application Support/The Thinking Circuit/Demo/`입니다.

[빌드와 테스트](docs/development.md) · [영상과 음악 소스](film/README.md) · [설계와 실험 기록](docs/README.md)
