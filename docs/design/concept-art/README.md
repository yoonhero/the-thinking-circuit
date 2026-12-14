# NN Complete 컨셉 아트

**[설계자 해석]** 이 페이지의 네 장은 첫 화면 탐색이다. 이후 Svelte 원형의 몸체를 바탕으로, 입력선이 계산의 어느 자리에 들어가는지 보이는 조각을 설계했다. [후속 시안 검토 결과](../gates/README.md) · [Svelte 원형 대조](gate-studies/README.md)

**[문서·소스]** 기준은 최종 Svelte 퍼즐 작업대다. 이전 MVP의 `src/routes/play/puzzles/+page.svelte`에서 화면 구성을, `verification/composite-m1/NN_A_Playable_Collapsed_Static.png`와 `verification/mvp-ui/NN_MVP_Actionboard_Static.png`에서 원형 입력 다이얼, 검은 연산 기호, 가는 곡선 배선의 비례를 확인했다. 두 PNG는 당시 코드의 정적 투영이다. [이전 MVP 감사](../../local/mvp-audit.md)

**[설계자 해석]** 아래 그림은 내장 이미지 생성 도구로 제작한 시안이다. 작업대에서는 숫자와 선을 먼저 읽을 수 있게 종이 질감을 약하게 두고, 키아트에서만 잉크 조각의 두께를 키웠다. [화면 설계](../art-and-screen.md)

## 키아트

![검은 덧셈 조각과 휘어지는 신호선, 왼쪽 아래의 nn complete 로고](key-art.png)

**[설계자 해석]** Svelte 작업대의 덧셈 조각 하나를 화면을 가득 채울 만큼 확대했다. 작은 크기에서는 로고와 더하기 실루엣이 보이고, 크게 보면 선들 사이에서 벗어나는 붉은 신호를 따라갈 수 있다.

## 두 수 정렬 · 반례 탐침

![사례 5에서 R(b) 선을 탐침하자 내 예측 −1과 실제 신호 0이 나란히 보이는 작업대](sort-probe.png)

**[문서·소스]** 사례 5의 입력은 `a = −3, b = −1`이다. 위쪽 뺄셈은 `a − ReLU(a − b)`로 작은 값 −3을 맞힌다. 아래쪽 덧셈은 `ReLU(a − b) + ReLU(b)`로 0을 내므로 큰 값의 **목표 −1**과 어긋난다. [퍼즐 원안](../campaign.md) · [기준 배선도](../sketches/a-paper-ink.svg)

**[설계자 해석]** 플레이어가 선을 고르고 예상값을 제출한 직후다. 입력에서 출력까지 시선을 옮기면 붉은 선, 탐침 값, 열린 마름모가 이어진다. 구현 시 단자 모양은 화면 설계의 □ 입력과 ○ 출력을 따른다. 이 그림의 양끝 단자 일부는 그 규칙과 다르다.

## XOR · 접어 둔 회로 재사용

![두 입력이 compare_swap에 들어가고 hi와 lo의 차가 1이 되는 회로](reuse-xor.png)

**[문서·소스]** 두 수 정렬에서 이름 붙인 `compare_swap`의 두 출력을 빼면 이진 입력의 XOR가 된다. 그림의 사례는 `(1, 0)`이고 **목표 출력은 1**이다. [캠페인 3-2](../campaign.md)

**[설계자 해석]** 회로 이름이 세부 배선보다 먼저 읽히도록 접힌 종잇장에 이름을 크게 적었다. 바깥 단자와 값은 그대로 드러나서, 식을 몰라도 두 신호가 뺄셈으로 들어가는 모습을 따라갈 수 있다.

## 보상과 탈출 · 같은 성공률, 다른 경로

![같은 탈출률을 기록한 두 실험에서 발판을 두 번 밟는 경로와 곧장 탈출하는 경로 비교](reward-corridor.png)

**[문서·소스]** **기준 스크립트 실측(Apple M3 Pro / macOS 27.2)**. 같은 20개 시드에서 300판씩 학습하면 두 보상 모두 20/20 탈출한다. 위쪽 ‘출구 보너스’의 4걸음 경로는 15개 시드의 대표 궤적이고, 나머지 5개는 5걸음이 걸렸다. 아래쪽 ‘걸음 비용’은 퍼텐셜 차이와 출구 보상, 걸음당 비용을 함께 쓴 조건으로 20개 모두 2걸음이다. [실험 조건과 궤적 분포](../rl-and-experiments.md)

