# idle 호흡 수정

조사: Adobe Body Breathe는 호흡 동작을 독립 동작으로 제공하며,
Godot 2D sprite animation 문서는 시트 프레임/재생 속도/애니메이션 선택을 구분한다.
- https://helpx.adobe.com/adobe-character-animator/desktop/behaviors/learn-more-about-behaviors/body--auto-animating-.html
- https://docs.godotengine.org/en/stable/tutorials/2d/2d_sprite_animation.html

프로젝트 적용 판단: 양발 접지를 유지하고 어깨/가슴 높이의 들숨/날숨을 시트에 그린다.
기존 거의 동일한 프레임과 약 7.85초 주기를 명확한 네 자세/2.8초 주기로 바꿨다.
전체 몸통을 들어 발이 떠 보이는 idleLift는 제거했다. 기존 9번째 texture-array 층,
MSBuild 복사/Actor/꼬리/타격 경로를 유지한다. 게임에서 적용 안 된 원인을 실행으로
확정한 것은 아니며 정적 코드/이미지에서 확인된 문제를 수정했다.
테스트 소스는 갱신했으나 빌드·실행은 하지 않았다.

## 내장 imagegen 편집 프롬프트

Precise-object-edit of IDLE monkey sprite sheet. MUST create visibly DIFFERENT BREATHING poses, current four duplicates are wrong. Keep 4 columns2rows, front-right row1/back-right row2, character identity, no tail, transparent background. Both feet MUST remain planted at exact SAME baseline in every frame. Col1 EXHALE: knees gently relaxed, torso shoulders and head LOWER by 5% character height. Col2 HALF INHALE: torso rises halfway, belly expands slightly. Col3 FULL INHALE: legs stay planted but torso lengthens, shoulders/head HIGHER by 5% character height and chest expands 4%, hands lifted subtly with shoulders. Col4 HALF EXHALE: return halfway. Bottom row SAME distinct breathing phases, visible shoulder-height and back-width changes. Preserve small forehead, round ears, eyes, tuft, warm brown/cream palette and hand-inked style. Do NOT just move entire character up: feet do NOT float. No walking, no raised knees, no legs spread, no tail, shadow, props, text. Eight clearly distinct breathing sprites in same cell anchors and transparent gutters. Input exact character/style reference. 2:1 canvas.
