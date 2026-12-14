# 수학적 구조를 조작하는 시각 언어 조사

**후속 결정(2026-11-25):** 사용자가 불필요한 정보를 과감히 덜어내도록 요청했다. 이 문서는 배경 조사이며, 아래의 maximal한 화면 해석은 현재 제안이 아니다. [정보를 줄인 현재 시안](../design/mathematical-workbench/README.md)을 따른다.

조사일: 2026-11-25. 이번 채팅의 독립 조사다. 다른 채팅의 선호나 구현 결정을 근거로 삼지 않는다. 적용 대상은 NN Complete의 게이트·배선·회로 재사용·실험 화면이다. 기본 외형은 사용자가 지정한 Svelte 원형을 따른다. [새 디자인 제안](../design/mathematical-workbench/README.md)

## 조사 결과

**[설계자 해석]** maximal한 방향은 한 부품에 설명 문장을 계속 붙이는 것보다, **같은 계산을 실루엣·연결·타입·시간·법칙·대칭으로 함께 읽는 것**에서 나온다. 게이트는 굵고 분명하게, 구조는 가는 선과 경계로, 변화는 이력과 비교로 그린다. 아래의 적용 아이디어는 원자료의 기능과 구별한 새 제안이다.

| 시각화 방법 | 확인한 시각 문법 **[문서·소스]** | NN Complete에 적용할 것 **[설계자 해석]** |
| --- | --- | --- |
| 일반 가환 다이어그램 | 대상은 꼭짓점, 사상은 화살표. 두 경로의 합성이 같은지를 비교한다. S1 §6.1의 곱 도식 | 회로 옆에 작은 ‘경로 비교’ 지도. 같은 입출력을 만드는 두 구성의 차이를 찾는다. |
| 스트링 다이어그램 | 대상은 선, 사상은 부품. 직렬 연결은 합성, 나란한 배치는 모노이달 곱이다. S1 표 1·2 | 외형 위에 입력·출력 타입을 얹고, 직렬로 연결하기와 나란히 묶기를 서로 다른 조작으로 만든다. |
| 복사·버리기의 도식 | 유한 곱 구조에는 복사·버리기와 그 법칙이 추가된다. S1 표 8 | 분기는 명시적 COPY 접합부, 버리기는 끝막음. 교차와 합류를 외형으로 구분한다. |
| 배선 도식의 구조적 배치 | Catlab은 사상식의 구조로 배치하며 항등·교환을 선으로 표현한다. S2 | 회로의 의미를 보존하며 정렬하기. 좌표와 배선의 연결 관계를 분리한다. |
| 국소 재작성과 증명 이력 | Quantomatic은 같은 경계를 가진 조각을 교체하고 변형 전후·분기 이력을 보여준다. S3 §2–3 | 선택 영역의 바깥 단자는 고정하고 내부만 치환한다. 여러 해법의 분기를 탐색하고 되돌린다. |
| ZX의 국소 법칙 도식 | 연결된 같은 종류의 spider를 합치는 규칙, 변형 영역을 표시한 그림을 제시한다. S4 | 적용 가능한 법칙을 작은 전후 그림으로 제안한다. 실제 NN 연산에는 별도로 검증한 산술 법칙만 쓴다. |
| 튜링 머신의 테이프 + 상태도 | 읽는 칸과 현재 상태를 동시에 강조하고 한 번에 쓰기·이동·상태 전이를 실행한다. S5 | 현재 값에 더해 ‘어디를 읽고 있는가’와 기억을 보여주는 순차 퍼즐. |
| 튜링 머신의 하위 기계 | JFLAP 튜토리얼은 작은 기계를 부품으로 조합하고 내부를 Focus하거나 부품 단위로 진행한다. S6 | 회로의 접기와 실행의 큰 걸음을 연결한다. 내부 한 걸음/부품 한 번을 구분한다. |
| Cayley 다이어그램 | 원소와 생성원의 작용으로 군의 구조를 드러낸다. S7 | 회전·반사의 연산 순서, 항등으로 돌아오는 길, 역원을 탐색한다. |
| 연산표와 몫의 블록 | Group Explorer는 잉여류별로 칸을 묶으면 반복되는 블록과 몫구조가 드러남을 비교한다. S8 | 이진 연산의 표와 회로를 나란히 놓는다. 데이터가 같은 출력으로 묶이는 구조도 별도 관점으로 관찰한다. |
| 주기 그래프·대칭 물체 | Group Explorer는 Cayley·연산표·주기 그래프·대칭 물체를 같은 군의 여러 보기로 제공한다. S9 | 한 대상을 여러 그림으로 전환하되 같은 원소를 계속 추적한다. 회로와 실행 결과를 분리된 위젯으로 방치하지 않는다. |
| Hasse 다이어그램 | 부분순서의 덮음 관계만 간선으로 남기고 추이 간선은 생략한다. S10 | 선택한 생성원 집합의 포함 관계나 이미 증명한 성질의 관계를 탐색하는 지도. 단순한 레벨 진행 화살표와 구분한다. |
| 텐서 네트워크 | 텐서는 몸체, 인덱스는 다리, 다리의 연결은 인덱스에 대한 합이다. 열린 다리로 결과의 차수를 읽는다. S11 | 행렬/텐서 장의 축·차원·수축을 보이는 부품. 스칼라 신호선과 별도 의미를 갖는 보기로 만든다. |
| Sheet diagrams | 분기하는 면 위에 스트링을 그려 두 모노이달 구조를 표현한다. S12의 Bimonoidal diagrams | 접힌 회로의 경계와 신호 묶음을 얇은 종이 면으로 표시한다. 실제 bimonoidal 의미가 없는 화면에서는 ‘층 표현의 차용’이라고 명시한다. |
| Petri net과 합성 모델 | AlgebraicPetri 예제는 출생·포식·죽음 조각을 배선으로 합쳐 모델을 만든다. S13 Steps 1–3 | 자원·토큰·조건이 있는 장에서 값 전달과 사건 발생을 분리한다. 토큰은 장식 신호 점과 다르게 소모·생성된다. |

