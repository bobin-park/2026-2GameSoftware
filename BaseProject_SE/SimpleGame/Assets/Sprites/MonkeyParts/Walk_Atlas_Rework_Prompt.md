# 통합 보행 시트 수정

## 2차 접지 자세 보정

undefined

내장 imagegen 편집. 기존 통합 시트를 참조하며 독자 원숭이 외형을 유지한다.
보행 구조 참고: https://learn.toonboom.com/modules/walk-cycle-animation/topic/walk-analysis1

Edit this production sprite atlas. Preserve exactly 4 columns x 4 rows, transparent background, identical monkey design, brown/cream palette, head size and cell scale. Preserve bottom TWO idle rows. Redraw only TOP TWO walking rows: row1 front-right three-quarter, row2 back-right three-quarter. FOUR sequential full-cycle poses per row: 1 near leg forward touching ground, far leg back, NEAR ARM BACK and FAR ARM FORWARD; 2 near leg supporting under hip while far foot passes forward slightly raised, arms passing near torso; 3 FAR leg forward touching ground, NEAR leg back, NEAR ARM FORWARD and FAR ARM BACK; 4 far leg supporting under hip, near foot passes forward slightly raised, arms passing near torso. This is relaxed WALK not high-knee march: bent passing knee modest and foot barely lifted, no knee above lower belly. Clear anatomically continuous legs and opposite arm swing, no duplicated legs, no feet sliding beyond cell. All cells share hip horizontal anchor and ground baseline; modest torso vertical motion only, consistent character scale with idle. No tail, props, labels, shadows, grid lines, extra sprites. True alpha background.
