# A 디자인 적용 모델 예상 이미지

내장 image_gen으로 만든 3D 모델링 목표 콘셉트다. 실제 Blender 메시/렌더 또는 게임 적용 결과가 아니다.
이번 요청에서는 모델/게임 코드를 변경하지 않았다.

- 최종: model-target-v2.png
- 초기 시안: initial-target.png (관절 원형 마감을 제거하기 전)
- 얼굴 기준: ../MonkeyFace_Concepts_v01/A_round_baby.png

큰 사선 전신과 작은 정면/측면/후면을 한 장에 배치했다. A의 볼·짧은 주둥이·귀·눈매·미소를
전신으로 확장하고 연속된 팔/다리 마감과 몸과 같은 갈색 꼬리를 의도했다.
시점 간 꼬리/손가락/체형은 모델링 시 실제 3D 형상으로 맞춰야 하며 생성 이미지가 기하 일관성을 보증하지 않는다.
현재 털 묘사를 그대로 고밀도 groom으로 구현하는 의미가 아니며, 실제 게임에는 메시 실루엣/페인트 재질로 해석한다.

## 초기 생성 프롬프트

Use case: stylized-concept. Asset type: a 3D CHARACTER MODELING TARGET / anticipated model appearance board for an original woodland survival game. The attached image is the APPROVED FACE DESIGN A, a strict identity and art-direction reference. Keep this exact appealing round baby-monkey face: plump soft cheeks, short subtly projecting cream muzzle, broad cream face mask, rounded ears, rich brown naturally seated eyes, sculpted eyelids, small brown nose, gentle closed-mouth smile, swept soft forelock, warm chestnut fur and cream skin. Do not redesign it into a different monkey or copy other IP.
Create a polished full-body 3D-style production concept board showing how this A face would look on a complete volumetric game character. This is an illustrative MODEL TARGET image, not proof that a Blender mesh already exists. Model-friendly, seamless organic matte sculpt with hand-painted diffuse fur shading, very short stylized fur represented mainly by painted directional strokes and a few modeled clumps, NOT dense photoreal groom or plush-toy fibers. Warm storybook look. Rounded small torso with a cream belly, clearly modeled shoulders/elbows/wrists/hips/knees/ankles, slim gently tapering arms with relaxed curved fingers, subtle dark-brown hands with four fingers plus thumb, grasping rounded feet with toes, no black shoes, no clothing or accessories. Anatomically coherent stylization suitable for a biped monkey, a slightly large head but not an extreme bobblehead, stable expressive silhouette. Tail emerges naturally from the rear pelvis, same chestnut color as torso, thick at base and tapering into a relaxed upward S/curl with a very small cream-colored tip. Tail must remain a consistent length and thickness across views.
COMPOSITION: one spacious landscape character model sheet. LEFT half: one large, appealing full-body three-quarter hero view, relaxed standing pose with a soft friendly smile; head, hands, feet and entire curved tail all visible. RIGHT half: three smaller full-body orthographic turnaround views at consistent scale and foot baseline, FRONT, SIDE and BACK, in a relaxed low A-pose with hands slightly apart from hips, correct matched body/head/tail geometry. Keep all views separated with generous ivory negative space; no overlap or cropping. Show clearly dimensional face and cheek/muzzle forms in side view. Neutral warm ivory studio backdrop and soft contact shadows, no environment, no UI, no tools or props. No labels or typography, no watermarks. Avoid pasted-on eye discs, deep under-eye bags, harsh black eye rings, glaring shiny plastic, visible primitive seams, flat cylindrical limb ends, disconnected joints, extra limbs/digits, horns, spiky hair, uncanny human face, and drifting identity between views.

## 최종 보정 프롬프트

입력은 initial-target.png이며 아래 프롬프트로 보정했다.

Edit this character model target sheet. Keep the approved A-design monkey FACE, cute expression, warm chestnut/cream palette, all four views, camera angles, composition, head/body proportions, hand-painted 3D illustration style and ivory studio background unchanged. Targeted corrections ONLY: remove ALL circular kneecap/elbow/shoulder/hip badges, concentric rings, visible mechanical articulation circles, grooves that outline a joint, inset joint plugs, and seams on the arms and legs. This is a living soft organic monkey, not a poseable action figure or plush sewn doll. Sculpt the elbows, wrists, shoulders, knees, ankles and hips with clean smoothly connected anatomical volumes, natural subtle bends and continuous fur; no standalone balls, caps or cylindrical seams. Preserve hands and feet and the subtle directional fur painting. Keep the tail an organic tapered muscular S curve, reduce the overlarge fluffy white brush at the tail tip to a much smaller soft cream accent (last 10% of tail length), with continuous smooth taper. No other changes, no extra views or text. This remains an AI concept of a future 3D model, not a finished Blender render.
