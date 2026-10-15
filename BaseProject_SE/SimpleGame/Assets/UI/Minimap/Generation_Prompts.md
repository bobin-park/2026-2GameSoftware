# 미니맵 제작 프롬프트

## markers-small-v4.png (현재 런타임)

Use case: precise-object-edit. Input image is EDIT TARGET minimap marker atlas. Redraw the same eight icons as SMALL-SIZE OPTIMIZED flat hand-inked game UI icons, readable at 12-20 pixels. Remove ALL paper grain, mottling, hairline details, fine double rims, speckles, highlights and shadows. Flat solid earthy fills, one smooth bold dark-brown outline, no cream outer rim. Monkey face simplified to brown head, round ears, cream face, two dark dot eyes and tiny nose; no eyebrows or mouth fine lines. Preserve identity and icon order: top row monkey head, orange paw, red person bust, cyan person bust; bottom row green tree, gray stone, yellow banana, golden four-point star. RED and CYAN busts identical shape. Layout MUST be 4 columns by 2 rows on square transparent canvas, icon centers x=12.5%,37.5%,62.5%,87.5%, y=25%,75%. All icons fit within 16% canvas width AND 16% canvas height around their center, leaving huge transparent gutters; comparable sizes. Each icon isolated with clean transparent alpha, no stray pixels. No text, no backdrop, no frame, no directional arrow. Do not add details that vanish at small size.

도구: 내장 imagegen. 원본 레이아웃의 실제 영역을 MinimapLayout.h에 측정하여 등록했다.
실행 시 각 아이콘을 알파 가중 면적 평균으로 32x32에 축소하고 16px 투명 패딩을 둔
64x64 타일 8개(256x128 atlas)에 배치한다. 미니맵 PNG만 밉맵 필터를 사용한다.

## markers-v3.png (현재 최신)

Use case: precise-object-edit. Image 1 is EDIT TARGET minimap eight-icon atlas. Image 2 is character IDENTITY reference only, not layout. Change ONLY the top-left player arrow into a MONKEY FACE ONLY icon based on image2: warm brown fur, cream face muzzle, round protruding ears, short small forehead, small spiky hair tuft, large off-white eyes with dark pupils and slightly puzzled friendly expression. Simplify into a compact readable head badge, no body, tail, shoulders or arrow. Use same handpainted parchment texture, near-black heavy outlines and thin cream outer rim as other seven icons. Keep it centered in the previous top-left slot, comparable visual weight, generous transparent margins. Preserve all OTHER SEVEN icons unchanged including orange paw, RED HUMAN bust, CYAN HUMAN bust, green tree, gray rocks, yellow BANANA and golden star. Preserve canvas dimensions, 4-column 2-row layout and positions. Actual transparent background, no text, no frame, no extra objects, clean edges without stray red/yellow speckles or halos.

도구: 내장 imagegen. 입력: markers-v2.png 편집 대상, Assets/Sprites/Walk/monkey.png 캐릭터 참고.

## markers-v2.png

Use case: precise-object-edit. Input image is EDIT TARGET: an eight-icon minimap marker atlas. Change ONLY two icons. TOP ROW THIRD: replace red warning triangle with an exact shape duplicate of the TOP ROW FOURTH cyan person bust (same round head, shoulders, proportions, dark outline and cream rim), changing only its cyan interior fill to muted vermilion red. Keep the fourth cyan person unchanged. BOTTOM ROW THIRD: replace round orange fruit and leaf with a recognizable simple curved golden-yellow BANANA icon, dark brown stem/tip, same handpainted paper texture, thick near-black outline and thin cream rim, comparable size/weight centered in its existing slot. Preserve the other SIX icons exactly: player arrow, orange paw, cyan person, green tree, gray stones, golden star. Preserve four-column two-row positions, canvas, margins and fully transparent background. No text, no triangle, no round fruit, no extra icons. Clean transparent gutters without colored speckles, halos or detached fragments.

내장 imagegen 편집. 적과 우호 인간은 요청에 따라 색으로 구분한다. 가장자리 미세한 색 점 정리는 실제 적용 전 확인한다.

도구: 내장 imagegen.

## frame-v1.png

Use case: ui-mockup. Asset: original production MINI MAP FRAME for a cozy woodland hand-inked animal RPG. Input1 environment panel and input2 inventory are authoritative STYLE references. Input3 is a layout reference only, do not copy its frame or map.
Create ONE square hollow wooden frame, front facing, large square opening occupying about 80% width/height. Irregular dark ink contour, warm bark brown wood, narrow inner cream parchment lip, restrained olive leaf accents at two corners, small original carved compass-arrow ornament at top center with NO lettering. Thin readable frame, not heavy ornate or gothic, same thickness/flat handpainted grain as the game's environment UI and inventory. Straight parallel inner edges for clipping rectangular live terrain. Actual center opening FULLY TRANSPARENT (no map, no paper fill), outside also fully transparent. No text, numerals, seed, channel/status bar, buttons, icons inside map, ground, shadows, glossy bevel or 3D. Square canvas 1024x1024 with modest transparent margin. Frame is standalone so code can draw a scrolling map beneath it.

## markers-v1.png

Use case: stylized-concept. Asset: MINI MAP MARKER icon atlas for the same cozy woodland hand-inked animal RPG as image1 (style reference only).
EXACTLY 8 distinct isolated simple icons on uniform FOUR columns TWO rows, square canvas1024x1024, transparent background/gutters, large margins. Handpainted flat earthy accent colors, thick near-black irregular outlines plus a thin cream rim for contrast on green terrain. Clear solid silhouettes readable at 12-18px, minimal detail, no gradients/gloss/shadows/text/badges/labels/numbers.
Top row left to right:
1 PLAYER: cream-white directional arrowhead with warm amber center, points straight UP, not a compass rose.
2 ANIMAL RESIDENT: friendly terracotta/orange simple paw print, round pad and three toe dots grouped closely as one icon.
3 HOSTILE HUMAN/ENEMY: muted vermilion red upright triangular warning marker with a dark central notch, no text.
4 FRIENDLY HUMAN: muted cyan-blue single person bust/head and shoulders, distinct from paw.
Bottom row left to right:
5 WOOD RESOURCE: olive-green compact tree silhouette, short brown trunk.
6 STONE RESOURCE: slate blue-gray angular rock cluster, simplified two facets.
7 FRUIT RESOURCE: ochre-gold rounded fruit with one green leaf, no specific brand or face.
8 CURRENT QUEST GOAL: bright amber four-point diamond/star with small cream center.
All eight icons have comparable visual weight, distinct shapes not only colors. No map/frame/characters/scenery. True transparent alpha.

## Marker cleanup edit

Use case: precise-object-edit. Input is edit target minimap marker atlas. Keep all 8 icons, shapes, colors, layout, black outlines and cream rims unchanged. Remove ONLY every stray yellow/red speckle, disconnected paint blob, halo and fragment outside the solid cream outlines of the eight icons, including the yellow blob above/between fruit and goal. All gaps/outside icons must have alpha zero, not colored pixels or glow. Clean production cutout edges, normal antialiasing only. Actual transparent background. No new icons/text/labels.

검토: 분리된 큰 조각은 개선되었지만 가장자리의 미세한 색 점은 남아 있습니다. 실제 게임 적용 전 알파 가장자리 정리와 소형 표시 가독성 확인이 필요합니다.
