# 새 원숭이 걷기 시트

최신 디자인은 Monkey_Redesign_Prompt.md로 대체했다. 아래는 이전 제작 이력이다.

도구: 내장 imagegen. 결과: monkey.png.
삭제한 이전 원숭이 리소스는 복원하지 않고 새로 제작했다.
게임 내 bear.png/rabbit.png를 우선 스타일 기준으로, 사용자 참고 이미지를 분위기 기준으로 사용했다.
짧은 체형·얇은 꼬리·어리숙한 표정·기본 무의상. 앞뒤 2행×4프레임, 좌우 반전 대응.
PNG는 기존 WIC/MeasureWalkSheet 입력 규격을 의도한 리소스다. 게임 재생 확인은 하지 않았다.
코드/스폰은 변경하지 않았다. 실제 등장은 LoadWalkAtlas의 목록/배열/셰이더 크기와
Actor clip 선택을 함께 확장해야 한다. 기존 7종 필수 시트에 자동 등록되지는 않는다.

## 최종 프롬프트

Use case: stylized-concept. Create a NEW original monkey walk sprite sheet for a cozy woodland animal RPG, not a reproduction of any existing character.
Input images 1 bear and 2 rabbit are authoritative STYLE/PALETTE/SHEET references from the actual game. Images 3-5 are external mood references only: take irregular ink contours, eccentric small eyes and scruffy angular silhouettes, NOT their exact character designs, costumes, props, scenery or portrait borders.
Design a squat unclothed bipedal monkey: very short stocky legs, small compact torso, slightly long simple arms, rounded oversized ears, cream oval muzzle hanging slightly low, small uneven off-white eyes with pin-sized slightly unfocused pupils, one raised brow and tiny crooked relaxed mouth, innocently dopey rather than scary. Crown is a small uneven tuft, not huge anime hair. Thin cordlike curled tail with no fluffy tip. Warm muted ochre-brown fur, cream face and belly, darker hands/feet. Simple identifiable monkey silhouette. Match the actual bear/rabbit's bold variable black contour, angular sparse fur tufts and broad flat painted color fields with subtle paper mottling. Very few interior marks, no dense realistic fur or crosshatching, no glossy giant mascot eyes, no 3D shading. No clothes or accessories.
Production asset: landscape 2:1 canvas preferably 1774x887, EXACTLY 8 full-body frames on uniform FOUR columns by TWO rows. Top row front three-quarter facing right, bottom row rear three-quarter facing right. Left to right both rows: left foot forward contact/right arm forward, right knee lifted passing, right foot forward contact/left arm forward, left knee lifted passing. Clearly alternate near/far legs and arms, no identical contact frames. Maintain head/body scale, facial features and ground baseline across frames. Full ears/tail inside each cell with generous transparent gutters and outer margins. True transparent background. NO contact shadows, ground, gridlines, checkerboard artwork, labels, text, props or decorative border.
