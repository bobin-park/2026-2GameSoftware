# Idle 들썩임 축소

내장 imagegen으로 body-idle.png를 교체했다. 기존 캐릭터/앞뒤4프레임/양발 접지/분리 꼬리를
유지하면서 머리·어깨 높이 차이가 작도록 수정했다. 요청 목표는 기존 진폭의 약 30%이며
실제 게임 화면에서 정확한 비율을 측정한 것은 아니다. 재생 주기 0.7초 및 튜토리얼 재생 코드는 유지한다.
정지 이미지/파일 크기 확인만 했으며 빌드·실행은 하지 않았다. 기존 실행 차단 정책은 변경하지 않았다.

## 프롬프트

Use case: precise-object-edit. Edit target original monkey idle sheet. Reduce ONLY breathing amplitude by about 70%, preserve everything else. Current highest third pose is much too tall. Use SECOND column as neutral height; FIRST and THIRD head/shoulder heights may differ by ONLY 1.5% of character height total, not the current large jump. FOURTH returns near neutral. Keep small but visibly different subtle chest expansion and relaxed hand movement. Same head size, same character identity, forehead, eyes, ears, fur palette and ink/paper style. BOTH feet fixed at identical baseline and pixel positions within each corresponding cell. No whole-body translation or jumping; legs mostly unchanged. Same top row front-right4 phases, bottom row back-right4 phases, 4x2 grid, exact 2:1 canvas, cell anchors, no tail. Actual transparent background. No text, labels, shadows, objects or new design. Goal barely perceptible gentle breathing, not bouncing.
