# 짧은 캠페인 네이티브 검증

**[문서·소스] 2026-12-13 후속**　[첫 조작 점검과 수정 전후](tutorial-walk-2026-12-13.md)에 첫 연결, 빼기 순서 수정, 정렬 힌트와 XOR의 최신 화면을 기록했다. 아래는 최초 구현 당시의 검증 기록이다.

2026-12-13 · [실행 계획](../../plans/short-campaign.md) · [문제 정의](../../core/judge.cpp) · [조작 안내](../../app/tutorial.cpp) · [작업본과 저장](../../app/session.cpp)

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1)**　Release 작업대 `e0cba29d6d30`, 캠페인 검사 `fd4c50e6fd51`. 첫 실행과 중간 복원은 작업대 실행 파일에서, 문제 선택 창은 비표시 AppKit에서, 진행 장면은 제품 편집기에 SDL 이벤트를 전달해 Metal에서 캡처했다. 전체 회로 이름 ‘차곡차곡’은 저장 동작에 전달했다. 시스템 마우스·키보드, 실제 두벌식 입력, 스피커, 화면 표시 지연은 이번 검사 범위에서 제외했다.

## 플레이 경로

**[문서·소스]** 첫 화면에서 숫자 옆 작은 원을 오른쪽 네모까지 끈다. Space로 모든 사례를 검사한다. 통과한 뒤 오른쪽 아래에 뜨는 다음 문제 버튼으로 진행한다. 제목을 눌러 안내를 접거나 다시 열 수 있다. 입력 쌍 버튼과 대괄호 키로 사례를 바꿀 수 있다. 계산 보기는 선택 사항이다.

| 새 캠페인 | 문제와 작업본 |
| --- | --- |
| ![선 하나를 잇는 첫 장면](../../app/results/campaign-2026-12-13/start.png) | ![두 수 정렬 A와 B를 남겨 두고 뉴런 C를 연 모습](../../app/results/campaign-2026-12-13/switch.png) |

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1)**　[캠페인 검사](../../app/campaign_test.mm)에서 1100×720은 동작 줄이기를 켜고 포인터로 오답을 고쳤다. 1440×900은 키보드로 조각을 집고 배선했다. 후자는 힌트를 열지 않고 모두 통과했다. 각 경로에서 검사 결과는 즉시 나왔다.

| 장면 | 확인한 결과 |
| --- | --- |
| 첫 신호 → 두 수의 차이 | 미연결 0/3에서 선 하나로 3/3. [두 입력을 거꾸로 연결하면](../../app/results/campaign-2026-12-13/04-reversed.png) 1/3, 고치면 3/3. |
| 큰 값만 | [입력 (3,1)](../../app/results/campaign-2026-12-13/05-positive.png)에서 2와 2, [입력 (1,3)](../../app/results/campaign-2026-12-13/06-compare.png)에서 −2와 0. [차이를 바로 연결하면](../../app/results/campaign-2026-12-13/07-direct.png) 3/6. 선 하나를 실행 취소하고 다시 이으면 6/6. |
| 두 수 정렬 | [큰 값 회로에서 이어 만들기](../../app/results/campaign-2026-12-13/09-extend.png)로 기존 배선을 유지했다. 작은 출력에 쓸 빼기를 놓고 기존 출력 두 곳에서 분기해 [6/6](../../app/results/campaign-2026-12-13/10-sort.png). 원래 큰 값 작업본의 통과 상태도 유지됐다. |
| 서로 다르면 1 | 이름을 붙인 정렬기에서 [(0,1)](../../app/results/campaign-2026-12-13/12-pair.png)과 [(1,1)](../../app/results/campaign-2026-12-13/13-equal.png)을 검사 전에 비교했다. 큰 값만 내보내면 3/4, 반대로 빼면 2/4, [큰 값에서 작은 값을 빼면 4/4](../../app/results/campaign-2026-12-13/16-xor.png). [선형식의 한계](../../app/results/campaign-2026-12-13/17-why.png)는 통과 후 선택해서 열었다. |
| 계산 보기 | [저장 블록의 두 출력](../../app/results/campaign-2026-12-13/14-probe.png)을 한 층에서 조사했다. [입력으로 되감으면](../../app/results/campaign-2026-12-13/15-rewind.png) 두 값이 …로 돌아가며 조립 중 값은 표시되지 않았다. |

## 작업본과 복귀

**[문서·소스]** 제목 옆 작업본 문자를 누르면 문제별 A·B·C를 고를 수 있다. 아래쪽 복제 버튼은 현재 작업본에서 비어 있는 슬롯으로만 복제한다. [다시 시작](../../app/results/campaign-2026-12-13/restart.png)은 현재 문제와 슬롯을 확인한 뒤 그 작업본만 초기화한다. 보관함은 공용이다. 새 `campaign.json`이 모든 문제와 보관함을 기록하며, 기존 `workbench.json`은 읽거나 이관하지 않는다. 환경 설정은 `settings.json`을 계속 사용한다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1)**　작업본별 실행 취소·다시 실행, 복제본의 새 이력, 다른 문제 왕복, 통과 표시와 초기화, 저장 실패 후 원본 복구와 재시도를 검사했다. 재실행하면 현재 그래프와 마지막 검사 그래프를 복원하고 재판정한다. 실행 취소 이력은 재실행 시 비운다. 보관한 정의를 지운 뒤에도 배치된 정렬기와 XOR 통과 상태가 남았다. 아래는 정렬기의 입력만 연결한 시점에 쓴 파일을 별도 작업대 프로세스에서 연 화면이다.

![정렬기의 두 입력이 연결되고 최종 출력이 비어 있는 작업본을 복원](../../app/results/campaign-2026-12-13/resume.png)

## 회귀 검사

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1)**　Release CTest 18개를 각각 3회 실행해 54/54 통과했다. 별도 Debug 코어의 그래프·판정 검사도 2/2 통과했다. [판정 검사](../../core/judge_test.cpp)에서 선 비용이 최대인 정렬기를 쓴 XOR의 비용 11과 완성 회로 통째로 붙이기 거부를 확인했다. [문제 목록](../../app/focus_test.mm)의 복제와 복귀, [세 수 정렬](../../app/library_test.mm)의 기존 재사용 경로, 검사 버튼에서 사례로 가는 역방향 Tab 이동도 검사했다.

```sh
cmake --build app/build -j 10
ctest --test-dir app/build --output-on-failure -j 3 --repeat until-fail:3
export SDL_VIDEO_DRIVER=no-video-allowed
app/build/campaign_test --shots /tmp/nnc-native-campaign-1213/release
app/build/focus_test --shots /tmp/nnc-native-campaign-1213/release/panels
app/build/workbench --state-dir /tmp/nnc-native-campaign-1213/clean --shot /tmp/nnc-native-campaign-1213/start.bmp
app/build/workbench --state-dir /tmp/nnc-native-campaign-1213/release/resume --shot /tmp/nnc-native-campaign-1213/resume.bmp
```

**[설계자 해석] 사용자 확인 필요**　처음 보는 사람이 작은 원을 출발점으로 찾는지, 두 입력을 바꿔 음수의 변화를 읽는지, 정렬에서 같은 신호를 재사용하는 이유를 이해하는지는 관찰이 필요하다. 참가자 관찰과 실기기 지연 측정은 보류 상태를 유지한다.
