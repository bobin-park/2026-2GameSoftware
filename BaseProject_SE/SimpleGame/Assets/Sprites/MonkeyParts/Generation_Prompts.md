# 분리 리소스 제작 프롬프트

도구: 내장 imagegen. 공통 참조: ../Walk/monkey.png.

## body-walk.png

Use case: precise-object-edit. Input image is EDIT TARGET, monkey 4x2 walk sheet. REMOVE ONLY THE TAIL from EVERY ONE of the eight monkey frames, including tail roots visible outside body. Reconstruct the lower back/hip outline cleanly, no stump, no hole, no attachment marker drawn. Preserve all other pixels/design as closely as possible: same face/forehead/eyes/ears/hair, colors, ink contours, body, arms, legs, poses, scale, cell positions and foot baselines. Do NOT recenter bodies after tail removal. EXACT same 1774x887 2:1 canvas and four columns two rows. Top front3/4 right-facing, bottom rear3/4 right-facing. Transparent background and gutters, no shadows, labels or props. This is a tailless BODY sprite sheet intended for an independently animated tail; not a new character design.

## tail-parts.png

Use case: stylized-concept. Asset: isolated modular 2D monkey tail parts atlas for a curved animated ribbon/mesh, not a whole monkey. Input image1 is STYLE/TAIL COLOR reference only. Match its slender warm brown tail, pale tan end, bold irregular black edge, flat subtly mottled paint. NO monkey/body/face.
Create EXACT SIX separate reusable tail parts on a regular THREE columns TWO rows transparent atlas (landscape 3:2). Row1 left to right: ROOT short tapered attachment sleeve oriented horizontally left-to-right, left end slightly wider/right end matches middle segment; MIDDLE a straight constant-width horizontal brown strip with black outlines ONLY along its top/bottom long edges, left/right joining ends open with NO transverse black outline so repeated segments connect; TIP a short straight horizontal extension ending in a rounded pale tan cap on RIGHT and open brown joining end on LEFT.
Row2 left to right: OPEN HOOK tip (horizontal brown stem entering from LEFT into a smooth upward C-hook); HALF-CLOSED hook; CLOSED GRIP small near-circle loop with brown stem entering from LEFT and tip curling inward, EMPTY transparent hole (no fruit). All six parts have matching joining thickness, similar line weight; do not make tails thick/fluffy. Each shape fully contained within its own cell, generous transparent gutters/margins. All parts isolated on actual alpha transparency, no text/labels/numbers/grids/background/shadows/scene. Flat front-view production game sprite pieces, no 3D. Middle strip must be straight and usable for a flexible curved mesh, NOT a bent pre-posed full tail. No decorative extra parts.
