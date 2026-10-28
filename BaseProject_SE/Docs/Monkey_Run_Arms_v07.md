# 원숭이 달리기 팔 동작 v07

사용자가 승인한 v06 다리·발·골반 동작은 그대로 두고, Run의 좌우 상완·팔뚝·손목 회전만 수정했다.

기존에는 상완의 전후 움직임과 별개로 팔뚝을 거의 고정된 세계 앞쪽 방향으로 지정했다.
손을 앞으로 들고 고정한 듯 보이는 문제를 줄이기 위해, 굽힌 팔 전체가 어깨 회전을
함께 따르도록 변경했다. 팔꿈치 굽힘은 약 62도를 중심으로 작은 지연 변화를 주고,
손목은 약하게 풀었다. 팔의 바깥 간격도 늘려 몸통과 너무 가까워지지 않도록 했다.

## 파일

- Art/Blender/Monkey3D_Animation_v07/Woodland_Monkey_Animation_v07.blend
- 액션 Monkey_Anim_v07_Run, 24fps, 1–21프레임
- run-arms-review.mp4: v06과 v07의 측면·정면 사선 비교
- manifest.json, validation.json, review.json

기준 골격·메시·가중치는 바꾸지 않았다. 다른 액션은 v06을 그대로 사용한다.
이전 파일은 비교·복구용으로 보관한다.

## 검사

- 달라진 FCurve가 좌우 상완·팔뚝·손목 6개 본의 회전뿐인지 검사
- 다른 모든 채널 및 6개 동작의 키프레임·핸들·보간이 정확히 동일
- 0.5프레임 간격 41개 시점에서 다리·발·몸통 본 행렬 차이 0
- 손 루프 경계 차이 0
- 손의 최대 반 프레임 이동 0.044836 저작 단위
- 원본 파일 해시 유지

게임 적용·실행 검증은 아직 하지 않은 Blender 저작 결과다.

## 재현

Blender 5.2에서 --background --factory-startup --python-exit-code 1 옵션을 사용한다.

1. Tools/Blender/refine_monkey_run_arms.py
2. Tools/Blender/validate_monkey_run_arms.py
3. Tools/Blender/render_monkey_run_arms_review.py
