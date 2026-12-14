# 첫 신호부터 XOR까지 처음 조작해 보기

2026-12-13 · [실행 계획](../../plans/short-campaign.md) · [최초 구현](short-campaign-2026-12-13.md) · [작업대 안내](../../app/tutorial.cpp) · [재현 코드](../../app/campaign_test.mm)

**[설계자 해석]** 첫 문제에서 배운 동작을 다음 문제에서 다시 쓸 수 있는지 살폈다. 특히 빼기에서 선을 거꾸로 꽂았을 때의 수정 방법을 마지막 XOR에서도 그대로 쓸 수 있게 했다. [기존 게임 조사](../research/game-references.md)의 한 번에 한 가지 발견, 거의 맞은 답에서 다시 시도하는 흐름을 기준으로 삼았다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1)**　빈 저장 폴더에서 시작했다. 1100×720은 동작 줄이기를 켜고 잘못 집기, 직결, 순서 반전, 반례 확인을 재현했다. 1440×900은 힌트를 열지 않고 키보드로 풀고 XOR 중간에 다시 불러왔다. 작업대에 합성 SDL 이벤트를 전달해 캡처한 Metal 화면과 비표시 AppKit 저장 창을 사용했다. 실제 참가자 관찰과 OS 키보드 입력은 미확인이다.

## 어디서 막히고 어떻게 고치는가

| 장면 | 수정 전 · [문서·소스] | 수정 후 · [문서·소스] |
| --- | --- | --- |
| 첫 신호 | 숫자를 통째로 끌면 두 단자가 포개졌다. ![서로 가린 숫자와 출력](../../app/results/tutorial-walk-2026-12-13/before/01-misdrag.png) | 안내 중 첫 연결 전에는 겹치는 이동을 되돌리고 선을 시작할 원을 짚는다. ![처음 위치와 조작 안내](../../app/results/tutorial-walk-2026-12-13/01-recover.png) |
| 두 수의 차이 | 두 네모 사이로 끌면 이미 선이 있어 거절됐다. ![차단된 맞바꾸기](../../app/results/tutorial-walk-2026-12-13/before/04-tried-swap.png) | 같은 빼기의 서로 다른 두 입력을 맞바꾼다. 놓기 전에는 두 선을 점선으로 보여 준다. ![두 선의 경로와 취소 안내](../../app/results/tutorial-walk-2026-12-13/04-preview.png) |
| 두 수 정렬 | 무엇을 더했는지 문장으로만 물었다. ![수치 없는 정렬 힌트](../../app/results/tutorial-walk-2026-12-13/before/09-hint.png) | 힌트를 열면 큰 수를 만드는 데 쓴 양과 덧셈이 같이 보인다. ![더한 양 2와 1 더하기 2](../../app/results/tutorial-walk-2026-12-13/09-branch.png) |
| 정렬의 마지막 선 | 필요한 차이를 만들고도 분기를 설명했다. ![이미 분기한 뒤에도 같은 설명](../../app/results/tutorial-walk-2026-12-13/before/09-final-wire.png) | 새 차이의 작은 원과 아직 비어 있는 출력만 짚는다. ![마지막 선을 시작하고 끝낼 곳](../../app/results/tutorial-walk-2026-12-13/09-last-wire.png) |
| 서로 다르면 1 | 정렬기를 놓기 전부터 입력 쌍을 바꾸는 버튼이 있었다. ![정렬기를 꺼내기 전의 비교 버튼](../../app/results/tutorial-walk-2026-12-13/before/11-reuse.png) | 방금 붙인 이름으로 트레이의 조각을 안내한다. 두 입력을 연결한 뒤 비교가 열린다. ![차곡차곡을 집도록 강조한 트레이](../../app/results/tutorial-walk-2026-12-13/11-reuse.png) |

## 문제별 확인

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1)**　각 행의 결과는 같은 작업본에 선을 잇고 직접 검사 동작을 실행한 순서다. 각 문제에서 곧장 통과하는 경로도 확인했다.

