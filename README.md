# Neuristor · 뉴리스터

![Neuristor와 두 수 중 큰 값을 고르는 회로](docs/design/brand/cover.png)

**직접 만든 회로가 다음 문제의 조각이 됩니다.**

숫자 두 개를 순서대로 내보내는 회로를 만들어 보세요. 회로에 이름을 붙여 보관하면 다음 작업대에서 정렬기 하나로 꺼내 쓸 수 있습니다. 틀리는 입력이 있다면 그 사례만 골라 신호를 한 층씩 재생하고 되감을 수 있습니다.

[작업대 화면](docs/design/brand/workbench.png) · [브랜드 원본과 사용 기준](docs/design/brand/README.md) · [설계와 검증 기록](docs/README.md)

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
