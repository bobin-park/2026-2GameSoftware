# Idle 미세 호흡

내장 imagegen으로 머리·어깨 높이 차이를 더 줄여 body-idle.png를 교체했다.
프로젝트와 x64/Debug 실행 폴더 양쪽을 복사하고 SHA256 일치를 확인했다.
0.7초 순환/튜토리얼 재생/발 접지/분리 꼬리는 유지한다.
프롬프트의 3px는 제작 목표이며 실제 변형량을 정량 검증한 값은 아니다.
이미지 검토/파일 동기화만 확인했으며 게임 빌드·실행은 하지 않았다. 보안 정책은 변경하지 않았다.

## 프롬프트

Precise-object-edit. Input is original monkey idle sprite atlas, EDIT TARGET. Reduce the vertical breathing movement much further. Use column2 pose as fixed neutral: all four heads in EACH row have almost exactly SAME top height and shoulder height, total vertical difference at most 3 pixels on a 1774x887 sheet (less than 1% character height). Existing column3 head is too high: LOWER that head and shoulders to column2 neutral height; raise column1 slightly toward neutral. Maintain distinguishable but tiny chest-width change/hand relaxation. DO NOT recreate the tall third pose. Feet, knees, hips, head size, eyes, ears, fur, palette, texture, character identity and canvas/grid positions unchanged. Both feet fixed grounded. EXACT4columns2rows, top front-right bottom back-right, NO TAIL, same2:1canvas, transparent background. No bouncing, jumping, large torso stretch, text, objects, shadows or new design. Extremely restrained calm idle, only subtle breathing.
