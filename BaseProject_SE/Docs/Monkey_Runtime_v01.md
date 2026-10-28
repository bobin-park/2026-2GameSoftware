# 원숭이 3D 플레이어 연결 v01

> 후속 v02에서 행동 4종과 기존 3D 횃불을 연결했다. 아래는 v01 당시 범위이며
> 최신 상태는 `Docs/Monkey_Runtime_v02.md`를 따른다.

2026-10-28. 승인된 갈색 원숭이와 v07 팔 동작을 게임 플레이어에 연결한다.
원본 Blender 파일과 v01~v07 저작 자료는 그대로 보관한다. 주민·보스·아이템·UI는 이번 변경 대상이 아니다.

## 구현 범위

- 소스: `Art/Blender/Monkey3D_Animation_v07/Woodland_Monkey_Animation_v07.blend`
- 배포: `SimpleGame/Assets/Models/Monkey_v1/monkey.sgchar`, `color-0.png`~`color-7.png`, `manifest.json`
- 80본, 정점당 최대 8가중치, 50,356삼각형/151,068삼각형 코너, 재질 8개.
- Idle v06 2초, Walk v06 1초, Run v07 20/24초. 24fps로 평가한 IK 결과를 로컬 TRS로 저장한다.
- Blender Z-up/-Y 전방 → 엔진 Y-up/+Z 전방: `(x,y,z) → (x,z,-y)`. Actor 월드 행렬에 모델 배율 1.4를 적용한다.
- 일반 선형 스키닝은 몸통·어깨가 원본과 달라진다. 원본의 Preserve Volume에 맞춰 GPU dual-quaternion 스키닝을 사용한다.
- 렌더러가 Actor 소유권·충돌·이동 규칙을 바꾸지 않는다. 실제 위치 변화와 `moving/running`을 읽는 표시용 상태만 관리한다.
- 대기↔이동은 0.15초 로컬 포즈 보간, Walk↔Run은 주기 위상을 이어받는다. 일시정지는 포즈를 유지한다.
- 시간 역행·0.5초 초과 간격·2단위 초과 이동·sceneRevision 변경은 재생 상태를 초기화한다.
- 기존 2D 몸통/별도 꼬리는 3D 로딩 성공 때만 제거하고 접지 그림자는 유지한다. 파일/재질/셰이더 실패 시 2D 폴백한다.
- 2D 횃불은 실제 `tail_grip` 본 위치에 붙이고 해당 위치에 광원을 둔다. 도끼·곡괭이 표시의 기준점은 `hand_R`다.

## 명확한 후속 범위

이번에는 3개 이동 클립만 연결했다. 채집·공격·피격·사망 클립, 표정/눈깜박임, 3D 의상,
지면 높이에 맞춘 발 IK·정확한 접지 워핑, 도구별 잡기 자세는 후속 작업이다.
사망/행동 규칙 자체는 변경하지 않았으며 해당 상황의 3D 전용 동작은 아직 재생하지 않는다.
기존 방한복의 임시 2D 사각형 덧그림은 3D 몸통 위에 표시하지 않는다. 장비 수치·체온 효과는 유지한다.

현재 이동 속도 5/6.5 월드 단위/초를 클립 기준 속도로 내보내 실제 이동 거리에 따라 주기를 진행한다.
승인된 다리 키프레임을 변경하지 않았으므로 **발 미끄러짐 완전 제거/월드 접지 잠금은 완료가 아니다**.
클립의 저작 보폭과 게임 이동량이 다르므로 후속 지면 접지 보정 시 함께 조정해야 한다.

재질은 기존 UV에 중립 표정과 Base Color를 조명 없이 베이크했다(머리·몸통 2048², 나머지 512²).
현재 환경과 같은 낮밤/불빛 조명 및 후처리 경로에 연결한다. 원본의 노멀·범프·거칠기 노드는
Blender에 보존되며 이번 플레이어 셰이더에는 별도 맵으로 연결하지 않았다. 메시 법선은 사용한다.

## 파일 형식 SGCHAR1

리틀 엔디언. 헤더 44bytes:

