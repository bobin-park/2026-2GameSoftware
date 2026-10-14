# 내장 imagegen 제작 프롬프트

참고 이미지: ../world-atlas-eyes-v5.png (캐릭터 정체성과 그림체 참고용).
transparent_background=true. 아래 공통 템플릿의 SUBJECT를 각 항목으로 바꿔 각각 생성했다.

- giraffe: bipedal giraffe matching the reference first row, long neck small paired horns large irregular brown spots, smiling crescent eyes, exactly two legs, two small arms; keep head and neck stable while legs step
- rabbit: rabbit matching reference row2 column1, long uneven ears, curious round eyes, tan fur cream belly, tiny body and tail
- bear: bear matching reference row2 column2, brown scruffy fur cream muzzle belly, half-lidded sleepy eyes, heavy gentle steps
- fox: fox matching reference row2 column3, orange fur white chest pointed white-tipped tail, narrow amber eyes, light nimble steps
- owl: owl matching reference row2 column4, brown cream feathers large round eyes, two short legs, wings tucked, alternating grounded waddling steps, NOT flying
- hunter: human hunter matching reference row3 column1, dark scruffy hair rust red coat dark trousers boots, purposeful alternating walking steps
- traveler: human traveler matching reference row3 column2, brown hair moss green cloak cream tunic brown boots, gentle alternating walking steps

## 공통 템플릿

Use case: stylized-concept. Create ONE game WALK-CYCLE sprite sheet for SUBJECT. Reference is character identity/art style ONLY, do not include any other characters or props. Rough irregular dark ink contour, simple muted earthy flat colors, same cute small body large angular head, sparse texture. Animals have NO clothes or accessories; humans keep reference clothing. TRANSPARENT background. EXACTLY 4 columns by 2 rows: 8 full-body poses. TOP ROW same character front-right three-quarter view, BOTTOM ROW same character back-right three-quarter view, back of head not face. Each row is a smooth 4-frame looping walk cycle left-to-right: left foot forward contact, left foot planted passing/right foot lifts, right foot forward contact, right foot planted passing/left foot lifts. Arms swing naturally opposite legs, restrained head bounce, no changing identity, no stretching. Subtle but CLEARLY DIFFERENT consecutive limb poses, not four identical pictures. Face/eye shapes, body size, neck length and clothing remain consistent across frames. Each frame stays centered on SAME foot baseline at 88 percent of its cell, constant scale, minimum 12 percent transparent padding every side, no crossing between cells. Wide rectangular canvas, equal-sized cells and exactly two evenly spaced rows, no text, no grid, no ground, no shadows, no border. Walking in place, not moving across canvas. Keep silhouette readable at small game scale.

## 기린 추가 편집

Edit ONLY the leg/arm walking poses in this giraffe sprite sheet, keep head, neck, face, spots, colors, 4x2 grid, exact scale and transparent background unchanged. Current legs are too similar. Make a unmistakable alternating 4-frame walk cycle in EACH row: column1 WIDE stride left leg far FORWARD to screen-right and right leg far BACK to screen-left; column2 passing pose with feet CLOSE TOGETHER, right knee clearly bent and foot raised; column3 REVERSE wide stride right leg far FORWARD screen-right and left leg far BACK screen-left; column4 feet CLOSE TOGETHER with left knee bent and foot raised. The two legs have different spot/hoof shapes so their identities remain clear. Both rows must alternate stretched wide stance -> compact raised-knee stance -> opposite wide stance -> opposite compact stance. Small arms swing opposite leading foot. Preserve full body, TWO legs, no clothing, rough ink original style, transparent gutters. Do not redraw the faces or necks.

## 기린 알파 결함 정리

Precise tiny cleanup ONLY: in BOTTOM ROW SECOND COLUMN there is an erroneous WHITE triangular patch between the giraffe's two legs. Remove this white patch and make that between-leg space genuinely transparent like all other between-leg spaces. Preserve absolutely everything else: all eight existing poses, all legs and hooves, black outlines, body colors, heads, necks, 4x2 sprite sheet spacing and scale. Do not add clothing or any white fur patch. No other edits.
