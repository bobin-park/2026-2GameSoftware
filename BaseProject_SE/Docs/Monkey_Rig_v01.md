# 원숭이 관절 가중치·발 IK·꼬리 부착점

2026-10-28. 승인된 갈색 v06의 게임용 메시를 바탕으로 별도 리깅 파일을 제작했다.

- 원본: `Art/Blender/Monkey3D_GameMesh_v01/Woodland_Monkey_GameMesh_v01.blend`
- 결과: `Art/Blender/Monkey3D_Rig_v01/Woodland_Monkey_Rig_v01.blend`
- 검사: 같은 폴더의 `rig_report.json`, `validation.json`
- 재현: Blender 5.2 `--background --factory-startup --python-exit-code 1 --python`에 `Tools/Blender/prepare_monkey_rig.py`, 다음으로 `Tools/Blender/validate_monkey_rig.py`를 전달한다.

## 가중치

몸통 중앙을 pelvis/spine/chest로 제어하고 어깨와 골반에서 팔·다리로 부드럽게 전환한다. 몸통이 멀리 있는 손·다리 본에 끌려가는 문제와 손끝의 몸통 혼합을 제거했다. 발바닥은 발/발가락 본을 따르며 몸통과 정강이 영향이 발목 위에서 점진적으로 전환된다. 정점당 최대 8개 영향과 정규화를 유지한다. 메시·얼굴 UV·배 텍스처는 변경하지 않았다.

## 발 IK

기존 75본에 비변형 제어 본 5개를 추가하여 총 80본이다.

- `foot_ik_L`, `foot_ik_R`: 발목 위치와 발 회전 제어.
- `knee_pole_L`, `knee_pole_R`: 무릎 굽힘 방향 제어.
- `tail_grip`: 꼬리의 도구 부착 본.

각 shin에 2본 IK, 각 foot에 발 회전 제약을 추가했다. 늘어나기는 비활성화했다. 무릎 pole 각도는 기준 골격과 비교해 보정한다. Armature 사용자 속성 `foot_ik_enabled`를 1로 바꾸면 IK가 켜지고 0이면 기존 FK를 따른다. 저장 기본값은 0으로 기존 Idle/Walk를 보존한다. 몸 이동 중 세계에 발을 고정하려면 발목 제어 본과 pole의 armature 공간 행렬을 유지한다. 단순히 속성만 켜면 자동 보행이 생성되는 것은 아니다.

## 꼬리 도구 부착

`tail_grip`은 `tail_4`의 자식이며 `Tail_Equipment_Anchor` Empty가 해당 본의 변환을 따른다. 소켓 로컬 +Y가 도구의 위쪽, +Z가 평면의 법선이다. 기존 `torch-body-2d.png`를 사용한 `PREVIEW_existing_2D_torch`를 앵커 자식으로 제공하며 기본적으로 숨겨 두었다. `03_tail_2d_torch_socket.png`에서 미리 볼 수 있다. 새 3D 횃불/불꽃/런타임 도구를 만든 단계는 아니다.

## 확인 범위

저장된 파일을 다시 열어 본/제약/드라이버, 정규화 가중치, 몸 메시 닫힘, 몸 이동 중 발목과 발바닥 유지, 꼬리 회전 중 소켓 추종을 검사한다. 실제 Blender 렌더 4장도 확인한다. 원본 해시가 일치해야 한다.

검사 통과: 발목 목표 최대 오차 약 5.62e-7, 몸 이동 중 발바닥 높이 변위 약 1.20e-7, 소켓 행렬 오차 0(Blender 저작 단위). 고정된 기준면에서의 저작 검사이며 불규칙 지형의 런타임 접지 검사는 아니다.

필수 애니메이션 제작은 이 작업의 검증·커밋 이후 별도 단계로 진행한다. 게임 로더나 플레이어 렌더링에 아직 연결하지 않았고 게임 실행·1080p 성능을 검증하지 않았다.
