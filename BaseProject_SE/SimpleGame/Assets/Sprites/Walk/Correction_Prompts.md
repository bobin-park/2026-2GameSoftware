# 곰·여우·남자아이 보행 수정

도구: 내장 imagegen, transparent_background=true. 해당 캐릭터의 기존 PNG를 각각 편집했다.
아래 공통 프롬프트에 캐릭터별 추가 문장을 붙여 호출했다. 이전 PNG는 별도 복구본으로 남기지 않는다.

## 공통

Precise walk-cycle correction of the supplied 4 columns x 2 rows character sprite sheet. Keep SAME character identity, head, face, colors, proportions, ink style, 4x2 layout and transparent background. Current poses are too similar and look motionless. Redraw ONLY arms and legs to create VERY CLEAR alternating stepping silhouettes in BOTH rows. Column1: WIDE CONTACT stride with one leg extended forward to screen-right, other backward to screen-left. Column2: COMPACT PASSING pose, feet close under pelvis, far knee visibly raised and bent, only near foot planted. Column3: REVERSE WIDE CONTACT stride, opposite leg leads forward and the other behind, arms swap forward/back. Column4: OPPOSITE COMPACT PASSING, near knee lifted and bent, far foot planted. Alternating WIDE -> NARROW -> WIDE -> NARROW must be obvious even at 64px height. Arms must swap opposite legs. Avoid reusing the same boot positions in all frames. Keep pelvis/head nearly still and planted foot baseline consistent. Top row front-right three-quarter; bottom row back-right three-quarter, no faces in back row. Exactly two legs, no extra limbs. Generous transparent gutters, no overlapping cells, no scenery, no floor, no shadows, no labels or text. Preserve outfit where present; animal fur only with NO clothes. Maintain original cozy quirky rough ink art.

## 곰

Bear: keep broad torso, cream belly, sleepy eyes; make hind-foot placement and arm swing unmistakable.

## 여우

Fox: preserve orange fur, narrow amber eyes and large white-tipped tail; keep tail out of feet so alternating leg poses are clearly exposed.

## 남자아이 / 사냥꾼

Human boy/hunter: preserve rust coat, dark trousers and boots; visibly bend knees, opposing boot angles and coat hem must reveal both legs.
