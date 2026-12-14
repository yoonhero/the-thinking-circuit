# 게임·디자인 레퍼런스

조사일: 2026-11-26. 중심 질문: **예측이 빗나간 뒤, 플레이어는 무엇을 보고 다음 수정을 결정하는가?**

## 조사 방법

- 영상은 `yt-dlp`로 자막(자동 생성 영어)을 받고, 확인할 구간만 저화질로 내려받아 5~6초 간격 장면을 뽑아 보았다. 타임스탬프는 그렇게 **장면과 자막을 함께 확인한 구간**만 적었다. 장면 파일은 저작권 때문에 저장소에 넣지 않았다(작업 사본: `/tmp/nnc-vid/`, 세션이 끝나면 사라진다).
- **소리는 확인하지 못했다.** 내려받은 영상은 화면만 있는 형식이었고, 실황 영상은 해설 음성이 효과음을 덮는다. 효과음 항목은 모두 "미확인"이다.
- 직접 플레이한 작품은 없다(**사용자 확인 필요**). Steam 상점과 리뷰 API는 이 세션에서 접속 시간 초과로 열리지 않았다. 리뷰는 검색 결과에 나온 Steam 토론·리뷰 글로 대신했다.
- 라벨: **[영상 관찰]** 장면을 직접 본 사실, **[타인 평가]** 리뷰·토론·강연자의 주장, **[문서·소스]** 공식 페이지, **[설계자 해석]** 우리 판단.

## 1. 작품과 버전

