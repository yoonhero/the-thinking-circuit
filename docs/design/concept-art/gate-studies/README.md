# 게이트 원형에서 출발한 열 가지 시안

**[설계자 해석]** 이 자료는 이전 장면 탐색으로 보관한다. 이후 사용자의 피드백에 따라 연산의 구조와 편집 방식을 기준으로 각 게이트를 다시 그렸다. [후속 시안 검토 결과](../../gates/README.md)

**[문서·소스]** 최종 Svelte MVP의 `PrimitivePiece.svelte`는 `src/lib/core/playfulPieceAssets.ts`에 있는 SVG를 그대로 그린다. 아래 원형표는 그 소스의 여덟 조각을 같은 배율로 렌더한 것이다. 검은 몸체, 움푹 꺾인 연결 다리, □ 입력, 동심원 출력, 끝의 두 줄 각인, 상수 값창까지 대조할 수 있다. [원형표 SVG](original-gates.svg) · [이전 MVP 조사](../../../local/mvp-audit.md)

**[설계자 해석]** 각 장은 원본 게이트를 직접 렌더한 참조 이미지와 장면별 프롬프트로 독립 생성했다. 작업대에서 조작할 때, 회로를 접을 때, 인쇄물이나 입체물로 확대할 때 어떤 특징이 살아남는지 비교한다.

![열 가지 시안 비교](overview.jpg)

| 시안 원본 | 장면과 표현 **[설계자 해석]** |
| --- | --- |
| [01 첫 연결](01-first-connection.png) | 점 격자 위에 입력 다이얼, 상수 곱, 출력을 배치했다. `c = 3` 값창이 × 몸체 오른쪽 아래에 매달려 손댈 곳이 보인다. |
| [02 탐침의 확대경](02-probe-loupe.png) | ReLU의 위로 꺾인 몸체를 따라가면 확대경 안에 출력 0과 탐침이 겹친다. 플레이어가 적은 −1은 그 바로 옆에 남긴다. |
| [03 이름 붙인 회로](03-named-circuit.png) | 펼친 종이에서는 `b + ReLU(a − b)`의 배선을 따라갈 수 있다. 접힌 면에는 이름 `max2`와 조각의 축소 실루엣이 보인다. |
| [04 역전파 트레이싱지](04-return-pass.png) | 이항 곱셈의 같은 두 선 위에 반투명지를 포갰다. 붉은 점선 화살표가 각 입력으로 돌아가며 기울기의 진행 방향을 보여준다. |
| [05 제곱의 곡률](05-square-print.png) | 제곱 몸체 안쪽의 U 곡선을 넓게 비우고, 바깥으로 퍼지는 판화 선으로 곡률을 반복했다. |
| [06 활자의 조각 서랍](06-parts-drawer.png) | 종이 칸막이에 조각 다섯 개를 눕혔다. 상수 연산에는 값창이 매달리고, ReLU와 제곱은 몸체만으로 구별된다. |
| [07 야간 비교 계측기](07-night-bench.png) | 두 입력을 받는 `max`의 벌어진 입과 동심원 출력을 어두운 계측 화면에 옮겼다. 선택된 입력과 출력에 같은 값이 보인다. |
| [08 보상의 복도](08-reward-corridor.png) | 발판 앞면에 `+c` 조각을 달았다. `c = 1` 값창과 발판으로 이어진 붉은 길이 이 복도에서 무엇이 보상을 주는지 보여준다. |
| [09 하나의 신호, 두 갈래](09-fanout.png) | 입력 −2에서 갈라진 선이 ReLU와 제곱으로 이어진다. 두 몸체를 위아래로 읽으면 출력 0과 4가 왜 달라지는지 보인다. |
| [10 덧셈 활자](10-letterpress.png) | 이항 덧셈 조각을 크게 찍었다. 두 사각 입력에서 십자 몸체를 거쳐 한 동심원 출력으로 이어지는 윤곽이 제목과 함께 남는다. |

**[문서·소스]** Svelte의 `sub`는 상수 뺄셈 `x − c`다. **[설계자 해석]** 03의 이항 뺄셈은 기존 빼기 몸체에 이항 덧셈의 두 입력 다리를 결합해 만든 확장이다. 03의 `max2`는 플레이어가 조립한 회로이고, 07의 `max`는 이전 MVP에 있던 단일 게이트다. [캠페인 설계](../../campaign.md)

<details>
<summary>생성에 사용한 원형과 프롬프트</summary>

내장 이미지 생성 도구를 사용했다. 각 시안의 입력 참조는 아래에 적은 게이트다.

**01 첫 연결** · `multiply`