| 항목 | 형식 |
|---|---|
| magic | `SGCHAR1\0`, 8bytes |
| version/bones/vertices/parts/clips/socket | uint32 × 6 |
| model scale | float32 |
| payload FNV1a | uint64 |

페이로드 순서:

1. 본당 76bytes: 부모 int32(-1=root), ASCII 이름 32bytes(NUL), bind local TRS 10float.
2. 부분 메시당 12bytes: first/count/material uint32. 빈틈·중복 없는 삼각형 범위.
3. 정점당 72bytes: 위치3/법선3/UV2 float, joint8 uint8, weight8 float.
4. Idle/Walk/Run 순서 클립. 이름32bytes + frameCount uint32 + fps/referenceSpeed float.
   이어서 frameCount × boneCount개의 local TRS(translation3, quaternion xyzw4, scale3).

96본/300,000정점/16부분/3클립/클립당1,201프레임/64MiB 상한.
유한값·쿼터니언·가중치 합·본 인덱스·부모 순서·이름 중복·범위·체크섬·파일 끝을 검사한다.
본 스케일은 반올림 오차만 허용한다. 비강체 애니메이션은 이 포맷의 지원 대상이 아니다.
실패하면 기존 목적 객체를 변경하지 않는다. 경로 문자열을 파일에서 읽어 외부 파일을 열지 않는다.

## 수명과 계측

초기화 때만 정점/재질을 올리고 종료 때 해제한다. 청크별 복제·매 프레임 파일 로딩은 없다.
매 표시 프레임 80본 × 32bytes = 2,560bytes 팔레트 업로드, 부분 메시당 1회(총8회) draw.
정적 정점 버퍼 10,876,896bytes, 색상 텍스처는 mipmap 포함 약53MB다.
UBO binding4/texture unit12를 사용해 기존 환경 binding3·sprite unit0~11과 분리한다.
기존 World GPU 범위 안에서 렌더하며 중첩 GpuScope나 glFinish는 추가하지 않는다.

`skeleton_import`, `animation_sample`, `animation_palettes`, `animation_uniform_bytes`,
`gpu_upload_bytes`, `DrawCallCounter`를 사용한다. 새 gauge는 `player_model_vertices`,
`player_model_texture_bytes`이며 byte/개수 단위를 유지한다. 기존 로그 스키마에 필드만 추가한다.

## 검증과 재현

- `Tools/Blender/export_monkey_player.py`: Blender 5.2 background로 배포 파일 생성, 원본 SHA256 불변 확인.
- `Tools/Blender/validate_monkey_runtime.py`: Blender 평가 메시와 내보낸 DQ 변형 49,056지점 비교.
  최대 오차 약 0.00000125 저작 단위. C++ 비교용 독립 기준점도 `Tests/Fixtures/monkey-skin-v1.bin`에 생성.
- `Tests/Run_Character_Validation.cmd`: 실제 파일, 8가중치, Blender 기준점과 C++ 변형, 손상 데이터,
  이동 전환/일시정지/충돌 정지/순간이동/새 씬 테스트.
- `Tests/Run_Character_Render.cmd`: 실제 GL 렌더러·텍스처·후처리로 3동작×3방향과 재초기화 검사.
  현재 PC에서는 실행 파일이 **Device Guard 정책으로 차단**됐다. 컴파일만 확인했으며 GL 이미지 검증은 미완료다.
- x64 Debug 게임 빌드 확인. 빌드 후 모델·PNG·manifest를 실행 폴더로 복사한다.
  MSBuild는 Visual Studio vcvars64 환경에서 실행한다(직접 실행 시 MSPDB140 버전 오류가 발생했음).

사용자 확인: x64 Debug 실행 → 대기/이동/Shift 달리기와 벽 앞 정지 → 방향 전환 → Esc 일시정지 →
횃불 장착 → 저장/불러오기 후 모습 확인. 모델이 사라지거나 중복 표시되지 않는지,
팔·어깨와 꼬리 부착 위치, 나무 뒤 깊이 관계를 확인한다.
1920×1080 Release 성능 및 실제 플레이 검증은 별도이며 빌드/CPU 통과로 60FPS를 보증하지 않는다.