## 직접 확인한 장면

**[직접 플레이]** S5의 `binary increment` 예제를 브라우저에서 STEP으로 진행했다. 입력 `1011`에서 읽는 칸의 강조가 이동하고, `right`에서 `carry`로 상태 강조가 바뀌었다. 테이프가 `1010`, `1000`, `1100`으로 바뀐 뒤 `done`이 강조되는 장면을 확인했다. 테이프 헤드는 화면 가운데에 남고 테이프가 이동했다. 이는 시뮬레이터 직접 조작이며 NN Complete 플레이테스트는 아니다. 단계 수와 위치는 [독립 계산 기록](../design/mathematical-workbench/verified-examples.json)의 `turing.snapshots`와 대조했다.

**[문서·소스]** S8의 `Bad example`과 `Good example` 이미지를 브라우저에서 확인했다. 전자는 일부 원소가 표 곳곳에서 흩어져 강조되고, 후자는 재정렬된 표에 같은 색의 작은 사각 묶음이 반복된다. 출처의 의미는 정규부분군의 잉여류와 몫군이다. 모든 임의의 데이터 묶음이 몫군이 된다는 뜻으로 확장하지 않는다.

**[문서·소스]** S1 PDF의 인쇄 쪽 10/표 2, 43/표 8을 렌더해 직접 확인했다. 표 2에는 여러 다리의 부품과 나란한 두 부품, 표 8에는 분기의 결합·교환 및 사상을 통과하는 복사 관계가 있다. 인쇄 쪽 6/표 1과 41/§6.1은 본문·식도 확인했다.

**[문서·소스]** S4의 `Applying the Hadamard rule locally within a bigger diagram` SVG를 흰 배경에 렌더해 확인했다. 바깥 연결을 유지한 점선 영역 안에 서로 다른 내부 구성이 놓인다. S12의 `_images/sheet_diagram.svg`도 렌더해, 반투명 면의 갈라짐과 면 위의 검은 선·접합을 확인했다. 둘 다 외형과 영역 표현의 조사이며 해당 수학 체계 전체를 게임에 구현했다는 뜻이 아니다.