```text
Make one finished 16:9 native macOS indie puzzle GAMEPLAY screen. Working from the supplied original vector render, place this exact scalar multiply part in an ultra-clear, inviting Korean pencil-paper workbench, on an almost invisible premium dot lattice. The composition is a generous horizontal triptych in ONE continuous unboxed canvas: left a small physical input dial with "2", centre one big identical black multiply X with a tiny individually editable attached c = 3 plate, right output brackets around "6". Fine curved cords from the dial to the one square port and from the ring port to the output. Header shows a tiny stacked "nn complete" mark and "첫 연결". Low case strip offers only "전체 검사". Skillfully use a compact horizontal composition for the graph and generous top margin, compact human-scale type on the UI and bold black numbers on the endpoints. Flat orthographic Svelte feel, paper #f7f7f3, rich charcoal, absolutely no bright color. Eliminate all other gates. The gate has ONE left single-input socket, staggered legs, and a lower-right parameter tab. End-user interface, not a cover or a reference sheet.
```

**02 탐침의 확대경** · `relu`

```text
Compose a dramatic 16:9 close-up concept illustration of a Korean player's PAPER PROOF SHEET caught at the moment a negative signal vanishes. Orthographic warm stock, an oversized transparent round optical magnifier offset over the circular OUTPUT terminal, the wire stays registered under the glass, slight believable optical refraction. The sole gate in the picture is the supplied Svelte ReLU component; keep its FLAT then UPWARD elbow-shaped solid body, etched interior outline, ink-colored square left socket on a straight leg and round right terminal on the DOWN-stepped right leg EXACTLY. Keep the whole piece readable, detail under glass is clear. Do not put the gate in a box. One thin vermilion line pulls the eye from the output to a tasteful editorial marginal note with exactly two lines "내 예측 −1" and "실제 신호 0". Left input −1. Nothing else in red. Asymmetrical intimate crop, ink on engineering paper, mild lens shadow; no headers, brand logos, keyboards or hands. The red mark and magnifier should be integral to a striking scene, not a UI schematic.
```

**03 이름 붙인 회로** · 원본 SVG로 배선한 max2

```text
Design one wide landscape 16:9 PAPER ENGINEERING concept of the moment a circuit becomes a reusable named object. A three-leaf accordion folded circuit on a seamless ivory drafting table, viewed from a high but visibly oblique camera. Personable, compact, incredibly precise industrial-graphic sculpture. The main extended leaf carries the literal input reference circuit as a print: small horizontal solid black minus bar, thick black upturned ReLU elbow, full solid black plus, in that order, with the exact square input pins, bullseye output collars, cable forks and relative profiles. Preserve both inputs and the lower bypass from b into plus. A tucked section folds back just enough to show a tiny complete copy with the name "max2" in black type on its visible face, two squares at the left and one ring on the right. Real paper folds and actual rising edges, tangible matte paper, deep crisp cast shadows along the crease, largely grayscale. One extremely elegant composition, no UI chrome, only the name and a,b labels if necessary. Use the original diagram as the printed artwork on the accordion rather than designing different symbols.
```

**04 역전파 트레이싱지** · `binaryMultiply`

```text
Make a quiet 16:9 photographic still life of TWO REGISTERED translucent engineer's tracing sheets for a neural puzzle about backpropagation. The hero object printed ON THE LOWER SHEET is precisely the referenced two-input black multiplication piece: very bold solid X form, the two distinct stepped square-pin connectors at left, solitary ring on the right, twin endmarks and very fine inner contour. Center piece occupies about one third of the image. The upper crinkled translucent sheet is lifted a little at one corner with a small piece of dull drafting tape, ghosting the diagram in pale gray. Two crisp, small, dashed vermilion return arrows point LEFT over the existing left-hand input wires while the black forward path points right. Laboriously printed, sober scientific illustration in black and red on warm white. One margin has only "역전파" and equation "y = a × b" in a small orderly hand. No more equations, no loose digits, no giant headline, no new terminals, no hardware or electronic decoration, no second physical gate. A real translucent print studied from overhead with oblique sidelight; legible and visually tactile.
```

**05 제곱의 곡률** · `square`

```text
One finished 16:9 fine-art mezzotint / woodcut chapter print for a neural circuit puzzle. Exquisite black-ink halftone on natural uncoated pale stock, tactile stipple and incised line. One enormous flat-bottom-of-a-parabola U-shaped reference gate, dominant and icon-like, full silhouette with its two cut arm ends, two stepped thin legs, single square left port and single concentric round right port. KEEP THE UPRIGHT U'S ORIGINAL WIDE GEOMETRY, slim engraved outline and paired registration scratches at each end. Transform only ink texture, not proportions. A restrained set of fine nested contour lines reverberates outside the U like topographic elevation lines, receding to a clean margin; the immediate negative space inside the U must stay legible. One small caption "x²" in the lower right. Black and parchment only. Very different from an interface or diagram, bold hand-printed mathematics, no metallic appearance or circuitry filler. Asymmetric crop of the reverberating contours, preserve the entire gate.
```

**06 활자의 조각 서랍** · 원형표

