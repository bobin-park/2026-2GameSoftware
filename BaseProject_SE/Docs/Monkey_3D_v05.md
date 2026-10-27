# 원숭이 얼굴 단순화 v05

## 최신 지시와 적용 범위

사용자가 v04 얼굴의 형태를 부자연스럽다고 지적하여 얼굴 조형을 단순화했다.
v04의 여러 볼/주둥이 덩어리와 안와/눈꺼풀 융합 방식은 현재 권장안으로 사용하지 않는다.
기존 파일은 보존하고 새 원본을 `Art/Blender/Monkey3D_v05/Woodland_Monkey_3D_v05.blend`에 저장한다.
현행 게임 리소스/코드/저장/충돌은 변경하지 않는다.

## 얼굴 구성

- 머리는 한 개의 매끈한 타원형 메시다. 아래쪽 폭을 아주 조금 조정하고 앞쪽 주둥이 영역에
  작은 연속 변형만 주었다. 별도의 볼 덩어리나 돌출된 얼굴 판을 붙이지 않는다.
- 크림색 무늬는 머리 표면의 연속 마스크다. 거친 정점색 경계를 그대로 쓰지 않고
  셰이더 마스크를 UV에 베이크해 경계를 부드럽게 한다.
- 눈·코·미소·눈썹은 실제 머리 곡면 위의 표면 페인트로 구성하고 2048px 얼굴 알베도에 베이크했다.
  안구/홍채/동공을 별도 입체 부품으로 쌓지 않는다. 이는 3D 메시의 텍스처이며 별도 빌보드가 아니다.
- 눈의 독립 회전과 깜박임은 이번 방식에서 구현하지 않았다. 75본 중 안구 본 2개는 예약 위치만
  유지하며 얼굴 텍스처를 움직이지 않는다. 향후 표정용 UV/맵 전환 또는 별도 리그가 필요하다.
- 귀는 단순한 둥근 외곽과 작은 크림색 안쪽으로 구성한다. 거친 먹선 고리/장식은 추가하지 않는다.
- 추가하려던 고밀도 입체 털 작업은 v05에 넣지 않는다. 몸통·사지·꼬리와 부드러운 머리털 덩어리는 유지한다.

## 산출물과 경계

75본 몸 리그, 기존 대기/걷기 24프레임(+닫힘 키), UV, 패킹된 텍스처/재질이 포함된다.
1024px BaseColor 3장 + Height/NormalGL/Roughness 3장과 2048px 얼굴 알베도 1장, 총 7장이다.
노멀은 절차적 높이 맵에서 만든 결과이며 고해상도 조각에서 베이크한 것이 아니다.
얼굴 알베도는 Blender Emit 베이크로 생성한다. 모델 전체가 이미지를 세운 평면은 아니다.

- `Renders/01_front_quarter.png`, `02_side.png`, `03_rear_quarter.png`: 전체 형태
- `04_walk_contact.png`, `05_walk_opposite.png`: 반대 보행 자세
- `06_face_detail.png`, `07_body_detail.png`: 얼굴/몸 확대
- `08_joint_layout.png`: 관절 배치 가이드, 해부 표본 복원은 아님
- `manifest.json`, `validation.json`: 제작 수치/소스 검사

Blender 원본 재열기, 패킹/맵 크기, UV/가중치, 몸의 단일 연결 성분/닫힌 표면,
유한 변형·루프·샘플 발 접지·간선 늘어남을 검사한다. 얼굴 모양은 실제 렌더로 확인한다.
이 결과는 사용자 외형 승인, 게임 내 작동 또는 목표 FPS 검증을 대신하지 않는다.

현재 몸은 voxel 기반 저작 토폴로지다. 게임용 리토폴로지/LOD, 전체 동작/IK/장착점,
표정과 실제 엔진 내보내기는 후속 범위다. 이번 이미지는 실제 Blender 렌더이며 AI 생성 콘셉트가 아니다.

## 재생성

```
blender --background --factory-startup --python Tools/Blender/build_monkey_3d_v05.py -- --mesh-only
blender --background --factory-startup --python Tools/Blender/render_monkey_3d_v05.py -- --draft
blender --background --factory-startup --python Tools/Blender/validate_monkey_3d_v05.py
```

검토 렌더는 900×900/24 samples다. 원본 설정은 1200×1200/48 samples이며 `--draft`를 빼면 사용한다.
`-- --face-only --draft`/`-- --walk-only --draft`는 해당 이미지만 갱신한다.
v05의 같은 이름 산출물을 덮어쓰므로 수동 편집본은 별도 이름으로 보관한다.