| 작품 | 확인한 버전·플랫폼 | 본 영상 | 비고 |
| --- | --- | --- | --- |
| Logic Arrows | Steam 데모, 2026-11-10 출시 예정. 시스템 요구사항에 Windows와 SteamOS/Linux만 있음 **[문서·소스]** [Steam](https://store.steampowered.com/app/4210250/Logic_Arrows/) | Logical Mechanic, "D: Such Logical Arrows", 2026-11-01 업로드, 데모 첫 플레이 [YouTube](https://www.youtube.com/watch?v=_wDzJUYY_Gg) | macOS 미지원. 우리 개발 Mac에서 직접 해 볼 방법을 찾지 못했다 |
| Turing Complete | 2021-10-02 Steam 앞서 해보기 시작, 아직 앞서 해보기. 공식 공지에 다음 대형 판을 "2.0"이라 부른다는 언급이 있다 **[타인 평가: 검색 요약]** [공지](https://steamcommunity.com/app/1444480/announcements/). macOS 판이 있으나 macOS 26에서 실행 직후 꺼진다는 사용자 보고가 있다 [토론](https://steamcommunity.com/app/1444480/discussions/0/601916423125859492/) | The Snowy Ruby, "Turing Complete \| First time playing", 2026-10-30 업로드 [YouTube](https://www.youtube.com/watch?v=BkEsvIMM2pU) | 영상 속 판 번호 미확인 |
| Digital Logic Sim | v2.1.6 (2025-05-05), Windows·macOS·Linux **[문서·소스]** [itch.io](https://sebastian.itch.io/digital-logic-sim). v1은 AND·NOT 두 칩으로 시작, v2는 NAND 하나로 시작 [v1 페이지](https://sebastian.itch.io/digital-logic-sim-v1) | Sebastian Lague, "Exploring How Computers Work", 2020-11-16 [YouTube](https://www.youtube.com/watch?v=QZwneRb-zqA) | 영상은 **v1 개발판**이다. 현재 v2와 시작 부품이 다르다. 퍼즐 게임이 아니라 목표 없는 샌드박스다 |

## 2. 세 순간 비교

### 2.1 첫 부품을 놓는 순간

| 작품 | 장면 위치 | 플레이어 행동 | 화면 반응 | 라벨 |
| --- | --- | --- | --- | --- |
| Turing Complete | 11:00–11:20 "Humble Beginnings" | 입력과 출력이 이미 선으로 이어진 판에서 왼쪽 메뉴의 Input을 켠다 | 입력·출력 점이 빨강에서 초록으로 바뀌고, 아래에 "Well done! Let's go to the next level."과 노란 Next level 버튼 | [영상 관찰] |
| Logic Arrows | 0:28–0:40 | 고양이 안내자의 지시대로 화살표를 골라 Source에서 Target까지 한 줄로 놓는다 | 신호가 닿은 화살표 칸이 밝은 빨강으로 채워지고, 닿지 않은 화살표는 어두운 빨강 윤곽으로 남는다 | [영상 관찰] |
| Digital Logic Sim | 3:03–3:30 | 왼쪽 입력 두 개를 AND 칩에 잇고, 입력을 클릭해 켠다 | 켠 입력과 거기서 나간 선이 빨강, 꺼진 선은 검정. 두 입력이 모두 켜져야 출력 점이 빨강 | [영상 관찰] |

**[설계자 해석]** 세 작품 모두 첫 순간에 "값이 선을 따라 흐른다"를 **선 자체의 색**으로 보여준다. 숫자나 표보다 먼저다. NN Complete는 값이 실수라서 켜짐/꺼짐 두 색으로는 부족하지만, 첫 퍼즐에서는 "값이 도착했는가"를 선의 진하기로, 크기를 선 옆 숫자로 나눠 보여줄 수 있다.

### 2.2 예측이 빗나간 순간 (중심 질문)

| 작품 | 장면 위치 | 플레이어의 예측과 행동 | 빗나간 것을 알려준 단서 | 다음 수정 | 라벨 |
| --- | --- | --- | --- | --- | --- |
| Logic Arrows | 1:40–2:20 | Source 하나에서 여러 Target으로 신호를 "나눌 수 있다"고 예상하고 그렇게 놓는다. 자막: "I somehow thought we were able to split the signals up" | 신호가 닿은 경로만 밝은 빨강으로 채워지고, 그 너머 화살표는 어둡게 남는다. 도달하지 못한 Target이 그대로 보인다 | 경로마다 Source를 따로 쓰도록 다시 깐다(2:00 장면에서 어두운 가지를 밝은 경로로 바꿈) | [영상 관찰] |
| Logic Arrows | 8:30–9:40 | Detector가 아무 쪽에서나 신호를 받는다고 생각하고 옆에 붙인다. 자막: "I feel like I'm missing something obvious" | Detector 노란 칸이 켜지지 않는다. 안내 문구 "only accepts the signal from one side"가 화면 왼쪽에 계속 떠 있다. 오른쪽 아래 부품 칸에 마우스를 올리면 동작 설명(활성 조건, 활성 시 동작)이 뜬다(9:35 장면) | 방향을 돌려 Detector 정면으로 신호를 보낸다 | [영상 관찰] |
| Turing Complete | 19:35–20:20 "NOR Gate" | 앞 레벨과 같은 회로를 만들면 된다고 생각한다. 자막: "I just accidentally made the wrong circuit" | 화면 아래 진리표: Input 0, Input 1, Desired output, Current output이 열마다 빨강/초록 점으로 나란히 있다. Current output 줄이 Desired 줄과 다른 열이 보인다 | NAND 세 개 뒤에 NOT 표시 부품을 이어 출력을 뒤집는다(장면상 부품 이름만 확인). 표가 맞자 다음 레벨(AND Gate) 대화창이 뜬다(20:15 장면) | [영상 관찰] |
| Turing Complete | 40:05–41:05, 49:20–50:20 "Logic Exam" | 여러 회로를 연속 시험받는다. 안내문: 실행할 때마다 녹색 또는 빨간 표시를 받고 History 칸의 5개 중 4개가 초록이면 통과 | History 칸 5개 점에 빨강·초록이 섞여 쌓인다(49:20 장면: 빨강·초록 교차). 툴바의 XOR 버튼에 마우스를 올리면 그 게이트의 진리표가 작은 창으로 뜬다 | 플레이어가 "it's inverted AND gate"라고 말한 뒤(49:41) 회로를 다시 만든다 | [영상 관찰] |
| Digital Logic Sim | 12:00–12:40 | 4비트에서 맨 왼쪽 비트가 부호라고 예상한다. 자막: "I always assumed that this last spot was used to indicate the 'sign'". 7과 −7을 더한다 | 4비트 가산기의 출력 표시가 0이 아니다. 화면이 손글씨 계산으로 바뀌어 0111 + ? = 0000을 거꾸로 풀어 간다 | 2의 보수를 유도하고, 가산기 앞에 XOR 4개를 붙여 뺄셈기로 고친다(14:59–15:30) | [영상 관찰] |

#### 비교: 무엇을 보고 수정을 결정하는가

| 단서 | Logic Arrows | Turing Complete | Digital Logic Sim |
| --- | --- | --- | --- |
| 값이 끊긴 지점 | 경로의 밝기가 끊기는 칸 | 선 색(켜짐/꺼짐) | 선 색(켜짐/꺼짐) |
| 기대와 실제의 비교 | Target 켜짐 여부 하나 | 사례마다 **Desired와 Current를 같은 열에 나란히** | 플레이어가 머릿속 기대와 출력 숫자를 직접 비교(게임은 기대값을 모름) |
| 누적 기록 | 없음(확인 못 함) | History 5칸 | 없음 |
| 부품 규칙 확인 | 안내 문구, 부품 칸 툴팁 | 툴바 게이트 툴팁에 진리표 | 칩 이름 |
| 효과음 | 미확인 | 미확인 | 미확인 |

**[설계자 해석]**

1. 세 작품 모두 "어느 부품이 틀렸다"를 지목하지 않는다. 화면은 **기대와 실제가 갈라진 위치**(끊긴 경로, 다른 열)를 보여주고, 원인 추정은 플레이어 몫이다. 이는 1차 검토의 결정("처음 틀린 노드 자동 표시 보류")과 맞는다.
2. 수정을 이끈 단서는 대개 **부품 규칙의 재확인**이었다. Logic Arrows의 Detector 안내, Turing Complete의 XOR 툴팁이 그렇다. 플레이어의 예측은 부품 하나의 규칙을 잘못 알아서 빗나갔다. NN Complete에서는 ReLU의 0 근처, 뺄셈의 순서처럼 규칙을 잘못 알기 쉬운 부품에 "그 부품 하나의 입력→출력 표"를 바로 열어 보는 장치가 필요하다.
3. Turing Complete의 **Desired/Current 나란히 놓기**가 사례 단위 비교에 가장 빨랐다. 이전 MVP의 "입력 → 내 출력 → 목표"와 같은 생각이다. 계승 판단을 지지한다.
4. Digital Logic Sim에서 가장 깊은 수정(2의 보수)은 게임이 아닌 **영상 제작자의 손 계산 화면**이 이끌었다. 게임이 목표값을 모르니 반례도 없다. 퍼즐 게임으로서 NN Complete는 반례를 게임이 제공해야 한다.

### 2.3 만든 회로를 더 큰 장치에 쓰는 순간

| 작품 | 장면 위치 | 플레이어 행동 | 화면 반응 | 라벨 |
| --- | --- | --- | --- | --- |
| Digital Logic Sim | 3:55–4:20, 10:26–11:30 | AND+NOT을 만든 뒤 아래의 Create를 눌러 NAND로 묶는다. 나중에 XOR·AND·OR로 만든 전가산기에 이름 "ADDER"를 붙이고, 새 칩 "4BIT ADDER" 안에 ADDER 네 개를 놓아 carry를 사슬로 잇는다 | 묶은 칩이 화면 아래 부품 줄 끝에 이름으로 추가된다(CREATE AND NOT NAND OR XOR ADDER). 새 칩 안에서 ADDER는 이름 붙은 초록 상자로 보이고 내부는 숨겨진다 | [영상 관찰] |
| Logic Arrows | 10:10–11:00 (레벨 10) | 화살표 묶음을 E로 선택해 C로 복사하고, 회색 틀 안에 V로 붙여 넣는다 | 안내: 붙여 넣은 묶음이 메인 메뉴에서 쓸 수 있게 된다. 이후 "Maps" 메뉴와 새 빌드 탭이 열린다 | [영상 관찰] |
| Turing Complete | 이 영상의 해당 구간 미확인 | — | 공식 소개: NAND에서 다른 게이트를 만들고, 이를 부품·아키텍처·어셈블리로 쌓는다 **[문서·소스]** [turingcomplete.game](https://turingcomplete.game/) | 장면 미확인 |

**[설계자 해석]** Digital Logic Sim의 묶기는 **이름 붙이기와 부품 줄에 추가하기가 한 동작**이다. NN Complete의 "회로에 이름을 붙여 다시 쓴다"의 가장 짧은 형태다. 이전 MVP는 접힌 조립체가 Affine2×2 하나뿐이었다. 새 설계에서는 플레이어가 통과한 회로를 직접 이름 붙여 부품 줄에 넣게 한다.

## 3. 다른 사람의 평가

| 주장 | 출처 | 라벨 |
| --- | --- | --- |
| Turing Complete는 입력과 기대 출력 목록 외에 방향 제시가 거의 없어, 시행착오로 통과해도 이해했다는 느낌이 들지 않는다 | [Steam 토론 "How does one get started"](https://steamcommunity.com/app/1444480/discussions/0/3763355849155940571/) | [타인 평가] |
| 같은 작품의 진리표 표기가 관례와 달라 전공자도 헷갈린다 | [Steam 리뷰](https://steamcommunity.com/profiles/76561197970566201/recommended/1444480) | [타인 평가] |
| 리뷰를 모은 요약: 교육 가치는 높지만 후반 난이도 곡선이 가파르고 안내가 부족하다 | [niklasnotes 요약](https://niklasnotes.com/dashboard/game/45824/turing_complete) (자동 요약, 원 리뷰 미확인) | [타인 평가] |
| 대학 강의에서 Turing Complete 과제를 디지털 논리 실습에 맞춰 바꿔 쓴 사례 | [ASEE 논문](https://peer.asee.org/enhancing-student-understanding-of-digital-logic-and-computer-architecture-through-turing-complete-game-challenges.pdf) | [타인 평가] |
| Logic Arrows 리뷰 | 검색 결과가 이름 비슷한 모바일 게임뿐이었다 | **미확인** |

**[설계자 해석·이전 제안]** 이 비판에 대한 대응으로 예상값을 먼저 적는 장치를 제안했다. **[문서·소스]** 2026-11-25 사용자 후속 수정으로 예상값 입력은 후속 디버깅 확장으로 미뤘다. 현재는 목표·실제 출력의 비교와 선택한 선의 값으로 바로 수정하게 한다. 이 판단 변경은 위 관찰·평가의 내용을 바꾸지 않는다. [현행 UI](../design/ui/README.md)

## 4. 회로 게임 밖의 사례

### 4.1 Opus Magnum: 여러 해법을 더 다듬고 싶어지는 이유

| 관찰 | 출처 | 라벨 |
| --- | --- | --- |
| 레벨을 끝내면 비용·사이클·면적 세 히스토그램에 내 해법의 위치가 다른 플레이어 분포 위에 표시된다 | [Steam 토론](https://steamcommunity.com/app/558990/discussions/0/1742229167201633990/) | [타인 평가] |
| 셋을 동시에 최소화하기는 대개 불가능하다. 면적과 비용은 자주 같이 움직인다 | [Steam 가이드 "How to golf your solution"](https://steamcommunity.com/sharedfiles/filedetails/?id=1176971049) | [타인 평가] |
| 한 플레이어는 자기 해법이 멋있다고 생각했는데 그래프에서 면적이 나쁘게 나오자, 더 나은 해법을 보는 방법을 묻는다 | [Steam 토론](https://steamcommunity.com/app/558990/discussions/0/3196989600453739770/) | [타인 평가] |
| 반대로 셋 중 무엇에도 최고는 아니지만 고루 좋은 해법을 인정할 종합 점수가 없다는 불만 | [Steam 토론](https://steamcommunity.com/app/558990/discussions/0/1621724915788270512/) | [타인 평가] |
| Zach Barth: GIF 내보내기가 게임이 인터넷에서 퍼지는 데 도움이 됐다(2:52). 히스토그램을 "비동기 멀티플레이"로 부른다(50:24). 퍼즐 난이도는 "bounce"(퍼즐을 열고 풀지 않고 떠난 비율)의 급등으로 찾아 고친다(1:02:24) | GDC "Open-Ended Puzzle Design at Zachtronics" [YouTube](https://www.youtube.com/watch?v=U4uH1ynH3Rs) (자막 확인, 장면 미확인) | [타인 평가] |

**[설계자 해석]** 다듬고 싶어지는 이유는 **통과한 뒤에 처음 보이는 비교 축**이다. 통과 전에는 맞느냐만 묻고, 통과 후에 "부품 수, 깊이, 학습 단계 수" 같은 축을 보여주면 같은 퍼즐로 돌아올 이유가 생긴다. 종합 점수 불만이 보여주듯 축을 여러 개 두되 하나로 합치지 않는 편이 다양한 해법을 살린다.

### 4.2 Baba Is You: 익숙한 규칙이 새 의미를 얻는 순간

| 관찰 | 출처 | 라벨 |
| --- | --- | --- |
| "WALL IS STOP"을 깨면 벽이 장식이 되고, "WALL IS YOU"로 바꾸면 모든 벽을 한꺼번에 조종해 깃발을 감싸 이긴다(10:30–11:33) | Arvi Teikari, "Talk & Dev: The making of Baba Is You" [YouTube](https://www.youtube.com/watch?v=v7ICYHL5MD4) (자막 확인, 슬라이드 장면 미확인) | [타인 평가] |
| 레벨마다 익숙한 것의 새 배치가 아니라 **새로 깨달을 것**이 하나씩 있게 했다(24:00) | 같은 강연 | [타인 평가] |
| 의도하지 않은 해법(벽 규칙 깨고 직진)은 처음 한 번은 재미있지만 열 레벨에서 되면 지루하다. 초반은 여러 접근을 허용하고 후반으로 갈수록 제한했다(31:39–32:11) | 같은 강연 | [타인 평가] |

**[설계자 해석]** "WALL IS YOU"는 같은 단어(YOU)가 다른 대상과 붙어 새 의미를 얻는 순간이다. NN Complete에서는 같은 회로가 새 자리에 놓일 때 같은 일이 생긴다. 예를 들어 `max` 회로를 처음엔 두 수 중 큰 값으로, 나중엔 ReLU(`max(x, 0)`)나 정렬의 한 단계로, 강화학습에서는 행동 선택(가치가 큰 쪽)으로 다시 쓴다.

### 4.3 Patrick's Parabox: 플레이테스트로 설계가 바뀐 사례

출처: Patrick Traynor, GDC "System-Centric Puzzle Design in 'Patrick's Parabox'" [YouTube](https://www.youtube.com/watch?v=HAvS-RwkjdA) (GDC Vault 페이지는 로그인 필요로 열리지 않음, 자막으로 확인, 슬라이드 장면 미확인). 모두 **[타인 평가]**.

| 시각 | 바뀐 것 | 계기 |
| --- | --- | --- |
| 5:29 | 불필요하거나 너무 어려운 풀이 단계를 빼고, 풀이와 무관한 가능성 공간을 줄였다 | 퍼즐을 "이런 것도 된다"를 보여주는 한 입 크기로 유지하려고 |
| 6:38 | B와 C 사이에 다리 퍼즐을 넣었다. 그래도 다른 테스터가 C에서 막혔다 | 테스터가 C에서 어려워함 |
| 7:36–8:03 | 한 메커닉의 퍼즐 다섯 개를 잘라내고 소개와 강화 퍼즐을 새로 만들었다. 이후 한 테스터가 "이 메커닉에 들어가면 진 상태가 된다"고 오해하자, 그렇지 않음을 보여주는 퍼즐 네 개를 더했다 | 소개가 혼란스러웠음, 플레이어의 잘못된 정신 모형 |
| 11:50–13:52 | 녹화와 소리 내어 생각하기(think-aloud) 플레이테스트를 권한다. 매번 새 테스터, 비전문가, 한 번에 한두 명, 영상을 끝까지 보고 메모한 뒤에 수정 | 퍼즐 부분별 소요 시간과 플레이어의 이론을 들을 수 있어서 |
| 14:24–15:01 | 개발 중 전체 게임 영상 플레이테스트 약 15회. 출시 후 보니 끝까지 한 작은 수정들이 효과가 있었고 더 할 수 있었다 | 출시 후 관찰 |
| 18:12 | 테스터가 시도했지만 안 됐던 방법(클론 상자로 벽에 붙은 상자 빼내기)을 실제 해법으로 만든 퍼즐을 추가했다 | "거의 될 뻔한" 시도 |

같은 내용이 Traynor의 글에도 정리돼 있다: "things almost happen" 순간을 새 퍼즐로, 테스터의 오해를 바로잡는 퍼즐, 대체 해법을 별도 레벨로 [cwpat.me](https://cwpat.me/misc/puzzle-level-idea-strategies/) **[타인 평가]**.

**[설계자 해석]** NN Complete 플레이테스트 방법의 근거로 삼는다. 녹화 + think-aloud, 매번 새 테스터, "거의 될 뻔한" 오답을 기록해 다음 퍼즐의 재료로 쓴다. 특히 Parabox의 "진 상태라고 오해" 사례는 우리 강화학습 퍼즐에서 "에이전트가 고장 났다"고 오해할 가능성과 닮았다. 에이전트가 오가기를 배운 것이 고장이 아니라 보상에 충실한 결과임을 보여주는 장치가 필요하다.

## 5. NN Complete에 주는 시사점 요약

| 시사점 | 근거 | 반영할 문서 |
| --- | --- | --- |
| 값의 도착 여부는 선의 진하기로, 크기는 선 옆 숫자로 | §2.1 세 작품 공통 | art-and-screen.md |
| 사례마다 기대와 실제를 같은 열에 나란히 | §2.2 Turing Complete, 이전 MVP | art-and-screen.md |
| 오류 노드를 지목하지 않고, 부품 하나의 입력→출력 표를 바로 열어 보게 | §2.2 Logic Arrows·TC 툴팁 | art-and-screen.md |
| 예상값 기록은 후속 디버깅 확장으로 보류. 기본 흐름은 즉시 비교·수정 | §3 시행착오 비판에 대한 이전 제안을 2026-11-25 사용자 요청으로 수정 | design/ui/README.md, first-playable.md |
| 통과한 회로에 이름을 붙이는 동작과 부품 줄 추가를 한 동작으로 | §2.3 DLS | campaign.md |
| 통과 후에만 보이는 비교 축(여러 개, 합치지 않음) | §4.1 Opus Magnum | redesign.md |
| 같은 회로가 새 자리에서 새 의미(`max` 재사용) | §4.2 Baba Is You | campaign.md |
| 녹화 + think-aloud, 새 테스터, "거의 될 뻔한" 오답 기록 | §4.3 Parabox | first-playable.md |
| 효과음의 역할 | 확인 못 함 | 사용자 확인 필요 |

## 6. 남은 확인

- 세 작품의 효과음: 성공·실패·연결 때 소리가 있는지, 침묵이 있는지. **사용자 확인 필요**(직접 플레이 또는 해설 없는 영상).
- Turing Complete에서 만든 부품을 다음 레벨에 쓰는 장면의 타임스탬프. 이 영상의 앞 1시간 안에서는 찾지 못했다(**미확인**).
- Logic Arrows의 데모 판 번호와 출시 판의 차이(**미확인**).
- Brett Taylor "Puzzle Game Magic Secrets"([YouTube](https://www.youtube.com/watch?v=B36_OL1ZXVM)), Elyot Grant "30 Puzzle Design Lessons"는 자막만 받았고 읽지 않았다.
