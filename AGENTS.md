# NN Complete 작업 지침

## 프로젝트 목적

NN Complete는 Steam(첫 출시 macOS)에 낼 신경망 회로 퍼즐 게임이다. 플레이어는 작은 연산 조각으로 회로를 만들고, 만든 회로에 이름을 붙여 다시 쓰며, 회로·데이터·보상을 바꿔 학습 결과를 예측하고 검증한다. 주 플레이어는 딥러닝을 배우는 대학원생, AI 연구자, 회로·프로그래밍 퍼즐을 즐기는 사람이다.

현재는 승인된 [첫 플레이어블 계획](plans/first-playable.md)에 따라 SDL3·Metal 작업대를 구현·검증하는 단계다. 원래 요청은 [`REDESIGN_PROMPT.md`](REDESIGN_PROMPT.md)에 있다.

## 세션 시작 순서

1. 이 파일을 읽는다.
2. [`docs/README.md`](docs/README.md)에서 기존 자료가 답한 질문과 열린 질문을 확인한다.
3. 열린 질문에 해당하는 로컬 자료를 먼저 읽는다. 이전 MVP는 `~/Downloads/nn-complete/`, 원본 백업은 `~/Downloads/NN_Complete_MVP_Build.zip`이다. 둘 다 읽기 전용이다. ZIP을 대조할 때는 `/tmp/nnc-zip/`에 풀어서 본다.
4. 로컬 자료로 답이 없을 때만 외부 조사를 한다.
5. [`plans/redesign.md`](plans/redesign.md)의 "진행 상태"와 "다음 작업"에서 이어서 시작한다.

## 문서 위치

| 위치 | 내용 |
| --- | --- |
| `docs/README.md` | 문서 색인, 질문 목록과 상태 |
| `docs/local/` | 이전 MVP 감사 |
| `docs/research/` | 게임·디자인 레퍼런스, 신경망 역사, 기술 선택 근거 |
| `docs/design/` | 캠페인과 퍼즐, 강화학습·실험, 화면·아트, 스케치 |
| `plans/redesign.md` | 재설계 제안, 결정 기록, 진행 상태 |
| `plans/first-playable.md` | 첫 플레이어블 실행 계획과 완료 조건 |

## 기본 게이트와 UI 기준 (ver0.1 + 2026-11-26 후속 적용 명세)

