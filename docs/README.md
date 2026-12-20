# 문서 색인

처음 실행한다면 [한국어 게임 소개](../README.ko.md)나 [영어판](../README.md)을, 구현에 참여한다면 [빌드와 테스트](development.md)를 먼저 읽으세요. 현재 우선순위와 결정 근거는 [개발 계획](../plans/redesign.md)에 있습니다.

## 문서 목록

| 문서 | 다루는 질문 | 상태 |
| --- | --- | --- |
| [공개 빌드와 다음 마일스톤](releases.md) | 어떤 ZIP을 받고 작업이 끝날 때 무엇을 검증해 올리나? | 2026-12-20 · 데모와 쇼케이스의 태그, 검사, 사전 배포와 복구 |
| [게임 소개](../README.ko.md) · [English](../README.md) | 어떤 회로를 만들고 어떻게 플레이하나? | 2026-12-17 · 입력을 뒤집어 보는 예시와 Windows·Mac 데모 실행 안내 |
| [빌드와 테스트](development.md) | 실행용 ZIP이나 앱을 만들고 다른 컴퓨터에서 이어 하려면? | 2026-12-17 · [Windows x64](development.md#windows-x64-데모) · [Mac](development.md#튜토리얼-데모) · [저장본 옮기기](development.md#저장본-옮기기) |
| [Windows 이식 조사](research/windows-port.md) | 어떤 Objective-C++ 코드를 공유하고 무엇을 다시 구현했나? | 2026-12-17 · [교차 빌드와 Wine 검사](research/windows-port.md#2026-12-17--빌드와-재현-결과) · [실기기에서 확인할 항목](research/windows-port.md#공개-전-확인할-항목) |
| [데모 영상과 작업대](media/README.md) | 실제 플레이와 모션 그래픽은 어디서 볼 수 있나? | 2026-12-16 · [플레이 영상](media/README.md#gameplay), [세로판](media/README.md#one-move), [작업대](media/README.md#the-workbench) |
| [영상과 음악 소스](../film/README.md) | 게임 장면을 다시 녹화하고 음악과 함께 출력하려면? | 2026-12-16 · SDL 입력, Metal 녹화, 벡터 그래픽, 게임 효과음과 편곡 파일을 같은 시간축에서 검증 |
| [튜토리얼 데모 출시 준비](local/tutorial-release-2026-12-16.md) | 테스터에게 무엇을 보내며, 공개 전에 남은 검사는 무엇인가? | 2026-12-16 · [입력 비교와 이어하기](local/tutorial-release-2026-12-16.md#입력-비교와-이어하기), [기본 영어와 한국어 선택](local/tutorial-release-2026-12-16.md#화면과-언어), [두 아키텍처 빌드](development.md#출시-후보-만들기), [Steam 등록 자료](../app/release/steam/README.md), [데모 홍보 영상](local/tutorial-release-2026-12-16.md#데모-홍보-영상), [테스터 안내](../app/release/first-play.txt), [개발용 소스](../app/release/source-build.ko.md). 공증·Steam 심사 전 |
| [검사 전후의 작업대](local/impact-2026-12-15.md) | 신호가 도착할 때 숫자와 조작 위치를 지키면서 통과를 어떻게 표시하나? | 2026-12-15 · 전후 비교, 다섯 문제의 검사·오답 수정과 성공음 검증 |
| [작업대의 판정 표시](local/verdict-2026-12-15.md) | 신호를 따라가면서 전체 통과와 고쳐야 할 출력을 어떻게 구별하나? | 2026-12-15 · 배선과 출력, 효과음, 사례별 판정과 무창 시연 |
| [시작 화면에서 XOR까지](local/tutorial-lobby-2026-12-14.md) | ReLU의 출력을 어떻게 다시 쓰고, 잘못 꽂은 선을 어떻게 고치나? | 2026-12-15 · [ReLU와 정렬기](local/tutorial-lobby-2026-12-14.md#relu와-정렬기), [배선 힌트와 이어하기](local/tutorial-lobby-2026-12-14.md#배선-힌트와-이어하기), [숫자 교환과 다시 보기](local/tutorial-lobby-2026-12-14.md#입력을-바꿔-다시-보기), [첫 플레이 점검](local/tutorial-lobby-2026-12-14.md#첫-플레이-점검), [단계 잠금과 선택 연습](local/tutorial-lobby-2026-12-14.md#과제-지도) |
| [The Thinking Circuit · 07 Trace](design/brand/thinking-circuit/type/README.md) | The를 가로로 읽으면서 네 점을 정렬하려면? | 2026-12-14 · [표지](design/brand/thinking-circuit/cover.png)와 [앱 아이콘](../app/art/icon.svg) 적용 |
| [The Thinking Circuit](design/brand/thinking-circuit/README.md) | XOR을 표시등, 글자와 기하에 어떻게 담을까? | 2026-12-15 · 07 Trace, 과제 지도와 XOR 전환, 초기 시안과 표지 비교 |
| [생각하는 기계의 이름](design/brand/studies/README.md) | 고전 전자기기의 이름과 표식을 게임에 어떻게 가져올까? | 2026-12-14 · 새 이름과 로고 다섯 안, 금속 명판과 표지 비교 |
| [Neuristor · 뉴리스터](design/brand/README.md) | 이름, 표지와 앱 아이콘은 어디에 쓰며 작업대는 어떻게 달라졌나? | 2026-12-14 · 브랜드 작업안과 네이티브 검증 |
| [네이티브 게임 애니메이션 점검](local/motion-2026-12-14.md) | 실제 속도에서 미세 조정·집기·배선·계산 재생의 타이밍과 탄성이 자연스럽게 이어지나? | 2026-12-14 · [한 판과 전후 비교, 첫 활성화 측정](local/motion-2026-12-14.md#실제-플레이-속도에서-다시-점검), [앞선 전체 점검](local/motion-2026-12-14.md#앞선-전체-점검) |
| [가운데 조각을 집고 놓는 동작](local/picker-2026-12-14.md) | 착지하거나 돌아오는 조각을 바로 다시 집으면 어떻게 이어지나? | 2026-12-14 · [빠른 재집기와 취소](local/picker-2026-12-14.md#빠른-재집기와-취소) 전후 영상, 재고·단축키와 하단 양끝 검증 |
| [작업대 헤더와 하단 툴바](local/toolbar-2026-12-13.md) | 작업본, 입력 비교, 예시와 힌트는 어디서 조작하나? | 2026-12-15 · [한 줄 헤더](local/toolbar-2026-12-13.md#한-줄-헤더), 입력 전환과 취소, 조각 집기와 검사 도구 |
| [첫 신호부터 XOR까지 처음 조작해 보기](local/tutorial-walk-2026-12-13.md) | 숫자를 집거나, 선을 잘못 꽂거나, 큰 값만 연결한 뒤 어떻게 이어서 풀 수 있나? | 2026-12-13 · 네이티브 수정 전후 화면과 입력별 재현, 참가자 관찰 보류 |
| [튜토리얼 조작 시안](design/short-campaign/intro.html) | 두 수의 순서를 바꾸면 무엇이 달라지나? 직접 이은 정렬기로 마지막 문제를 풀 수 있나? | 2026-12-13 · 브라우저에서 첫 배선부터 XOR까지, 위치 고정·페이지 안에서만 보존 |
| [짧은 캠페인 네이티브 검증](local/short-campaign-2026-12-13.md) | 처음부터 XOR까지 어떻게 진행하고, 작업을 멈춘 뒤 어디에서 다시 시작하나? | 2026-12-13 · SDL 입력·Metal 장면·AppKit 선택 창·재실행 확인 |
| [짧은 캠페인 실행 계획](../plans/short-campaign.md) | 첫 배선부터 정렬기 재사용과 XOR까지 무엇을 익히고, 문제별 작업본을 어떻게 보존하나? | 2026-12-15 · 과제 순서와 진행 저장, 참가자 관찰 보류 |
| [작업대 UX 전수 점검](local/workbench-audit-2026-12-13.md) | 어떤 화면과 조작을 살폈고 어떻게 재현·수정·검증했나? | 2026-12-13 · 수정 결과와 비교 화면, 회귀 검사 |
| [Phase 2 레퍼런스](research/phase2-feedback.md) | 조작의 탄성, 연쇄음, 디버거에서 무엇을 채택했나? | 2026-12-12 · 자료 33건 |
| [Phase 2 실행 기록](local/phase2.md) | 계산 재생과 단계 이동, 좁은 창·키보드·입력 전환 | 2026-12-13 · 네이티브 화면과 회귀 검증 |
| [research/mathematical-visual-languages.md](research/mathematical-visual-languages.md) | 범주론·튜링 머신·대수적 구조를 시각화하는 방법과 퍼즐에 옮길 조작 | 독립 조사 완료 (2026-11-25) · 15가지 표현 |
| [design/mathematical-workbench/README.md](design/mathematical-workbench/README.md) | 부품·배선·값·상수 편집에 집중한 작업대와 게이트 | 정보 축소 수정안 (2026-11-25) |
| [../plans/mathematical-visual-design.md](../plans/mathematical-visual-design.md) | 이번 채팅의 수학 시각화 디자인 결정과 다음 검증 | 독립 작업 기록 (2026-11-25) |
| [무창 UX 독립 평가 종합](local/ux-audit-offscreen-2026-11-26.md) | 첫 검사·부분 접기·실행 취소·캡처·네이티브 폼 중 무엇부터 고칠까? | 독립 평가 3건과 재현·수정 수용 기준 (2026-11-26) |
| [네이티브 작업대 UX 수용 검사](local/native-ux-acceptance-2026-11-27.md) | 키보드 조립, 저장·수정본 비교, 검색, 설정, 캡처를 실제 게임 경로에서 어디까지 확인했는가? | 2026-12-03 · 두벌식 입력, 세 수 정렬 재사용, 회로 각인, 직조 케이블의 배율별 렌더와 드래그·감쇠 |
| [창 없는 작업대 검사](local/focus-free-testing.md) | 입력 재생·Metal 캡처·AppKit 스타일을 사용자 포커스 없이 어떻게 검사하는가? | 구현·검증 완료 (2026-11-26) |
| [네이티브 작업대 UX 점검](local/ux-review-2026-11-26.md) | 조립·저장·PNG 재검사, 포커스 링과 게임 화면의 시각적 일관성 | 실측·OS 입력 검증 (2026-11-26) |
| [local/mvp-audit.md](local/mvp-audit.md) | 이전 MVP에서 플레이어가 한 행동과 본 결과, 계승할 UI | 작성 완료 (2026-11-25) |
| [research/game-references.md](research/game-references.md) | 회로·퍼즐 게임에서 예측이 빗나간 뒤 무엇을 보고 고치는가 | 작성 완료 (2026-11-26) |
| [research/wire-editing-ux.md](research/wire-editing-ux.md) | 자유 배선·직각 제한·경유점·선 삭제의 익숙한 조작 | 공식 문서 조사 · UI ver0.1의 근거 (2026-11-26) |
| [research/desktop-editor-ux.md](research/desktop-editor-ux.md) | ver0.1 이후 익숙한 편집 관례, 기존 MVP와 공식 제품 문서의 차이 | 조사 완료 (2026-11-26) · 신규 플레이테스트 전 |
| [research/game-ux-microinteractions.md](research/game-ux-microinteractions.md) | Hover intent·Fitts·게임 설계도·단자 ID·재고·모션·모달을 실제 행동 규칙으로 옮기는 법 | 심화 조사 (2026-11-26) · 문서 근거와 설계 판단 분리 |
| [research/nn-history.md](research/nn-history.md) | 퍼셉트론·『Perceptrons』·역전파의 제약과 전환 | 작성 완료 (2026-11-26), 『Perceptrons』 쪽 미확인 |
| [research/tech-stack.md](research/tech-stack.md) | 엔진·언어 선택, 성능 기준, macOS 배포 | 작성 완료 (2026-11-26) |
| [design/campaign.md](design/campaign.md) | 캠페인 순서와 종이 위 대표 퍼즐 | 2026-12-13 · 초반 추천 경로와 선택 연습 갱신 |
| [design/rl-and-experiments.md](design/rl-and-experiments.md) | 강화학습 퍼즐과 예측→관찰 실험 (기준 계산 [scripts/corridor_q.py](design/scripts/corridor_q.py)) | 작성 완료 (2026-11-26) |
| [design/art-and-screen.md](design/art-and-screen.md) | 아트 방향 비교, 화면 순서, 조작 중 피드백 (스케치 [design/sketches/](design/sketches/)) | 작성 완료 (2026-11-26) |
| [design/gates/README.md](design/gates/README.md) | 이전 게이트 외형·입력 배치 탐색 | 탐색 기록 · 현행 기본 디자인은 다음 행 |
| [design/gate-redesign/README.md](design/gate-redesign/README.md) | 기본 게이트: 몸체 안의 상수 창, 간단한 신호 표시, 엄밀한 ReLU 정렬 | 사용자 지정으로 기본 디자인 확정 (2026-11-25) |
| [기본 게이트 수정 인수인계](design/gate-redesign/implementation-handoff.md) | 상수 편집 결함 재현, 확대별 글꼴, 원화 대조와 수정 완료 기준 | 네이티브 검증 이후 인수용 (2026-11-26) |
| [design/ui/README.md](design/ui/README.md) | UI 기준과 후속 UX 작업의 안내 | ver0.1 사용자 승인 (2026-11-26) |
| [design/ui/ver0.1/README.md](design/ui/ver0.1/README.md) | 실제 게임 이식용 디자인·조작 명세, 고정 원본·화면·검증·파일 지문 | 확정 (2026-11-26) · [승인 화면](design/ui/ver0.1/index.html) |
| [design/ui/opus-5.5-handoff.md](design/ui/opus-5.5-handoff.md) | 기존 개발 대화에 전달할 구현 지시와 다음 UX 단계 | 전달용 프롬프트 작성 (2026-11-26) |
| [design/ui/native-2026-11-26/README.md](design/ui/native-2026-11-26/README.md) | 최신 UI/UX를 실제 게임에 옮기는 우선순위·화면·입력·저장 계약 | 사용자 검토 후 적용 기준 문서화 (2026-11-26) · 고정 원본/화면 포함 |
| [design/ui/native-2026-11-26/motion.md](design/ui/native-2026-11-26/motion.md) | 좌표계·격자·그림자·독·저장 이동의 정확한 수치와 중단 규칙 | 네이티브 모션 명세 (2026-11-26) |
| [design/ui/native-2026-11-26/acceptance.md](design/ui/native-2026-11-26/acceptance.md) | 실제 게임의 구현 순서·OS 조작·시각·저장 실패·성능 완료 기준 | 이식 수용 검사 (2026-11-26) |
| [design/ui/native-2026-11-26/reference-map.md](design/ui/native-2026-11-26/reference-map.md) | 시안과 현재 C++/Metal/AppKit 코드의 대응·기존 수정 보존 | 인수 시점 정적 확인 (2026-11-26), native 재실행 아님 |
| [design/ui/next-ux.md](design/ui/next-ux.md) | 추가 UX의 P0/P1/P2, 메뉴·연결·복구·다중 선택·복제, 키 충돌과 검증 | 후속 설계안 (2026-11-26) · [상태 비교](design/ui/next-ux/index.html) |
| [design/ui/circuit-studio/README.md](design/ui/circuit-studio/README.md) | 직접 편집·독 전환·캡처, 더 뚜렷한 집기 그림자와 회로 좌표를 따르는 점 격자 | 최신 사용자 수정 반영 (2026-11-26) · [조작 시안](design/ui/circuit-studio/index.html) · 승인 실행 화면 보존 |
| [design/concept-art/README.md](design/concept-art/README.md) | Svelte 작업대를 바탕으로 한 키아트, 반례 탐침, XOR 재사용, 보상 궤적 비교 | 이미지 생성 시안 (2026-11-25) |
| [design/concept-art/gate-studies/README.md](design/concept-art/gate-studies/README.md) | 이전 Svelte 원형표와 장면별 표현 탐색 | 이전 탐색 (2026-11-25) |
| [../plans/redesign.md](../plans/redesign.md) | 하나로 연결한 재설계 제안, 마일스톤, 추적 검증, 결정 기록 | 작성 완료 (2026-11-26) |
| [../plans/first-playable.md](../plans/first-playable.md) | 첫 플레이어블 실행 계획, 플레이테스트, 측정, 완료 조건 | 2026-11-30 · 필드 이동·편집 보호, 회귀 16/16 통과. 실기기 지연 측정 보류 |

## 로컬 자료 목록

이전 MVP는 `~/Downloads/nn-complete/`(이하 `MVP/`)에 있다. 2026-11-25에 `~/Downloads/NN_Complete_MVP_Build.zip`(4,257,981바이트, 10월 6일)을 `/tmp/nnc-zip/`에 풀어 `unzip -t`로 무결성을 확인했고, `diff -rq`로 대조했다. `node_modules`, `.svelte-kit`, `.DS_Store`를 빼면 파일 296개가 모두 같았다. 따라서 이 문서들은 폴더의 내용을 인용하며, 그 내용은 ZIP과 같다.

새 저장소(`~/Documents/ChatGPT/nn-complete`)에는 이 작업 전까지 `REDESIGN_PROMPT.md`만 있었다. `AGENTS.md`, `docs/`, `plans/`, 메모는 없었다.

| 자료 | 내용 |
| --- | --- |
| `MVP/spec.md` | v1 범위: OR 과제 하나, 블록 5종, 종이 바탕·검은 윤곽·파스텔 |
| `MVP/AGENTS.md` | "ruthless simplifier" 8원칙과 웹 컴포넌트 재사용 규칙 |
| `MVP/docs/design-system.md` | 색 문법 토큰(add 노랑, multiply 복숭아 등). 초기 W1/W2 화면 기준 |
| `MVP/docs/design/puzzle-layout.md`, `.png`, `.svg` | "문턱 넘기" 한 사례 화면 도면. 실제 실행 화면 캡처가 아니다 |
| `MVP/docs/curriculum-m1.md` | 첫 7개 미션(P00~B02), forward와 backward 해금 분리 |
| `MVP/docs/composite-m1.md` | 인증한 Affine2×2 조립체 접기·펼치기·재사용(AF01~AB02) |
| `MVP/docs/certified-training-mvp.md` | 11장 17시험, T01 학습 예산, 효과음·모션 길이 |
| `MVP/docs/steam-ready-platform.md` | 월드/과제 허브, 메커닉 검사층, 200블록 벤치 |
| `MVP/docs/bounded-core.md`, `v12-m1~m3*.md`, `core-accuracy-audit.md` | scalar 코어, 저장·복구, ReLU 수치 정책, 기존 결함 감사 |
| `MVP/docs/abstractions.md`, `MVP_실행안내.md`, `README.md`, `RELEASE_MANIFEST.json` | 공유 컴포넌트 목록, 실행 안내, 라우트, 릴리스 검사 기록 |
| `MVP/verification/*` | 단계별 검사 로그, 정적 화면 투영 PNG/SVG |
| `MVP/src/routes/play/puzzles/+page.svelte` | 최종 MVP 퍼즐 화면 소스(465줄) |
| `MVP/src/lib/core/interactionAudio.ts` | 동작별 효과음·애니메이션 길이 표 |

## 질문 목록

상태: **답함** = 로컬 자료로 충분, **갱신** = 로컬 답이 있으나 새 설계에 맞게 다시 판단, **신규** = 외부 조사 필요.

| 질문 | 답한 경로 | 상태 |
| --- | --- | --- |
| 한 사례가 맞았을 때와 퍼즐 전체를 통과했을 때 피드백이 어떻게 달랐나? | `MVP/src/routes/play/puzzles/+page.svelte:279,421-425`, `MVP/src/lib/core/interactionAudio.ts:15-16`, `MVP/docs/design/puzzle-layout.md` → [local/mvp-audit.md](local/mvp-audit.md) | 답함 |
| 도면의 문구와 실제 소스의 문구가 같은가? | 다르다. 도면 문구는 소스에 없다 → [local/mvp-audit.md](local/mvp-audit.md#3-도면과-소스의-차이) | 답함 |
| 브라우저에서 실제로 실행해 확인했는가? | V12 M1~M3는 다른 작업 폴더에서 Playwright로 실행했다고 기록. `/play/puzzles` 이후는 미실행(`MVP/RELEASE_MANIFEST.json` "executed": false) | 답함 |
| 어떤 조각·과제·해금 순서를 썼나? | `MVP/docs/curriculum-m1.md`, `composite-m1.md`, `certified-training-mvp.md` | 답함 → 새 캠페인에서 갱신 |
| 학습 예산과 "실행 단위"는 어떻게 정의했나? | `MVP/docs/certified-training-mvp.md`, `bounded-core.md` | 답함 → 갱신 |
| 수치 허용 오차 정책은? | `MVP/docs/v12-m3-accuracy-plan.md`(절대 0.001, atol+rtol) | 답함 → CPU/GPU 비교 기준으로 갱신 |
| 효과음·모션은 어떻게 설계했나? | `MVP/src/lib/core/interactionAudio.ts` | 답함 → 아트 문서에서 갱신 |
| 시각 스타일은 무엇이었나? | `design-system.md`(파스텔), `puzzle-layout.png`(종이·파스텔 원), `verification/*/NN_*_Static.png`(검은 잉크 조각) | 갱신: 세 세대가 섞여 있다 |
| 어떤 의존성과 스택을 썼나? | `MVP/package.json`: SvelteKit 2, Svelte 5, Vite 7, Vitest, Playwright, 런타임 `html-to-image` | 답함 → 새 스택 비교에서 갱신 |
| 성능 측정 기준이 있었나? | `MVP/src/lib/core/performance.bench.ts`(200블록 미리보기 평가). 프레임·입력 지연 측정은 없음 → 새 기준 [tech-stack.md §4](research/tech-stack.md#4-부드럽다의-측정-조건) | 갱신함 |
| 다른 회로 게임은 예측이 빗나갈 때 무엇을 보여주나? | [research/game-references.md §2.2](research/game-references.md#22-예측이-빗나간-순간-중심-질문) | 답함 (효과음은 미확인) |
| 플레이테스트로 설계가 바뀐 퍼즐 게임 사례는? | [research/game-references.md §4.3](research/game-references.md#43-patricks-parabox-플레이테스트로-설계가-바뀐-사례) | 답함 |
| 퍼셉트론·『Perceptrons』·역전파 원문은 무엇을 보였나? | [research/nn-history.md](research/nn-history.md) | 답함 (『Perceptrons』 원문 쪽은 미확인) |
| 강화학습 퍼즐을 어떻게 만들까? | [design/rl-and-experiments.md](design/rl-and-experiments.md) | 답함 |
| macOS Steam 배포 조건은? | [research/tech-stack.md §1](research/tech-stack.md#1-확인한-사실) | 답함 (설문의 macOS 버전 분포는 미확인) |
| C++/Godot/Rust/Tauri/Electron 중 무엇이 맞나? | [research/tech-stack.md §2](research/tech-stack.md#2-후보-비교-같은-작은-퍼즐-기준) | 답함 (스파이크로 재검토) |

## 남은 열린 질문 (2단계 이후)

| 질문 | 다음 행동 |
| --- | --- |
| Windows 10·11에서 두벌식 조합, 화면 배율 전환, 파일 선택과 소리 재생이 정상인가? | [실기기 점검 순서](research/windows-port.md#공개-전-확인할-항목)에 따라 확인. 공용 코드 변경 후 [Mac에서도 다시 빌드](development.md#macos-작업대) |
| 세 회로 게임의 효과음과 침묵 | 사용자 직접 플레이 또는 해설 없는 영상 |
| 『Perceptrons』 패리티·연결성 정리의 쪽 | 책 확보 |
| Steam 설문의 macOS 버전·Apple Silicon 비율 | Steam 설문 페이지 직접 확인 |
| 학습 퍼즐(4-2, 4-3)의 성공 기준 수치 | 기준 구현으로 측정 |