| 문제 | 시도와 결과 |
| --- | --- |
| 첫 신호 | [새 게임](../../app/results/tutorial-walk-2026-12-13/fresh.png)에서 반대로 끌어도 선이 생기지 않는다. 작은 원부터 끌면 출력 칸 안에 놓아도 연결된다. 미연결 0/3 → 연결 3/3. [0을 보낸 모습](../../app/results/tutorial-walk-2026-12-13/02-zero.png)에서 연결 전의 —와 비교한다. 키보드는 W → Enter → [입력 단자 확인](../../app/results/tutorial-walk-2026-12-13/keys-01-enter.png) → Enter로 잇는다. |
| 두 수의 차이 | [트레이에서 집기](../../app/results/tutorial-walk-2026-12-13/03-tray.png). 한 수만 직결하면 0/3. [기존 선 끝을 빼기로 옮긴](../../app/results/tutorial-walk-2026-12-13/03-difference.png) 뒤 반대로 이으면 [1 − 3 = −2](../../app/results/tutorial-walk-2026-12-13/04-reversed.png)로 1/3. 맞바꾸면 3/3. [다른 입력으로 바꿔도 통과 상태가 유지된다](../../app/results/tutorial-walk-2026-12-13/04-sign.png). |
| 큰 값만 | [입력을 바꿔 −2와 0 비교](../../app/results/tutorial-walk-2026-12-13/06-compare.png). 차이를 직접 더하면 [3 + (−2) = 1, 목표 3](../../app/results/tutorial-walk-2026-12-13/07-direct.png)으로 3/6. 마지막 선을 취소하고 꺾인 조각을 거치면 [6/6과 다음 문제 버튼](../../app/results/tutorial-walk-2026-12-13/keys-08-max.png)이 보인다. |
| 두 수 정렬 | 이전 작업을 복사하고 위쪽 출력에 입력을 직결하면 4/6. 실행 취소 후 힌트에서 [1 + 2 = 3](../../app/results/tutorial-walk-2026-12-13/09-branch.png)과 [3 + 0 = 3](../../app/results/tutorial-walk-2026-12-13/09-branch-zero.png)을 비교할 수 있다. 작은 수를 만들어 연결하면 6/6. [기본 이름](../../app/results/tutorial-walk-2026-12-13/sorting-chip.png)을 쓰거나 [직접 이름을 지어 보관](../../app/results/tutorial-walk-2026-12-13/10-stored.png)할 수 있다. |
| 서로 다르면 1 | 큰 출력만 보내면 3/4. [(1, 1)](../../app/results/tutorial-walk-2026-12-13/13-one-output.png)과 [(0, 1)](../../app/results/tutorial-walk-2026-12-13/13-contrast.png)의 작은 값을 비교한다. [선 끝을 빼기로 옮기고](../../app/results/tutorial-walk-2026-12-13/15-reroute.png) 반대로 빼면 2/4. 두 네모를 맞바꾸면 [4/4](../../app/results/tutorial-walk-2026-12-13/16-xor.png). [선형식의 한계](../../app/results/tutorial-walk-2026-12-13/17-why.png)는 원하는 경우에만 연다. |

**[문서·소스]** [편집기](../../app/editor.cpp)에서 첫 신호·두 수의 차이·큰 값만은 통과 후 검사를 반복해도 저장 창이 뜨지 않는다. 키보드로 통과하면 Enter로 다음 문제에 간다. 명시적인 보관은 ⌘G로 할 수 있다. [키보드 맞바꾸기](../../app/results/tutorial-walk-2026-12-13/keys-16-swap.png)는 빼기의 연결된 입력에서 Enter로 미리 보고 다시 Enter로 확정한다. Esc는 잡은 단자로 돌아가고 ⌘Z는 두 선을 한 번에 복구한다. 경유점, 직각 설정과 선 ID가 유지되며 다른 조각의 입력과 새 선으로는 기존 연결을 덮어쓸 수 없다.

**[문서·소스]** 두 수 정렬의 수치 힌트는 큰 수 출력에서 실제 배선을 거슬러 올라가 확인한다. `b + ReLU(a − b)`와 `a + ReLU(b − a)`에 맞춰 기준이 바뀐다. 다른 구조에는 해당 식을 붙이지 않는다. [저장 창 검사](../../app/composer_test.mm)에서는 통과한 정렬기 이름의 중복 회피와 미검사 회로·부분 회로의 일반 이름을 확인했다.

## 검증 범위

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1)**　Release 실행 파일의 SHA-256 앞 12자 기준 작업대 `86f89f684c6c`, 캠페인 검사 `2223e0923262`, 저장 창 검사 `fe8d0ffb95f1`. Release 18개를 각 3회 실행해 54회 통과했고 Debug 코어 2개도 통과했다. 별도 작업대 프로세스에서 [XOR 조립 도중의 저장본](../../app/results/tutorial-walk-2026-12-13/resumed.png)을 열어 이름, 연결된 두 입력과 비어 있는 최종 출력을 확인했다.

```sh
cmake --build app/build -j 10
ctest --test-dir app/build --output-on-failure -j 3 --repeat until-fail:3
SDL_VIDEO_DRIVER=no-video-allowed app/build/campaign_test --shots /tmp/nnc-tutorial-walk-1213/final
SDL_VIDEO_DRIVER=no-video-allowed app/build/composer_test --shots /tmp/nnc-tutorial-walk-1213/modal-final
SDL_VIDEO_DRIVER=no-video-allowed app/build/workbench --state-dir /tmp/nnc-tutorial-walk-1213/final/resume --shot /tmp/nnc-tutorial-walk-1213/resumed.bmp
```

**[설계자 해석] 사용자 확인 필요**　처음 보는 사람이 도움 없이 원을 찾는지, 큰 수에 더한 양을 작은 수에 재사용할 때 어느 지점에서 힌트를 여는지, 마지막 문제에서 큰 값만 연결한 뒤 두 사례를 자발적으로 비교하는지는 관찰이 필요하다. 두벌식 조합, 물리 입력과 표시 지연은 이번 검사에서 다루지 않았다.
