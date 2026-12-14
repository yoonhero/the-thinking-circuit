# ver0.1 이후 데스크톱 편집 UX 조사

> **후속 조사 2026-11-26:** 최신 사용자 요청에 따라 저장·부분 캡처·단자 편집·내부 수정·검색·모션을 [심화 조사](game-ux-microinteractions.md)와 [회로 스튜디오](../design/ui/circuit-studio/README.md)에서 구체화했다. 아래 P2 분류는 당시 판단이며 이 범위에는 더 이상 적용하지 않는다.

조사일: 2026-11-26. 대상: 데스크톱 회로 퍼즐 NN Complete. 기준: [UI ver0.1](../design/ui/ver0.1/README.md). 결과 적용안: [추가 UX 설계와 우선순위](../design/ui/next-ux.md).

**[문서·소스]** 사용자는 익숙한 조작을 중심으로 추가할 UX를 조사하고, 우선순위를 정해 현재 테마에 맞추도록 요청했다. 이번에는 로컬 소스와 공식 제품 문서를 비교했다. 신규 직접 플레이·영상 관찰·사용성 실험은 수행하지 않았다. 제품에서 반복되는 관례는 확인할 수 있지만, NN Complete의 신규 플레이어가 이를 예상한다는 실측 증거는 아직 없다.

## 1. ver0.1에서 이미 되는 것과 보강할 것

**[문서·소스]** 다음은 고정된 `ver0.1/preview.html`을 읽어 구분한 결과다. 네이티브 이식 완료 여부의 감사가 아니다.

| 항목 | 이미 있는 동작 | 추가 조사로 다룰 차이 |
| --- | --- | --- |
| 배선 | 자유각, Shift 직각, 클릭 경유점, drag·double-click 편집 | 연결 대상의 유효성·거부 이유를 드롭 전에 읽는 법, 입력 포트의 의도 판정 |
| 근접 입력 | `nearestInput()`의 화면 거리 목표 25, 유효 후보 외곽선 | 후보 탐색이 점유 입력도 포함한다. 유효 여부에 따라 preview가 어떻게 달라져야 하는지 정교화 |
| 선 삭제 | Delete·Alt 클릭. 선 위 버튼 없음 | 단축키를 모르는 사람이 삭제를 발견하는 경로 |
| 선택 | 단일 node 또는 wire, 경유점 선택 | 여러 조각 묶음 이동·복제·내부 선 처리 |
| undo | 편집 snapshot, 드래그·상수 편집 단위, 삭제 뒤 되돌리기 | 다음 undo 대상 이름, 결과가 화면 밖일 때의 피드백, 앱 전환 중 제스처 취소 |
| 우클릭 | 연결 중 취소만 처리 | 평상시 대상별 짧은 메뉴, 키보드 접근 |
| 도움말 | hover·focus tooltip과 설정의 조작표 | 현재 관심 대상에 맞는 짧은 행동 설명, 실패 위치의 이유 |
| 저장 | 브라우저 호스트 상태 복원, 통과한 회로 보관 | 네이티브 작업 중 자동 저장과 통과 회로 보관의 구분, 실패·재시도 표시 |

**[문서·소스]** `globalThis.blur` 처리는 Shift 상태만 해제하고, 진행 중인 전체 제스처 취소는 `pointercancel`에 기대고 있다. `persist()`는 호스트 저장 Promise의 실패를 표시하지 않는다. 네이티브 설계에서는 앱 전환·저장 실패를 별도 수용 사례로 넣어야 한다. 이를 현재 네이티브에서 재현한 결함이라고 주장하지 않는다.

## 2. 로컬 자료에서 계승할 규칙