**[설계자 해석]** 두 줄의 시작·발판·출구와 탈출 수치를 세로로 정렬했다. 같은 위치를 비교하면 위쪽에만 발판에서 시작으로 돌아오는 붉은 호가 남는다.

<details>
<summary>이미지 생성 프롬프트 원문</summary>

**key-art.png**

```text
Use case: stylized-concept. A landscape 16:9 Steam key-art concept for the indie neural circuit puzzle game NN Complete. Art directed like a late 1960s Swiss modernist mathematics exhibition print and the final Svelte workbench of this game. Pure warm white paper #f7f7f3 and dense near-black ink #121217, one very precise vermilion #e94735 accent. The hero image is an enormous graphic printmaker's plus sign as a physical die-cut piece of black paper, slightly raised with a razor-thin contact shadow; a loose fan of elegant parallel curved black signal wires approaches its left edge from little square and hollow round terminals, some wires spiral once and a SINGLE red probing wire takes a divergent route. A smaller squared ReLU ramp and tiny diamond case marks repeat in the circuit. Beautiful tension between huge black mass, tiny terminals, generous ivory negative space, one red branch. Wide asymmetric composition, typography and graphic interlock without touching: the game title alone in lower left or upper left, spelled exactly "nn" on one line and "complete" on the next, in powerful compact lowercase black grotesk, arranged as in a two-line mark. No other text. Strong silhouette and tactile elegance at thumbnail size. Keep pieces frontal/orthographic; a printed construction from a serious playful device, no motherboard, no conventional neuron diagram, no brain illustration, no AI motifs, no gradient, no scenery, no hardware, no binder, no frame. One finished edge-to-edge graphic, no mockup surround.
```

**sort-probe.png**

참조 이미지 순서: `a-paper-ink.svg`의 PNG 렌더, `NN_A_Playable_Collapsed_Static.png`.

```text
Use case: ui-mockup. Redesign reference image 1, the correct gameplay wire sketch, into a beautifully art-directed native 16:9 game screen for NN Complete, retaining the actual topology, case state, input/output values and wire highlight of image 1. Reference image 2 is the historical Svelte prototype: use its two-line lowercase "nn / complete" mark, double-ringed circular numeric sources, tiny square input and round output sockets, boldly sculpted black arithmetic glyphs, poised curves, bracketed outputs and generous paper around every part. Take all puzzle semantics from reference 1. It is the moment AFTER the player probed a wire and made a prediction. Keep everything flat, precise and beautifully print-like, warm ivory #f7f7f3 with nearly invisible dot lattice, black ink, no shadow except tiny ink impression, small mono numerals, modern Korean grotesk UI. Header "두 수 정렬". Header control glyph tray compact. In center preserve five nodes / ten connections in original image 1. Upper output lo: −3, target −3. Lower output hi: 0, target −1. Source a = −3 and b = −1. The ONLY red wire is output of the LOWER ReLU node R(b) leading to lower input of plus. Put one readable paper tag on it, exact two lines "내 예측  −1" and "실제 신호  0". No tooltip on other nodes. Bottom narrow case strip exact "◆ ◆ ◆ ◆ ◇ ◇", focus the fifth, plus "사례 5", "4/6", "전체 검사". Strong visual focus: probe tag and its red cable, a single red outlined hi result; all other ink black including title, toolbar, buttons and brand. Numerical accuracy, sparse black miniaturised electrical connectors, a few crisp labels; avoid filler prose, footnotes, sidebars, extra wires/buttons and vignette. Full bleed orthographic game canvas with no device or gallery surround.
```

최초 출력에 적용한 수정 프롬프트

```text
Precise local correction to this exact concept render. Change the source of ONE thin black wire in the upper right of the board. Currently a thin black wire curves UP FROM THE PLUS OUTPUT into the lower left square socket of the upper-right MINUS, falsely implying lo=a-hi. Completely erase that erroneous upward wire. Instead draw a new thin black curved line from the white round output socket immediately to the RIGHT OF THE UPPER SQUARE ReLU symbol (the upper ramp square just after the first subtract on the centerline), swooping upward through the large empty space ABOVE the plus node and into the lower input socket of the upper-right minus. Make the new line take a conspicuously high arc, clearly separated from the plus with empty paper between it and the plus and its terminals. The round output on the upper ramp now forks into TWO lines, one continues to plus as before and the new line arches UP to rightmost minus. Only ONE wire should leave the plus output, leading DOWN to hi. This implements lo=a−ReLU(a−b) and hi=ReLU(a−b)+ReLU(b). All other pixels, labels, the red cable, remaining wires, all five nodes and all math values and symbols should stay as in the supplied image. Flat frontal game screen. This is a localized topology repair, maintain styling, scale, all Korean text, typography, palette, shape, framing.
```

