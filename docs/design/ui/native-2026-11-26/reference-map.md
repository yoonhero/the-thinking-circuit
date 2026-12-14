# 구현 기준과 현재 코드의 대응

2026-11-26 인수 시점의 **[문서·소스] 정적 확인**이다. 실행 파일을 다시 빌드하거나 이번 후속 UX가 native에 구현됐다고 검증한 표가 아니다. 시작할 때 실제 소스와 계획을 다시 읽고 이미 반영된 부분은 보존한다.

## 1. 수정 경로

| 기능 | 고정 시안의 기준 | 현재 native 시작점 | 확인한 차이·적용 방향 |
| --- | --- | --- | --- |
| 카메라·격자 | `studio.js::boardGrid`, `preview.html::renderCanvas` | `app/editor.hpp::world/screen`, `app/board.cpp::Editor::render` | native 격자는 카메라 transform 전 화면 좌표 loop. 회로와 같은 camera 적용 필요 |
| 게이트·그림자 | `motion-ui.css`, `preview.html::nodeDrawing` | `app/gates.cpp`, `app/draw.hpp`, `app/draw_metal.mm`, `app/art/` | 같은 실루엣에서 집기/평상시 그림자 합성. 몸체·포트 위치를 들지 않음 |
| 독·집기·재고 | `studio.js::renderDock/renderInventoryFeedback`, `composer.js::pickupStarted/shrinkPickup/cancelPickup` | `app/board.cpp::dock/setup_controls`, `app/editor.cpp::arm/place` | native 독 폭 358/520 즉시 선택, arm에서 부족하면 집기 거부. 현행은 펼침 최대 740·집기 중 접힘·예약/거부 이유 |
| 다중 선택·그룹 이동 | `preview.html`의 `multi`·gesture 처리 | `app/editor.hpp`, `app/editor.cpp`, `core/graph.*` | 현재 Editor는 단일 node/edge 선택 중심. 그룹 한 번 이동/취소/undo 계약 추가 |
| 부분 추출·접기 | `model.js::extract/fold/parts/wireCost` | `core/graph.*`, `app/session.*` | UI와 분리된 graph 연산으로 구현. 기존 part_counts/wire_cost 재사용·보강 |
| 직접 이름·단자 편집 | `composer.js`, `interactions.js` | `app/platform.hpp/mm`, `app/editor.cpp::menu/action` | 기존 Name/Rename 폼·통과 gating·자동 folded 문자열 경로를 직접 편집·명시적 접기로 대체 |
| 정의·revision·단자 ID | `model.js::rebind/semantic`, `composer.js::editDefinition`, `studio.js::updateInstance` | `app/session.hpp::Saved`, `core/graph.hpp::Node/PortRef`, `core/graph.cpp::same_circuit` | Saved는 name/puzzle/graph만 보유. ID/revision/표시 속성과 계산 의미의 분리 필요 |
| 저장·실패 복구 | `composer.js::saveName` | `app/session.cpp::write_session/read_session`, `app/editor.cpp::save` | 기존 nlohmann_json·임시 파일 후 rename 경로 활용. 저장 후보·초안·기존 상태 분리 |
| 설정 | `surfaces.js::renderGameMenu` | `app/platform.mm`, `app/board.cpp`의 overlay | 기존 화면/소리/조작 구조 유지, 직접 반영·내용 전환·초점·뒤로 보강 |
| 범위 캡처 | `surfaces.js::capture/moveCrop/exportCapture` | `app/editor.hpp` capture 상태, `app/board.cpp`, `Draw::capture_board`, `Platform::export_png` | 현재 전체 board 렌더→Capture 페이지 경로. 작업대 범위 직접 조절과 실제 파일 저장 결과로 연결 |

`reference/*.js`는 행동·데이터 규칙의 참고다. 브라우저 DOM·CSS·호스트 API를 C++에 옮기거나 이를 위한 웹 런타임을 넣는 작업이 아니다. 현재 모듈의 책임을 먼저 이해하고 구체적으로 필요한 기능만 더한다.

## 2. 회귀시키지 않을 최근 변경

- `app/gates.cpp::exact_number()`와 `app/editor.cpp`의 동일 상수 값 확정 시 no-op 처리를 보존한다. 표시용 반올림 문자열로 편집을 시작하면 안 된다.
- `app/platform.hpp/mm::field(Box, text, scale)`의 배율 전달, Menlo 16×배율, 가운데 정렬 경로를 보존한다.
- `constant_slot`의 현재 90×27과 `app/art/addc.svg`, `mulc.svg`의 코어 크기·슬롯 동기화, 아트 회귀를 보존한다. 이전 HTML의 다른 슬롯 치수를 이유로 되돌리지 않는다.
- [게이트 수정 인수인계](../../gate-redesign/implementation-handoff.md)는 과거 재현과 이후 수정 기록이 함께 있다. `plans/first-playable.md`의 최신 완료 상태와 현재 코드로 판단한다.
- 이전 전달문의 `reveal_pending/probe/masked()` 잔존 여부나 과거 p95를 현재 상태로 인용하지 않는다. 새 전달문은 그 오래된 진단을 대체한다.

## 3. 고정 자료와 미구현 경계

`reference/preview.html`, `index.html`, 기능 모듈, CSS, 모델/브라우저 검사, `validation.json`, 화면들을 이 시점의 검토 근거로 복사했다. `manifest.json`은 각 파일과 원래 위치·해시를 기록한다. 이 묶음은 후속 코드 수정 때문에 움직이지 않는 비교 기준이다.

기존 기록은 모델 9개·주요 UI 21개·transaction 10개이며, 공간/그림자 변경 뒤에는 해당 경로 9개를 추가 검증했다. 기존 40개는 그 직전 시점 검사다. 이를 단일 native 빌드의 49개 검사나 실제 사용자 플레이로 합쳐 주장하지 않는다.

브라우저의 15.5KiB 호스트 snapshot 제한, localStorage, 다운로드 요청, `requestAnimationFrame`, DOM 교체 방식은 게임 사양이 아니다. 공개 단자 추가/삭제/순서 UI, 일괄 갱신, clipboard, native 디스크 장애·IME·지연 검증은 이 시안에서 완료된 것으로 취급하지 않는다.

이전 `ver0.1/manifest.json`과 비교하면 인수 전 `README.md`만 다른 것으로 기록돼 있다. 승인 실행 원본·wrapper·이미지·테스트는 일치했다. 이번 문서화는 그 README를 되돌리거나 과거 manifest를 고치지 않는다. 현행 해시와 이력을 새 manifest에 기록한다.