| 자료 | 확인한 사실 **[문서·소스]** | 적용 판단 **[설계자 해석]** |
| --- | --- | --- |
| [이전 MVP puzzle-layout, Desktop editing](/Users/ysh/Downloads/nn-complete/docs/design/puzzle-layout.md), 29–31행 | Shift 클릭 선택 토글, Shift 빈 곳 드래그 사각 선택, 선택 묶음 이동, C/V/X/D, 한 작업 한 undo. 복사는 선택한 변경 가능 노드와 내부 선만 포함하며 예산 초과는 전체 거부 | 이미 프로젝트에서 고려했던 직접 편집 문법이다. Svelte 코드는 이식하지 않고 행동 규칙을 재사용 |
| [이전 MVP v12-m2](/Users/ysh/Downloads/nn-complete/docs/v12-m2.md), Saved session contract·Editing and focus, 7–21행 | 저장 실패 시 화면 편집과 기존 저장 보존, 명시적 저장 성공 확인. Esc·초점 상실 시 임시 제스처 정리 | 실험을 안심하고 반복하기 위한 복구 조건을 우선한다. 과거 저장 호환·migration은 계승하지 않음 |
| [기존 게임 조사](game-references.md), Logic Arrows 10:10–11:00 | **[영상 관찰·기존 기록]** 선택한 화살표 묶음을 복사·붙여넣기하고 재사용 메뉴로 연결 | 회로 게임에서도 반복 부분의 선택·복제가 재사용 학습에 이어질 수 있음. 이번에 영상을 다시 본 것은 아님 |

## 3. 공식 제품 문서 비교

각 행의 사실과 NN Complete에 대한 적용 판단을 분리한다. 아래 절 이름은 이번에 접근한 본문에서 확인했다.

