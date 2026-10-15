# 양쪽 다리 보행 수정

내장 imagegen 편집으로 body-walk.png를 교체했다. 꼬리 없는 몸통 4열x2행,
앞/뒤 방향 각 4프레임은 유지하며 3/4열의 반대쪽 다리 동작을 수정했다.
기존 자동 알파 경계 측정·공통 프레임 크기·texture array·MSBuild 복사 경로를 유지한다.
최종 시트 정지 이미지 검토 및 파일 확인만 수행했다. 게임 빌드/실행은 하지 않았다.

## 초기 편집

Use case: precise-object-edit. Input is EDIT TARGET game monkey body walking sprite sheet. Correct its walk cycle ONLY, preserving character design, face, proportions, palette, ink/paper style, NO TAIL, same 4 columns x 2 rows layout and transparent background. Top row same front-right three-quarter direction in all4, bottom row same back-right three-quarter direction in all4. In EACH row author FOUR DISTINCT phases of a complete alternating biped stride: col1 LEFT leg forward/right leg behind contact; col2 LEFT leg planted under hips/RIGHT knee lifts passing forward; col3 RIGHT leg forward/LEFT leg behind opposite contact (NOT copy col1); col4 RIGHT leg planted under hips/LEFT knee lifts passing forward (NOT copy col2). Both feet visible and clearly switch leading position, no single-legged hopping. Opposite arm swings with each leg. Keep head and torso position/size stable, common ground baseline and equal cell centers with ample transparent gutters. No labels, numbers, props, tail, shadows or background. Eight isolated frames only. Preserve existing identity exactly.

## 반대 다리 보정 (최종)

Precise-object-edit. Correct ONLY the LEGS in columns THREE and FOUR of BOTH rows of input sheet. KEEP columns1 and2 and every head/body/arm unchanged. Existing column3 erroneously repeats column1 and column4 repeats column2! In col3 the NEAR leg (large visible thigh) MUST stretch BACKWARD toward LEFT side of cell, foot on ground LEFT of hips; FAR leg comes FORWARD toward RIGHT of hips. In col4 the NEAR knee MUST be LIFTED backward/under body with its foot LEFT of hips, FAR leg supports body on ground RIGHT of hips. Thus the large visible near foot changes from RIGHT in col1 to LEFT in col3, visibly alternating. Apply same alternating pair to rear-view bottom row. No tail. Preserve same grid, canvas, transparent alpha, style, character identity. Do not simply redraw identical poses. Need clear opposite-leg contact and opposite-leg passing frames.
