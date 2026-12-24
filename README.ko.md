# The Thinking Circuit · 튜토리얼 데모

[Mac 다운로드와 실행 전 안내](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.31-e1.rc1) · [English](README.md) · [조작법](START-HERE.txt) · [공식 사운드트랙](#공식-사운드트랙) · [기존 공개판 빌드 30](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.30)

마지막 문제에는 빼기 기호와 조각 하나가 더 있습니다. 조금 전에 직접 만들고 이름까지 붙여 둔 정렬기입니다.

![빼기와 ReLU 양쪽에서 2가 나옵니다. 더하기의 윗칸이 비어 있습니다.](docs/one-wire-short.png)

더하기에 필요한 수는 2입니다. 지금 2를 꺼낼 수 있는 곳은 두 군데입니다. 3과 1의 자리를 바꿔도 두 곳이 같은 수를 내놓을까요?

## Mac에서 시작하기

사전 배포판 **0.1.22 · 빌드 31 (E1 RC1)**은 macOS 13 이상과 Metal을 지원하는 Apple Silicon 및 Intel Mac용입니다. 압축을 풀고 **The Thinking Circuit Demo.app**을 여세요. 기본 언어는 영어입니다. **Settings → 한국어로 전환**을 누른 뒤 **튜토리얼 시작 → 전선 한 가닥 → 작업대로**를 고르세요. 원과 네모를 잇고 Space를 누르면 모든 입력을 검사합니다.

이 후보는 새 게임으로 시작합니다. 빌드 29와 30의 작업본과 설정은 그대로 남습니다. 이 테스트판은 임시 서명본입니다. Developer ID 서명과 Apple 공증이 없습니다. macOS 27.3에서 명령줄로 실행 정책을 검사했을 때 Gatekeeper가 거부했습니다. 이때는 보안 설정을 그대로 두세요.

## 이번에 확인할 것

정렬기를 검사하고 선 하나를 옮긴 뒤 다시 검사해 보세요. 실행 취소를 누르면 처음 틀린 입력의 값도 돌아오나요? 이번 시험판은 여러 입력을 검사할 때 회로의 계산 순서를 재사용합니다. 한 입력을 미리 볼 때는 기존 방식으로 계산합니다. 수정 전 값이 남아 있다면 [과제와 직전 조작](https://github.com/yoonhero/the-thinking-circuit/issues)을 알려 주세요.

저장 위치는 `~/Library/Application Support/The Thinking Circuit/E1 Review 31/`입니다. 이전 게임은 빌드 30에서 이어갈 수 있습니다.

## 공식 사운드트랙

**The Thinking Circuit — Snap Fit 2**를 기본 음악으로 사용합니다. **설정 → 소리 → 과제에 맞춰 재생**을 선택하면 첫 전선에서 ‘Snap Fit’, ReLU에서 ‘On or Off’, 정렬기에서 ‘Crossbar’, XOR에서 ‘Either Side’가 먼저 들립니다. 배선을 마치고 Space를 누르면 신호음이 주선율 자리를 이어받습니다. 한 곡을 골라 반복할 수도 있습니다.

[과제별 재생 순서](README.md#official-soundtrack) · [악보](film/snap_fit_2/score.py) · [음원 재현 방법](README.md#reproduce-the-music) · [여덟 곡의 체크섬](app/release/soundtrack.sha256)

[이 버전의 소스 빌드와 검사](README.md#build-this-version) · [본 프로젝트](https://github.com/yoonhero/the-thinking-circuit) · [픽셀 쇼케이스](https://github.com/yoonhero/the-thinking-circuit/releases/tag/showcase-v0.1.17-build.20)
