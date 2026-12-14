# 회로를 조립하고 계산을 되짚는 감각

2026-12-12 · [실행 기록과 영상](../local/phase2.md) · [기존 회로 게임 조사](game-references.md) · [기존 조작 연구](game-ux-microinteractions.md)

**[설계자 해석]** 플레이어의 질문을 시간 순서로 나눴다. 잡혔나? 들어갔나? 이제 어떤 값이 나왔나? 이 결과는 어디서 왔나? 순간적인 체결은 움직임과 소리로, 나중에 다시 살펴야 하는 수치는 멈춰 있는 상태로 전달한다. 아래 비교표의 오른쪽 열은 모두 설계자 해석이다. 제품 소개로만 확인한 게임은 조작의 존재까지만 근거로 삼았다.

## 한 번의 입력에 얼마만큼 반응할까

| 근거 | 확인한 내용 | 채택하거나 제한한 점 |
|---|---|---|
| [문서·소스] [Juice It or Lose It](https://gdcvault.com/play/1016487/Juice-It-or-Lose-It) | 작은 효과를 쌓는 게임 연출 강연 개요 | 착지 순간에 그림자·압축·타격음을 맞춘다. 강연 영상의 프레임은 미확인 |
| [타인 평가] [Steve Swink](https://www.gamedeveloper.com/design/principles-of-virtual-sensation) | 조작과 가상 물체의 감각에 관한 분석 | 포인터가 잡은 점을 고정하고 외곽만 움직인다 |
| [타인 평가] [12 principles for game animation](https://www.gamedeveloper.com/game-platforms/12-principles-for-game-animation) | 과장에 따른 충돌 영역과 외형의 불일치 | 단자 쪽 텍스처 좌표를 고정하고 가운데를 변형한다 |
| [문서·소스] [Fluid Interfaces](https://developer.apple.com/videos/play/wwdc2018/803/) | 발표 전사에서 연속 조작과 운동량을 다룸 | 드래그 속도에 따라 기울이고 정지하면 감쇠 |
| [문서·소스] [Animate with springs](https://developer.apple.com/videos/play/wwdc2023/10158/) | 초기 속도에 따른 연속성 | 케이블은 기존 운동을 이어간다. 부품에는 짧은 감쇠 곡선을 쓴다 |
| [문서·소스] [Carbon](https://www.carbondesignsystem.com/building-blocks/foundations/motion/overview) | 반복 동작과 강조 동작을 구분 | 반복 배선은 국소 파동, 전체 성공은 사례 열과 버튼까지 |
| [문서·소스] [Apple 응답성](https://developer.apple.com/documentation/xcode/understanding-user-interface-responsiveness) | 입력에 대한 빠른 표시 | 실행 애니메이션 시작 전에 판정과 다음 행동을 확정 |
| [문서·소스] [SF Symbols](https://developer.apple.com/design/human-interface-guidelines/sf-symbols) | 기호의 층별 강조 방식 | 시간 제어에 익숙한 기호 사용. 판정은 기호와 채움으로 남긴다 |
| [문서·소스] [React Flow 연결선](https://reactflow.dev/examples/edges/custom-connectionline) | 연결 도중의 임시 경로 | 놓기 전 후보 판정과 놓은 후의 파동을 분리 |
| [문서·소스] [React Flow 근접 연결](https://reactflow.dev/examples/nodes/proximity-connect) | 거리로 후보를 찾는 예시 | 접근 시 단자만 반응하며 확정은 사용자에게 둔다 |
| [문서·소스] [World of Goo](https://store.steampowered.com/app/22000/World_of_Goo/) | 물리 기반 구조물 조립 | 연결 관계는 고정하고 케이블의 굽힘을 움직인다 |

## 어디까지 시간을 되돌릴까

| 근거 | 확인한 내용 | 적용 판단 |
|---|---|---|
| [문서·소스] [Hello Triangle](https://store.steampowered.com/app/5395930/Hello_Triangle_Build_a_GPU/) | 틀린 픽셀을 클릭하면 해당 픽셀을 만든 주기로 이동 | 출력에서 바로 그 출력의 단계와 상류 경로로 진입. 회로에는 실제 클록이 없다 |
| [문서·소스] [Hexahedra](https://store.steampowered.com/app/1248420/Hexahedra/) | 공장을 되감고 다시 관찰 | 회로를 삭제하지 않고 시간만 이동 |
| [문서·소스] [TIS-100 매뉴얼](https://www.zachtronics.com/images/TIS-100P%20Reference%20Manual.pdf#page=13) | 내장 디버거와 중단점 설명, 인쇄 쪽수 미확인 | 소형 퍼즐에는 직접 단계 이동만 먼저 제공 |
| [문서·소스] [Python Tutor](https://pythontutor.com/articles/python-visualizer.html) | 슬라이더로 실행 상태를 앞뒤로 탐색 | 임의 시점 복원. 선택한 연산은 유지 |
| [문서·소스] [Blender Timeline](https://docs.blender.org/manual/en/4.4/editors/timeline.html) | 재생 헤드와 단계 이동 | 트레이 자리에 일시적인 재생기 배치 |
| [문서·소스] [Blender Geometry Nodes](https://docs.blender.org/manual/en/3.5/modeling/geometry_nodes/inspection.html) | 소켓과 중간 계산 검사 | 선택한 게이트 근처에 수식 하나만 표시 |
| [문서·소스] [Unreal Blueprint](https://dev.epicgames.com/documentation/unreal-engine/debug-panel-in-the-blueprints-visual-scripting-editor-for-unreal-engine) | 실행 기록과 감시 값 | 사례를 바꿔도 조사 대상을 고정 |
| [문서·소스] [Excel](https://support.microsoft.com/en-us/excel/display-the-relationships-between-formulas-and-cells) | 선행·종속 셀 추적 | 출력으로 들어오는 선만 재귀적으로 추적. 오류 책임을 자동 판정하지 않는다 |
| [문서·소스] [Factorio 회로망](https://direct.factorio.com/blog/post/fff-138) | 연결망 강조 | 무관한 선의 명암만 낮추고 배치를 유지 |
| [문서·소스] [Logisim](https://www.cburch.com/logisim/docs/current/libs/base/poke.html) | 선에서 값 확인 | 선을 선택하면 공급 노드의 단계로 이동 |
| [문서·소스] [CircuitVerse](https://docs.circuitverse.org/chapter7/chapter7-testcircuits/) | 시뮬레이터 안에서 회로 시험 | 사례 판정은 고정하고 선택 사례의 실행만 탐색 |
| [문서·소스] [7 Billion Humans](https://store.steampowered.com/app/792100/) | 다수 작업자의 병렬 실행 | 독립 게이트를 같은 계산층에 배치 |
| [문서·소스] [Infinifactory](https://store.steampowered.com/app/300570/Infinifactory/) | 공장 설계와 조립 과정 관찰 | 재생 중에도 작업대 위치 유지 |
| [문서·소스] [Godot 단계 이동](https://docs.godotengine.org/en/4.4/tutorials/editor/default_key_mapping.html) | 내부 진입과 한 단계 넘기기가 구분됨 | 저장 블록은 항상 한 단계. 외부 입력과 출력만 검사 |
| [문서·소스] [rr](https://rr-project.org/) | 기록을 활용한 역방향 실행 | 순수한 계산 그래프이므로 단계별 회로 복제 없이 최종값과 깊이만 보관 |
| [문서·소스] [shapez 배선](https://shapez.io/wires/) | 신호로 목표 형태를 분석하고 분해 | 회로의 산출물을 조사 출발점으로 삼는다 |

## 무엇을 소리로 남길까

| 근거 | 확인한 내용 | 적용 판단 |
|---|---|---|
| [타인 평가] [Peggle 개발자 인터뷰 보도](https://www.wired.com/2008/02/peggle-creator/) | 연쇄에 따른 음높이 상승 | 깊이가 증가할 때 상승하고 같은 층은 한 번만 발음 |
| [타인 평가] [Balatro 분석](https://teemo.dev/game-design/balatro/systems/audio-design/) | 점수 연출과 음높이·속도 연동에 대한 제3자 분석 | 스크러빙은 무음, 정상 재생은 층 단위로 소리 |
| [문서·소스] [Factorio 사운드](https://www.factorio.com/blog/post/fff-396) | 물체별 조작음과 동시 발음 관리 | 집기·착지·체결·거절을 분리하고 이전 음 끝에 새 음을 대기시키지 않는다 |
| [문서·소스] [Mini Metro / Mini Motorways](https://dinopoloclub.com/support/mini-metro/) | 게임 중 절차적으로 소리를 만듦 | 실제 연산 사건에 맞춰 음 합성 |
| [문서·소스] [Apple 오디오](https://developer.apple.com/design/human-interface-guidelines/playing-audio) | 사용자 조작과 청각 피드백 | 음량과 음소거 존중 |
| [문서·소스] [Apple Feedback](https://developer.apple.com/design/human-interface-guidelines/feedback) | 여러 감각에 걸쳐 같은 의미를 전달 | 무음·동작 줄이기에서도 진행 단계와 판정을 표시 |

## 장면을 다시 비교할 때

**[문서·소스]** [기존 영상 관찰 기록](game-references.md)의 대조 지점은 Logic Arrows 1:40–2:20의 안 닿은 가지, Turing Complete 19:35–20:20의 기대·실제 열, Digital Logic Sim 3:03–3:30의 입력 변화다. 이번에 해당 영상을 새로 재생하지 않았다. 외부 게임의 정확한 타격음 시점, 보간 곡선, 재입력 시 중단 프레임과 추가 후보들의 플레이 영상은 미확인이다.

**[설계자 해석]** 0은 정상적인 신호다. 도착한 0은 검은 선과 숫자, 미래 값은 말줄임표, 미연결은 긴 대시로 구분한다. 같은 회로를 다음 사례로 넘기면서 한 게이트를 계속 지켜보는 것이 이 구분의 핵심 검토 장면이다.