- 기본 게이트 디자인은 [`docs/design/gate-redesign/README.md`](docs/design/gate-redesign/README.md)로 확정한다. 산술은 `arithmetic.png`, 비선형은 `nonlinear-flow.png`를 따른다. `docs/design/gates/`와 이전 `nonlinear*.png` 변형은 탐색 기록이며 현행 구현 기준이 아니다.
- 검은 연산 기호 자체가 몸체다. 상수 창은 몸체 안에 넣는다. □ 입력·동심원 출력, 회색 내부 윤곽과 끝 각인을 공유한다. 큰 상자형 노드로 바꾸지 않는다.
- 상태는 간단히 표시한다: ReLU는 활성선 하나, 제곱은 점 하나, 최댓값은 선택된 경로. 화살표·상태 배지·보조 그래프를 겹치지 않는다.
- ReLU 몸체와 활성선은 [`relu-geometry.svg`](docs/design/gate-redesign/relu-geometry.svg)의 같은 기준 경로를 공유한다. 꺾임·각도·양끝 여백·확대 변환을 따로 맞추지 않는다.
- 최신 후속 UI/UX의 실제 게임 적용 기준은 [`2026-11-26 네이티브 적용 명세`](docs/design/ui/native-2026-11-26/README.md)다. 같은 폴더의 `motion.md`, `acceptance.md`, `reference-map.md`, 고정 실행 원본을 함께 읽는다. 바뀐 행동은 이 명세가 [`UI ver0.1`](docs/design/ui/ver0.1/README.md)과 이전 후속 제안보다 우선한다. 바꾸지 않은 기본 게이트·자유 배선·검사 규칙은 계승한다. **현재 기본 흐름은 조립 → 검사 → 반례 확인 → 수정이다. 예상값 입력·예측 대기·강제 신호 가림은 후속 디버깅 확장으로 미루며 현재 화면에 넣지 않는다.**
- 최신 결정: 이름·라벨은 해당 위치에서 직접 입력, 단자에서 모양·색 선택, 저장 화면의 중복 `내부 편집`과 별도 캡처 툴바 제거, 독 집기 중 접힘·취소 시 복원, 두 겹 집기 그림자, 회로 좌표를 따르는 격자, 부분 저장·명시적 수정본 적용. 현재 산술 외형은 선정 원화 비율을 따르고, 기본 게이트는 1.4배, 새 퍼즐 시작 배율은 1.35다. 상수 세 글자는 Menlo 16pt로 표시하고, 편집 필드는 최소 90×27이다. [실제 게이트와 검증](docs/design/gate-redesign/implementation-handoff.md#선정-원화와-시작-배율)
- 상태·제한은 아이콘과 조각 재고·선 눈금으로 표현한다. 상시 설명 줄·숫자 제한표를 두지 않는다. 조각은 열린 트레이에서 직접 집어 놓으며, 정확한 설명과 수치는 hover·초점·선택 때만 보여준다. 디자인 프로토타입의 확인을 네이티브 게임 구현 완료로 취급하지 않는다.
- 현재 UI 대상은 데스크톱 마우스·키보드다. 모바일 대응은 고려하지 않는다(사용자 후속 수정 · 2026-11-25).
- 2026-11-26 사용자 검토·승인으로 `ver0.1` 확정. `docs/design/ui/ver0.1/`은 보존하며 이후 UX 변경은 작업본과 실제 게임 코드에서 진행한다. UI 버전 확정을 다시 기다리지 않는다. 네이티브 이식 완료 여부는 별도로 검증한다.
- 확정 구조: 상단은 캡처·전체화면·설정, 블록 오른쪽 위는 닫기 동작, 저장 회로는 새로 만든 접이식 플로팅 독에서 끌어 놓기. 설정은 전체 화면의 세로 메뉴이며 마인크래프트의 탐색 구조만 참고하고 본래 종이·잉크 테마와 은은한 반투명을 쓴다. 이전 독 디자인을 재사용하지 않는다.
- 배선은 자유각 기본, Shift로 가로·세로 제한, 연결 중 클릭으로 경유점을 만든다. 선에는 삭제 버튼을 두지 않는다. 조사 근거는 [`docs/research/wire-editing-ux.md`](docs/research/wire-editing-ux.md), 확정 조작은 ver0.1 명세를 따른다.
- **다음 단계는 다양한 UX 요소를 추가·검증하는 것이다(사용자 지정 · 2026-11-26).** 기본 UI를 실제 게임에 적용하고, ver0.1 §11의 후속 후보를 실제 사용 근거에 따라 작은 단위로 발전시킨다. 후보 전체를 확정 출시 범위로 취급하지 않는다. 개발 대화 전달문은 [`opus-5.5-handoff.md`](docs/design/ui/opus-5.5-handoff.md)에 있다.
- `docs/design/ui/native-2026-11-26/`는 이번 인수 시점의 고정 비교 자료다. 이후 구현으로 덮어쓰지 않는다. 새 숫자 UI 버전 부여나 네이티브 이식 완료를 뜻하지 않는다.

## 개발 원칙 (이전 MVP에서 계승)

모든 변경에서 군더더기를 걷어내는 사람처럼 행동한다.

1. 수정하기 전에 기존 코드 경로를 이해한다.
2. 이 변경이 없애는 실제 복잡성, 또는 더하는 구체적 능력을 밝힌다.
3. 추상화보다 삭제, 통합, 직접적인 코드를 택한다.
4. 핵심이 한눈에 보일 만큼 diff를 작게 유지한다.
5. 동작이 바뀌면 회귀 테스트를 더한다.
6. 성능을 주장하면 벤치마크를 더한다.
7. 코드를 짧게, 예쁘게, 추상적으로만 만들고 개념의 복잡성은 줄이지 않는 변경은 거절한다.
8. 변경을 한 문단으로 설명하지 못하면 멈추고 다시 평가한다.

## 문서 규칙

- 관찰마다 출처 유형을 붙인다: **[직접 플레이]**, **[영상 관찰]**, **[타인 평가]**, **[설계자 해석]**. 문서·소스에서 확인한 사실은 **[문서·소스]**로 쓴다. 직접 확인한 영상 장면에는 타임스탬프를 붙인다. 접근하지 못한 장면은 "미확인", 사용자 플레이가 필요한 항목은 "사용자 확인 필요"로 남긴다.
- 수치에는 **목표** 또는 **실측(Mac 기종 / macOS 버전)** 라벨을 붙인다.
- 원문의 쪽·절·그림을 확인하지 못했으면 "미확인"이라고 적는다. 표현 가능성("이 회로가 이 함수를 나타낼 수 있다")과 학습 가능성("학습이 이 해를 찾았다")은 따로 적는다.
- 이전 MVP의 사례별 정답·전체 통과 피드백은 문서·도면·소스로 확인했다. `/play/puzzles` 이후 마일스톤의 브라우저 실행은 미검증이다(근거: [`docs/local/mvp-audit.md`](docs/local/mvp-audit.md)).
- 주요 결정을 내리거나 근거가 바뀌면 해당 `plans/` 문서의 진행 상태와 결정 기록에 날짜, 변경 내용, 이유를 적는다.
- 새 문서를 만들면 `docs/README.md` 색인에 추가한다.

## 빌드·검증 명령

실제로 실행해 확인한 명령만 적는다. 2026-11-26 스파이크·코어, 2026-11-27 작업대 통합 검사, 2026-11-30 계측·필드 초점 회귀. M3 Pro / macOS 27.2, Xcode 26.2, CMake 4.2.3.

```sh
python3 docs/design/scripts/corridor_q.py          # 복도 퍼즐 기준값과 궤적
cmake -S spike -B spike/build -DCMAKE_BUILD_TYPE=Release   # 첫 실행은 SDL 소스 내려받기로 약 3분
cmake --build spike/build -j 10
spike/build/ime_name --selftest                    # 한글 입력 처리 규칙 (OS IME는 거치지 않음)
spike/build/present_latency --auto 10 --drawables 2  # Metal 표시 간격·지연 (창이 가려지면 표시 기록이 빔)
cmake -S core -B core/build -DCMAKE_BUILD_TYPE=Debug && cmake --build core/build
ctest --test-dir core/build --output-on-failure    # 코어 단위 테스트: graph_test, judge_test (UBSan. ASan은 이 Mac에서 시작 중 멈춤)
cmake -S core -B core/build-rel -DCMAKE_BUILD_TYPE=Release && cmake --build core/build-rel --target judge_bench && core/build-rel/judge_bench   # 전체 검사 벤치마크
cmake -S app -B app/build -DCMAKE_BUILD_TYPE=Release && cmake --build app/build -j 10
ctest --test-dir app/build --output-on-failure       # 코어·편집·아트·네이티브 화면·입력·영속성 전체 회귀
ctest --test-dir app/build --output-on-failure --repeat until-fail:3 -j 3  # 통합 수용 검사를 각각 3회 실행
ctest --test-dir app/build -R '^timing_test$' --output-on-failure  # 입력·판정 프레임·표시 콜백의 대응을 무창으로 확인
ctest --test-dir app/build -R '^latency_summary_test$' --output-on-failure  # 합성 기록으로 경계·누락·파일 혼입 등 집계 회귀 10개
ctest --test-dir app/build -R '^focus_test$' --output-on-failure  # 비표시·비활성 AppKit 창에서 실제 field editor와 Tab/IME 위임 검사
app/build/workbench                                  # 첫 실행은 빈 작업대, 다음 실행은 로컬 저장 복원
app/build/workbench --preset wrong --script fix --shots '0:/tmp/g0.bmp,1:/tmp/g1.bmp,4:/tmp/g4.bmp'  # 반례·선 선택·수정 후 통과
app/build/workbench --preset right --case 1 --shot /tmp/relu-active.bmp  # 활성선이 켜진 정답 회로
ctest --test-dir app/build -R '^offscreen_test$' -V    # 무창 SDL 입력·Metal 픽셀·AppKit 스타일·전면 전환 감시
SDL_VIDEO_DRIVER=no-video-allowed app/build/composer_test --shots /tmp/nnc-c-inline-review  # 직접 편집 AppKit 화면·접힌 Metal 작업대
SDL_VIDEO_DRIVER=no-video-allowed app/build/workbench --script keyboard  # SDL 키 입력만으로 빈 판 조립·반례 수정·6/6
SDL_VIDEO_DRIVER=no-video-allowed app/build/workbench --preset wrong --script fix  # 선택한 선에서 사례별 값 0→4→0, 수정 후 6/6
```

자동 검증은 CTest나 작업대의 무창 CLI를 사용한다. 인자 없는 게임 실행은 창을 열고, 인자가 있으면 기본적으로 창 없이 동작한다. 사용자 데스크톱에 시스템 마우스·키 이벤트를 보내지 않는다. 네이티브 IME와 파일 선택창은 별도 macOS GUI 세션에서 확인한다. 수동 표시 지연 측정은 전용 실기기에서 `--interactive --preset wrong --seconds 20 --csv s1.csv`로 명시한다. [검사 구조와 실행 예](docs/local/focus-free-testing.md)

실기기 지연 측정은 2026-11-30 사용자 지시로 보류했다. `focus_test`의 NSWindow는 표시·키 창 전환 없이 native 응답자만 검사한다. 실제 OS 입력이나 두벌식 재검증으로 보고하지 않는다.

작업대의 JSON 저장에는 `nlohmann_json` CMake 패키지(Homebrew 이름 `nlohmann-json`)를 사용한다. 자동 재생과 측정은 기본 사용자 저장 공간을 사용하지 않는다. 디스크 복원 시험에는 `--state-dir`로 별도 폴더를 지정한다.

CTest의 표시 지연 집계 회귀에는 Python 3 인터프리터가 필요하다. 전용 실기기 드라이버의 완료 기록에는 두 원본 CSV의 SHA-256이 포함되며 집계 시 일치해야 한다. [계측 검증과 남은 실기기 측정](plans/first-playable.md#계측-기록-검증-2026-11-30)

[네이티브 UX 수용 기록](docs/local/native-ux-acceptance-2026-11-27.md)에서 항목별 검사, 제품 렌더 이미지, 실기기 검증 범위를 확인한다. 클립보드 회귀는 테스트 전용 페이스트보드를 사용한다.
