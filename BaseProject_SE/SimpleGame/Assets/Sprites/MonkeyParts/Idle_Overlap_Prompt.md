# idle 겹침 동작 보정

도구: 내장 imagegen. 기존 body-idle.png를 수정/교체했다.
과장된 상하 신축을 줄이고 어깨/머리 기울기/팔이 약간 다른 박자로 움직이는 네 자세를 제작했다.
현재 2.8초 주기/양발 접지/앞뒤·좌우 방향/분리 꼬리/공유 texture array는 유지한다.
돈 스타브 참고 요청으로 관련 자료를 검색했으나 GIF 페이지는 403으로 직접 재생하지 못했다.
정확한 특정 모션을 관찰/복제했다고 주장하지 않으며 캐릭터 디자인은 기존 원숭이를 유지한다.
참고 자료 검색 결과:
https://kleiforums.com/forums/topic/56483-rhymes-with-play-animation-wilson-and-chester/

정지 시트/파일 크기 확인만 수행했다. 게임 빌드/실행은 하지 않았다.

## 프롬프트

Use case: precise-object-edit. Edit this original monkey IDLE sheet to feel like lively restrained hand-drawn cutout survival-game idle animation: SMALL rhythmic torso bob with delayed head tilt and loose arms, NOT big synchronized vertical breathing/stretching. Keep original monkey identity and style exactly. 4 columns x2 rows; top front-right three-quarter, bottom back-right three-quarter. FOUR visually distinct phases per row: 1 relaxed settle, slight bent knees and shoulders down; 2 chest rises 2% height, head still tipped DOWN very slightly, hands lag low; 3 shoulders settle halfway, head catches up tilted UP 3degrees, hands swing outward a little; 4 torso low with head returning and hands following back inward. BOTH feet remain identically planted close under hips throughout. Keep head SIZE identical (do not scale entire body), hair/ears/face same, torso rise SMALLER than current input. Subtle asymmetry and overlapping action, smooth seamless cyclic posing, no dramatic squash/stretch. NO TAIL, props, motion lines, shadows, text, extra characters, background. Actual transparent alpha. Preserve 2:1 canvas, 4x2 cell anchors, common foot baseline. Do not copy any existing game's character or specific gesture.