| 출처·확인한 절 | 확인한 행동 **[문서·소스]** | 적용 판단 **[설계자 해석]** |
| --- | --- | --- |
| [Unreal Blueprint Editor Cheat Sheet](https://dev.epicgames.com/documentation/en-us/unreal-engine/blueprint-editor-cheat-sheet-in-unreal-engine), Selection·Node Actions·Pin Actions | Shift로 선택 추가, 사각 선택, 선택 노드 이동, C/V/X/D, 노드·포트 우클릭 메뉴. 포트 hover는 연결선을 강조 | 다중 선택·복제와 대상별 메뉴의 근거. 거대한 노드 검색 메뉴는 현재 필요 없음 |
| 같은 문서, Navigation | 빈 곳 LMB 드래그는 선택, RMB 드래그는 팬 | 제품마다 기본 팬·선택 문법이 다르다. NN Complete의 기존 팬·우클릭 취소와 그대로 교체하지 않음 |
| [Figma Select layers and objects](https://help.figma.com/hc/en-us/articles/360040449873-Select-layers-and-objects), Select multiple layers·Selection marquee·Deselect | Shift 클릭으로 여러 개 선택하고 다시 클릭해 해제. 사각 선택·묶음 이동. 빈 곳 클릭·Esc로 선택 해제 | Shift 선택 토글과 클릭 대상 유지에 근거가 있다. 레이어 패널과 상시 속성 패널은 가져오지 않음 |
| [Apple Context menus](https://developer.apple.com/design/human-interface-guidelines/context-menus), Best practices·Content | 대상과 관련된 소수 명령만 표시. 다른 경로로도 같은 명령에 접근 가능해야 함. Mac Control 클릭·보조 클릭. 단축키는 주 메뉴에서 표시하도록 권고 | 작은 종이 메뉴로 발견성을 보강. 단축키 열·제목·중첩 메뉴를 붙이지 않고 기존 직접 조작·설정 조작표를 유지 |
| [Apple Undo and redo](https://developer.apple.com/design/human-interface-guidelines/undo-and-redo), Best practices·macOS | undo가 되돌릴 행동과 복원 결과를 알리고, 관련 편집을 묶으며, 표준 단축키를 지원 | 기존 undo 버튼을 늘리는 대신 tooltip의 행동명과 복원 대상의 짧은 윤곽을 보강 |
| [Apple Offering help](https://developer.apple.com/design/human-interface-guidelines/offering-help), Creating tips·macOS | 도움말은 현재 행동과 관련되고 짧아야 함. 관심을 보인 컨트롤만 설명. 이미 아는 행동을 반복 안내하지 않음 | 연결·선·상수에 짧은 hover/focus 도움말. 자동 튜토리얼 오버레이는 우선 보류 |
| [Apple The menu bar](https://developer.apple.com/design/human-interface-guidelines/the-menu-bar), Best practices·File menu·Edit menu | 일반 편집 명령의 표준 단축키, 저장을 자주 요구하지 않도록 자동 저장, undo 대상 명시 | Mac OS 메뉴의 명령을 게임 동작에 연결하되 게임 안 상단 toolbar를 늘리지 않음. 작업 저장과 통과 인증을 분리 |
| [WAI Menu and Menubar Pattern](https://www.w3.org/WAI/ARIA/apg/patterns/menubar/), Keyboard Interaction | 메뉴는 화살표 이동, Enter 실행, Esc로 닫고 원래 초점 복원. Tab은 메뉴를 벗어남 | 사용자 입력 규칙을 적용. DOM ARIA 역할은 브라우저 구현 지침이며 SDL 렌더러의 구현 방법을 지정하는 것은 아님 |

**[문서·소스]** [WAI의 키 할당 표](https://www.w3.org/WAI/ARIA/apg/practices/keyboard-interface/#keyboard-shortcuts)에서 Shift+F10은 Windows/Linux 문맥 메뉴 관례다. 이를 macOS 공통 표준이라고 부르지 않는다. Mac에서는 Control 클릭·트랙패드 보조 클릭과 OS 메뉴가 기본 발견 경로다.

## 4. 그대로 복제하지 않을 관례

| 타 제품의 관례 | NN Complete에서의 판단 **[설계자 해석]** |
| --- | --- |
| 빈 곳 드래그를 사각 선택으로 사용 | ver0.1은 화면 이동이다. 기본값을 바꾸지 않고 Shift+빈 곳 드래그로 선택을 추가 |
| Space를 누르고 팬 | 이미 Space는 검사다. 키를 짧게 누름/길게 누름으로 나누지 않음 |
| Alt 드래그로 복제 | Alt 클릭은 선·점 삭제다. 복제는 ⌘D와 명시적 메뉴로 제공 |
| 노드를 선 위에 놓으면 자동 삽입 | 회로의 함수가 조용히 바뀌므로 현재 제외 |
| 삭제하며 앞뒤 선 자동 재연결 | 삭제가 연산 삭제와 함수 변경을 함께 일으킨다. 일반 Delete에 묶지 않음 |
| 큰 노드 생성 검색·상시 inspector | 제한된 재고를 쓰는 퍼즐의 독과 역할 중복. 화면 부담에 비해 현재 이득이 작음 |
| 즉시 자동 정렬·자동 배선 | 사용자가 표현한 배선 의도를 바꿀 수 있다. 필요 확인 전 보류 |

## 5. 우선순위 결론과 불확실성

**[설계자 해석]** 빈번한 핵심 행동, 실패 뒤 되돌릴 수 있는가, 기존 키와 충돌하는가, 상시 정보가 얼마나 늘어나는가, 다른 기능의 전제가 되는가를 순서대로 판단했다. 이용 빈도·시간 절약에 대한 가짜 점수나 추정 백분율은 사용하지 않았다.

1. **P0: 연결의 사전 피드백, 문맥 메뉴, 취소·undo 결과 피드백.** 한 조각짜리 회로에서도 필요하고 새 상시 패널 없이 추가할 수 있다.
2. **P0 출시 조건: 작업 자동 저장·실패 복구.** 새 연출보다 작업 손실 방지가 우선이다. 현재 브라우저 상태 저장 검증을 네이티브 완료로 대신하지 않는다.
3. **P1: Shift 다중 선택·묶음 이동, 복제·복사/붙여넣기, 키보드 이동.** 기본 연결·복구가 안정된 뒤 반복 조립의 수고를 줄인다.
4. **P2: 회로 내부 미리보기·독 탐색, 배치 가이드, 추가 소리·모션.** 실제 복잡도와 관찰된 막힘에 따라 순서를 조정한다.

**사용자 확인 필요:** Shift 사각 선택을 발견하는지, 경유점 삭제와 선 삭제를 구별하는지, 원인 설명 없이 반례를 고칠 수 있는지, 보관함 확장 기능이 실제로 필요한지. 구체적 목표와 실패 시 재설계 조건은 [추가 UX 설계](../design/ui/next-ux.md#8-검증과-다음-실행-순서)를 따른다.
