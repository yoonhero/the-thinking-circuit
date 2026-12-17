# The Thinking Circuit Demo · macOS와 Windows 개발용 소스

개발용 ZIP에는 게임 코드와 아트, 테스트가 들어 있습니다. 압축을 풀고 `app`과 `core`가 보이는 폴더에서 아래 명령을 실행하세요. 처음 구성할 때 GitHub에서 외부 라이브러리를 내려받습니다. 두 플랫폼 모두 nlohmann_json 3.10 이상이 설치돼 있으면 사용하고, 없으면 3.11.3을 받습니다.

## Windows x64

MSYS2 UCRT64에서 64비트 GCC와 windres, CMake 3.24 이상, Ninja, Git, Python 3을 준비하세요. [필요한 패키지 목록](https://github.com/yoonhero/the-thinking-circuit/blob/main/docs/development.md#소스-빌드)에서 설치 방법을 확인할 수 있습니다. 아래는 UCRT64 셸에서의 빌드 순서입니다.

```sh
cmake -S app -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --parallel 4
ctest --test-dir build-win --output-on-failure
cmake --build build-win --target demo
```

`build-win/The-Thinking-Circuit-Windows-x64.zip`을 모두 풀고 `art` 폴더 옆의 **The Thinking Circuit Demo.exe**를 여세요. 실행 파일은 서명하지 않았습니다. 조작법은 동봉된 `Play.txt`에 있고 저장 위치는 `%APPDATA%\The Thinking Circuit\Demo`입니다.

Linux에서 교차 빌드하려면 MinGW-w64의 x86-64 POSIX 스레드용 GCC와 windres를 준비하고 첫 명령에 `-DCMAKE_TOOLCHAIN_FILE="$PWD/app/windows/mingw-x64.cmake"`를 추가하세요. Wine이 없으면 `ctest`를 건너뛰세요. ZIP은 생성되지만 EXE 실행 검사는 생략됩니다. Linux에서 교차 빌드한 뒤 Wine 10에서 검사했습니다. Windows 실기기 빌드는 미확인입니다.

## macOS 빌드

Metal을 지원하는 macOS 13 이상, Xcode와 macOS SDK, Git, CMake 3.24 이상, Python 3이 필요합니다.

```sh
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target demo --parallel 8
```

`build/The Thinking Circuit Demo.app`을 열어 **Start tutorial → One Wire → Build circuit**를 선택합니다. 시작 화면의 **Settings → Language → 한국어로 전환**에서 한국어를 선택할 수 있습니다. 작은 원에서 네모까지 선을 끌고 Space로 검사하세요. 데모의 저장 위치는 `~/Library/Application Support/The Thinking Circuit/Demo/`입니다.

## macOS 회귀 검사

```sh
cmake --build build --parallel 8
ctest --test-dir build --output-on-failure -j 3
```

무창 검사는 개인 진행 기록을 사용하지 않습니다. 이 빌드는 해당 Mac에서 개발과 검증에 쓰는 임시 서명본입니다. 다른 사람에게 배포하려면 Developer ID 서명과 Apple 공증이 별도로 필요합니다.

## 기존 진행 기록이 있다면

같은 계정에서 데모를 다시 빌드해도 이전 데모의 저장 폴더를 사용합니다. 다른 컴퓨터로 옮기기 전에는 양쪽 게임을 종료하고 대상 폴더를 백업하세요. 작업본과 보관함은 `campaign.json`, 언어와 음량은 `settings.json`에 들어 있습니다. [저장 위치와 복사 순서](https://github.com/yoonhero/the-thinking-circuit/blob/main/docs/development.md#저장본-옮기기)