**reuse-xor.png**

참조 이미지 순서: `NN_A_Playable_Collapsed_Static.png`.

```text
Use case: ui-mockup. Transform this archived NN Complete Svelte grayscale game screen to a NEW puzzle demonstrating the imported, player-named circuit "compare_swap" reused to compute XOR. Keep the reference's small stacked nn / complete mark, characteristic paper-ink typography, round input dials, wires that dock in square input and round output sockets, brackets around result, wide unhurried horizontal layout. Create the almost magical feeling that a complicated thing I built now fits inside a single beautifully labeled component: large folded comparator like a precision ink block or folded index card, a little dog-ear corner and a tiny generic emboss of a circuit on its body, plain exact name "compare_swap" engraved legibly. One sparse panoramic game frame on warm white dot grid; clean black geometric type, mono numerals. All black and ivory; successful case and graph, no red at all. Top heading exactly "XOR", little chapter code "3-2". Topology: two separate left source dials x=1 and y=0, each wire directly to one of only two left square input sockets of the folded comparator. Its TWO distinct right-hand output sockets are vertically stacked: upper "hi" has value 1 and lower "lo" has value 0. Route those two outputs left-to-right into the two separate upper/lower inputs of a bold subtract component (thick minus silhouette), output 1 goes via one solitary wire to right hand bracket [ 1 ]. Under subtract write the formula "hi − lo". That is the entire diagram: five wires. Let different levels of graphic weight make this a desirable game screen. Bottom frozen test strip "◆ ◆ ◆ ◆", "4/4", button "전체 검사". Do not duplicate any values or create dummy branches, do not draw comparison arrows between the outputs. No photographed desktop, device, 3d effects, gradients, browser controls, marketing copy or footnotes. Full bleed 16:9 landscape.
```

**reward-corridor.png**

참조 이미지 순서: `NN_A_Playable_Collapsed_Static.png`.

```text
Use case: ui-mockup. Transform this historical Svelte circuit workbench into NN Complete's chapter 5 reward experiment results screen: retain the stacked tiny nn / complete mark and precise instrument-like Korean header, the vast softly dotted warm ivory paper, restrained fine black ink and bold geometric marks. Design a stunning quiet 16:9 comparison of two trajectories in a three-cell corridor. The two runs BOTH escape on 20/20 evaluation seeds but movement reveals what the agent learned. Header "보상과 탈출". Two spacious aligned horizontal rows, same three stations at exactly the same x positions in each row. Use simple black glyphs to distinguish start = ring, pressure pad = sprung horizontal platform, exit = open door. Shared column labels "시작", "발판", "출구". Top row title "출구 보너스", its exact route in readable large monospaced type "0 → 1 → 0 → 1 → 2", a restrained raised loop between the first two stations showing the detour; make just the returning leg of the discrepancy vermilion, the rest black. Bottom row title "걸음 비용", its exact route "0 → 1 → 2", a clean direct path in black all the way to the exit. At the far right of both rows use the same crisp large black "20/20" with one shared column label "탈출". Two thin horizontal rules and barely visible dot grid. Footer in tiny black type "같은 시드 20개 · 300판 학습". Dominant image is the repeated three-stop corridor and the striking contrast of the return leg versus the uninterrupted line. Generous white space, beautiful editorial proportions, genuine game exploration screen rather than a data dashboard. No additional labels, charts, bars or percentages, arbitrary wiring, duplicated numbers, texture clutter, icons in headers, seal, page number, sidebars, panels, badges, monitor surround, red typography, or dark theme. End at paper edges.
```

최초 출력에 적용한 수정 프롬프트

```text
Precisely edit this existing rendered UI image. Only erase the entire irrelevant tiny top-right header inscription "인증한 회로 재사용 → total", replacing those characters with the same plain pale background. The top right should be completely empty. Keep the black top horizontal rule at full length. Keep the entire remaining image intact, including all Korean titles and labels, the exact two trajectories and counts 20/20 twice, the top trajectory in black with one red return arc and the bottom trajectory in solid black, three glyphs, footer, paper grain and framing. No new text.
```

</details>
