# Idle/보행 색상 통일

내장 imagegen 편집. body-idle.png가 대상, body-walk.png가 색상 기준이다.
프로젝트/Debug 실행 폴더의 idle PNG를 교체했다. 보행 시트와 꼬리 이미지는 변경하지 않았다.
미세 idle 움직임/0.7초 주기를 유지한다. 정확한 픽셀 팔레트 일치를 수치 검증한 것은 아니다.
idle 꼬리 시작점은 표시된 몸통의 lower-back으로 보정한다. 채집 중 Actor/판정은 유지한다.
포맷 검사/정지 이미지 확인만 수행했으며 게임 빌드·실행은 하지 않았다.

## 프롬프트

Use case: precise-object-edit. IMAGE1 is EDIT TARGET idle monkey sheet. IMAGE2 is authoritative COLOR REFERENCE walking monkey sheet. Change ONLY color/paint palette of image1 to EXACTLY match image2: muted medium warm brown fur (not saturated orange), matching cream muzzle/belly/ears and dark hands/feet/ink. Sample appearance from image2, no arbitrary tint. Preserve image1 poses, tiny breathing differences, head/shoulder heights, foot baselines, 4x2 grid, canvas dimensions, character design, face and transparency EXACTLY. No tail, no new movements, no proportions change, no background or text. Aim seamless idle-to-walk palette with same paint texture and saturation.
