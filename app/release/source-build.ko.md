# The Thinking Circuit Demo · macOS와 Windows 개발용 소스

이 폴더에는 게임 코드와 아트, 테스트가 들어 있습니다. 앱을 직접 빌드하고 검토할 개발자용입니다. 제삼자 라이브러리는 포함하지 않습니다.

## Windows x64

MSYS2 UCRT64에서 64비트 GCC, CMake 3.24 이상, Ninja, Git, Python 3을 준비하세요. `app`을 소스 폴더로, `build-win`을 빌드 폴더로 지정하고 Ninja와 Release 구성으로 `demo` 대상을 빌드하세요. 첫 구성에서 필요한 라이브러리와 글꼴을 내려받습니다. `build-win/The-Thinking-Circuit-Windows-x64.zip`을 모두 풀어 EXE를 실행하세요. `art` 폴더가 같은 위치에 있어야 합니다. 저장 위치는 `%APPDATA%\The Thinking Circuit\Demo`입니다.

MSYS2 UCRT64 셸에서 이 파일이 있는 폴더를 엽니다. 아래는 Windows가 대상인 빌드 순서입니다. Linux 교차 빌드에서 검사했고 Windows 실기기에서 직접 빌드하는 과정은 미확인입니다.

```sh
cmake -S app -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --parallel 4
ctest --test-dir build-win --output-on-failure
cmake --build build-win --target demo
```

Linux에서 빌드하려면 MinGW-w64의 x86-64 POSIX 스레드용 GCC와 windres를 준비하고 첫 명령에 `-DCMAKE_TOOLCHAIN_FILE="$PWD/app/windows/mingw-x64.cmake"`를 추가합니다. Windows 실행 파일 검사에는 Wine이 필요합니다.

## macOS 빌드

Xcode와 macOS SDK, Git, CMake 3.24 이상, Python 3, nlohmann_json 3.10 이상이 필요합니다. Homebrew의 JSON 패키지 이름은 `nlohmann-json`입니다. 처음 구성할 때 CMake가 GitHub에서 SDL3 3.4.20과 SDL3_ttf 3.2.2 및 해당 글꼴 라이브러리 소스를 받습니다.

압축을 푼 뒤 이 파일이 있는 폴더에서 실행하세요.

```sh
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target demo --parallel 8
```

`build/The Thinking Circuit Demo.app`을 열어 **Start tutorial → One Wire → Build circuit**를 선택합니다. 시작 화면의 **Settings → Language → 한국어로 전환**에서 한국어를 선택할 수 있습니다. 작은 원에서 네모까지 선을 끌고 Space로 검사하세요. 진행 상황은 같은 계정에서 이전에 플레이한 데모와 공유됩니다. 일반 개발 작업대와는 별도로 보관됩니다.

## macOS 회귀 검사

```sh
cmake --build build --parallel 8
ctest --test-dir build --output-on-failure -j 3
```

무창 검사는 개인 진행 기록을 사용하지 않습니다. 이 빌드는 해당 Mac에서 개발과 검증에 쓰는 임시 서명본입니다. 다른 사람에게 배포하려면 Developer ID 서명과 Apple 공증이 별도로 필요합니다.