```text
Create one 16:9 analog film still, a museum-grade top-down view of a printer's shallow compartment drawer containing a few genuine NN Complete puzzle pieces. Header and captions in the reference are not objects and must not appear. Treat the given silhouettes as the literal shape tooling for manufactured black phenolic / lead type blocks. In each of FIVE irregularly sized slots present ONE part lying flat, seen with slight physical thickness: the +c with its hanging number plate, straight minus with its hanging number plate, solid thick kinked upward ReLU, deep U-shaped square function, and distinctive open-jaw max combiner with two left stems. Keep each part's *complete* square and circular sockets physically attached, do not turn them into standalone decorative pins. Delicate white engraved paired marks, twin-circle outputs. The tray dividers are warm gray bookboard with small finger scoops, a single empty compartment reveals light dust and a hand-worn rim. Grazing window light from upper left, quiet shadows, analog editorial product photography; pan frame tightly around this satisfying assembled collection. No writing or numbers except the original markings on the pieces. No logos, fake typeset alphabet, game UI, hands, loose wires, neon, or ornamental stickers.
```

**07 야간 비교 계측기** · `max`

```text
Art-direct a 16:9 alternate game view as a vintage precision laboratory oscilloscope at night. An almost-black indigo screen, softly scratched curved glass and extremely faint calibration graticule. Give the ORIGINAL max gate exactly as traced from this reference a phosphor-ivory outline and subtly filled dark body: distinctive two horizontal prongs on the left with the negative wedge between them, two squares, and the one bullseye output at the right. It faces exactly right. Show the word "max" only inside its taper. Twin distinct thin ivory input traces at static values "2" and "5" on left, one unambiguous output "5" on right. A single amber persistence trail on the greater input is the only vivid hue. Technical, moody, taut horizontal alignment. Full-screen dark interface, very minimal instrument controls, no perspective tilt, no rack of switches or generic Sci-Fi UI. Gate silhouette and etched marks stay sharper than the ghosted traces. Hero image should read as a playable alternative for low light, not a modern SaaS dashboard.
```

**08 보상의 복도** · `add`

```text
Create a sophisticated 16:9 tabletop paper-diorama concept for a reinforcement-learning puzzle. Orthographic isometric composition with THREE locations ONLY: a starting square, a sprung pressure pad in the middle, a simple unoccupied open door at the far end. Bone-white folded paper stage, subtle warm shadows, polished graphite details. A small black pawn has walked back and forth between start and pad; one thin red return trail with one clearly directioned arrow shows the wasteful return, the door is untouched. Attached to the FRONT LIP of the pad like a precise mechanical reward counter is the supplied black plus-with-constant gate, prominently readable, retaining the four-arm + silhouette, one square input, one bullseye output, etched little double lines, the physical number plate directly below marked exactly "c = 1". Use the source gate as the recognizable reward mechanism on the stage. Keep scale large enough to visually compare it to the original. Uncrowded landscape, low-angle 3/4 view but ports still clearly visible, restrained story through actual objects and shadow. No UI panels, charts, titles, floating signs, or extra tokens. A polished miniature scene rather than an infographic or photograph of a computer.
```

**09 하나의 신호, 두 갈래** · `relu`, `square`

```text
Wide 16:9 two-color modernist SILKSCREEN print about signal fan-out. Compose this image vertically arranged inside the wide frame: far left a monumental outlined source dial marked "−2". One sinuous black printed line from its round port leads to a single solid junction dot, visibly FORKS into exactly two sweeping, spacious curves with masterful negative space. The upper curve connects to the square input of the EXACT up-kinked solid ReLU from input reference 1, the lower curve connects to the square input of the EXACT solid U-shaped square gate from ref 2. Both retain their right-angle connection legs and output bullseye rings. Upper output number "0", lower output number "4". Bold and airy: emphasize the dramatic fork in the left half and the rhythmic comparison of different gate silhouettes in the right half. Spare warm cream stock, deep black original parts, one muted vermilion ink accent used only as a delicate almost-offset print ghost on the single branch point. Swiss railway-diagram clarity, print edges and slight paper fibre but no UI chrome, title, multiple grids, tube glows, other gates or clutter.
```

**10 덧셈 활자** · `binaryAdd`

```text
Design a compelling wide 16:9 Steam key visual for "nn complete". Art style: 1970s black letterpress specimen, VERY CLOSE overhead photograph of precisely one shallow die-cut inked tool on natural cream cardstock, with striking oblique raking light. Build the hero directly from the input artwork: solid balanced cross-shaped body with the double engraved marks at top and bottom, the two sharply stepped leads attached to its LEFT side ending in two concentric SQUARE sockets, and one ROUND bullseye on its RIGHT. Preserve proportions, geometry and terminal count as if laser cut from that exact drawing. Enlarge the assembled gate across the right two thirds. On the left at bottom, set "nn" above "complete" in a confident tightly spaced black lowercase grotesk, large but secondary to the gate. ONE hairline vermilion signal cable enters a left socket from off screen; a black wire enters the second socket. Sparse, physical, heroic black silhouette, a short precise gray cast shadow, an expressive diagonal light stripe but no shiny metal, digital glow or additional gates. Title and object must both remain readable at a small thumbnail. No other lettering, numerals, border, panels or decorative branding.
```

</details>