**[문서·소스]** S2의 복잡한 예시 SVG 링크는 확인 당시 404였다. 배치·합성 설명은 본문으로 확인했지만 그 그림은 미확인이다. S3의 Figure 2는 설명을 읽었으나 이미지 직접 확인은 실패했다. JFLAP·Semagrams·Group Explorer의 편집기를 직접 조작한 것은 아니며, 해당 기능은 문서 확인이다. 영상은 이번 조사에서 사용하지 않았다.

## 시각 문법을 섞을 때의 경계

**[설계자 해석]** 다음 규칙을 디자인 사양에 포함한다.

1. 가환 다이어그램의 꼭짓점은 타입/대상이고, 스트링 다이어그램의 꼭짓점은 연산이다. 두 보기는 제목과 경계로 구분한다. 가환 사각형의 화살표에 실행 중인 값이 흐른다고 그리지 않는다.
2. COPY, 두 신호의 병렬 배치, 두 값의 덧셈은 서로 다르다. 일반 모노이달 범주에서 복사와 버리기를 자동으로 얻지 못한다. 스칼라 함수 회로에서는 Cartesian product 해석을 명시한다.
3. `𝟙`은 한 원소 집합인 단위원 대상이다. `A → 𝟙`은 ‘숫자 1을 출력한다’가 아니다. 숫자 c를 내는 상수는 `𝟙 → R`이고 외부 데이터 입력이 없다.
4. 상수 칸을 내장한 더하기는 `R → R`로 보이지만, 내부에서는 이항 더하기의 한 입력을 상수로 채운 것이다. 외부 선이 같은 자리에 연결되면 숫자와 선을 동시에 활성화하지 않는다.
5. 튜링 머신의 상태 전이와 무상태 회로의 함수 평가는 다르다. 기억은 `y_t = x_(t−1)`처럼 이전 값을 읽게 하며, 시간에 1을 더하는 산술 게이트로 그리지 않는다. 되돌아오는 선에는 명시적인 기억·지연이 필요하다.
6. Cayley 지도는 가역적인 군 연산에 사용한다. ReLU와 제곱은 일반적으로 역원이 없다. 편집 undo와 함수의 역함수를 같은 개념으로 표시하지 않는다.
7. 텐서 그림의 선 연결은 수축이다. 같은 선 모양을 데이터 흐름이나 복사의 의미와 무표시로 혼용하지 않는다. 순서를 바꾸는 braid/대칭과, 교차점에서의 곱셈도 구별한다.
8. 수학적 실수에서의 항등식, 유한 사례 통과, 부동소수점 실행의 일치는 서로 다른 근거다. 증명된 법칙의 재작성과 사례 검사를 별도 표시한다. 예: `(10^16 + (−10^16)) + 1`과 `10^16 + ((−10^16) + 1)`은 JavaScript Number 계산에서 서로 다르다.

## 출처와 확인 위치

아래 출처의 확인일은 모두 2026-11-25다. 별도 표기가 없는 사실은 **[문서·소스]**다. 소프트웨어의 현재 유지보수 상태나 프로젝트에 도입할 적합성을 평가한 목록은 아니다.

- **S1. Peter Selinger, A survey of graphical languages for monoidal categories.** [저자 PDF](https://www.mathstat.dal.ca/~selinger/papers/graphical.pdf). §2 인쇄 p.6 표 1, §3 p.10 표 2, §6.1 pp.41–43와 표 8. 내려받은 PDF도 [로컬 자료](sources/mathematical-visual-languages/selinger-graphical.pdf)에 보관했다.
- **S2. Catlab, Drawing wiring diagrams in Compose.jl.** [공식 문서](https://algebraicjulia.github.io/Catlab.jl/dev/generated/graphics/composejl_wiring_diagrams/). Examples → Symmetric monoidal category; identities and braidings. 배치 원리는 [Graphics → WiringDiagramLayouts](https://algebraicjulia.github.io/Catlab.jl/dev/apis/graphics/)도 확인.
- **S3. Aleks Kissinger, Vladimir Zamdzhiev, Quantomatic: A Proof Assistant for Diagrammatic Reasoning.** [논문](https://arxiv.org/html/1503.01034). 2015년 논문의 §2 식 (1)–(7), §3 Figure 2 주변 본문. 그 버전의 포트 순서 제약을 현재 제품 사실로 일반화하지 않는다.
- **S4. The ZX-calculus — A Slightly Longer Introduction.** [공식 튜토리얼](https://zxcalculus.com/intro.html). Reading the rules; Applying the rules → Spotting where to use them. [확인한 국소 변형 그림](https://zxcalculus.com/figures/application.svg).
- **S5. Turing machine visualization.** [실행 페이지와 설명](https://turingmachine.io/). binary increment 예제, What's going on?, Formal definition. **[직접 플레이]** STEP 실행도 확인.
- **S6. JFLAP Building Blocks.** [튜토리얼](https://jflap.org/tutorial/turing/buildingblocks/buildingblocks.htm). Running Turing Machines With Building Blocks; Focus/Defocus; Step By Building Block. [7.1 안내](https://jflap.org/csed/jflap/tutorial/framebody.html)는 기존 튜토리얼과 버전 차이가 있음을 밝히므로, 현 버전 UI를 직접 확인했다는 주장 없이 동작 패턴만 참고했다.
- **S7. Group Explorer, Cayley Diagram Overview.** [제작자 문서](https://nathancarter.github.io/group-explorer/help/gs-cd-intro/). Introduction, What Cayley diagrams do well.
- **S8. Group Explorer, Multiplication Table Overview.** [비교 그림](https://nathancarter.github.io/group-explorer/help/gs-mt-intro/). What multiplication tables do well → Bad example / Good example. [조작 설명](https://nathancarter.github.io/group-explorer/help/tu-mt-manip/)의 Organizing, Highlighting, Cosets도 확인.
- **S9. Group Explorer.** [공식 소개](https://nathancarter.github.io/group-explorer/). Visualization Options와 Homomorphisms; [Getting Started](https://nathancarter.github.io/group-explorer/help/gs-index/)의 Other visualization techniques.
- **S10. SageMath, Finite posets / Hasse diagrams.** [hasse_diagram 정의](https://www.sagemath.org/doc/reference/combinat/sage/combinat/posets/posets.html), [HasseDiagram 클래스](https://doc.sagemath.org/html/en/reference/combinat/sage/combinat/posets/hasse_diagram.html). 덮음 관계·추이 축약의 정의 확인.
- **S11. Tensor Network, Tensor Diagram Notation.** [전문가 프로젝트 문서](https://tensornetwork.org/diagrams/). Tensor Diagram Rules, Identity Matrices, Advantages. 개별 예시 이미지의 직접 렌더는 미확인.
- **S12. Comfort, Delpeuch, Hedges, Sheet diagrams for bimonoidal categories; SheetShow.** [논문 초록](https://arxiv.org/abs/2010.13361), [제작자 문서](https://sheetshow.readthedocs.io/en/latest/yaml_format.html#bimonoidal-diagrams). 논문 본문 쪽·정리 증명은 미확인. 문서의 Bimonoidal diagrams, Typing and labeling, [예시 SVG](https://sheetshow.readthedocs.io/en/latest/_images/sheet_diagram.svg)를 확인.
- **S13. AlgebraicPetri / Topos Institute.** [Lotka–Volterra 구성 예제](https://algebraicjulia.github.io/AlgebraicPetri.jl/stable/generated/predation/lotka-volterra/), Steps 1–3. [Owen Lynch의 제작자 설명](https://topos.institute/blog/2024-10-31-declarative-models-and-collaborative-modeling/), §2 Declarative Modeling의 Semagrams와 합성 모델 설명.

## 다음 검증

**[설계자 해석]** 그림이 많아졌다는 것보다, 플레이어가 **선 교차와 COPY를 구별하고, 상수 창이 차지한 입력을 이해하고, 같은 경계를 유지한 변형을 수행하며, 현재 값과 과거 값을 구분하는지**가 중요하다. 사용자가 만져 본 결과는 아직 없으므로 가독성과 재미는 사용자 확인 필요다.
