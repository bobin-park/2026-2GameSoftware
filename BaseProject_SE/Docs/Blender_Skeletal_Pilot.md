# Blender 골격 전달 2c — 나무 바람 시험 (2026-10-26)

> 후속 확인: 사용자가 활엽수 2c 실행 항목을 모두 정상으로 확인했다. 성능 측정은 별도다.
> 바나나나무/야자수의 수종별 공유 클립 확장은 Docs/Blender_Tree_Species.md를 따른다.
> 아래 수치와 범위는 최초 활엽수 한 종 시험의 기록이다.

사용자가 2b의 강조된 재질이 게임에 잘 적용되었음을 확인했다. 같은 원본의 11본 나무 리그로
골격·스킨 가중치·클립 내보내기/CPU 보간/GPU 변형의 최소 경로를 연결한다.
캐릭터나 보스를 제작한 단계가 아니며, 기존 원숭이·아이템·열매·드롭의 2D 표현은 유지한다.

## 적용 범위

- 원본 `Art/Blender/MaterialPilot_v03/Forest_Materials_Emphasized_v03.blend`의
  root/crown/spray 9개, 총 11본·30fps·4초 바람 동작을 사용한다. 원본/메시/맵은 수정·재저장하지 않는다.
- 배포: `SimpleGame/Assets/Models/Environment_Skin_v1/broadleaf.sgskin`(412,760 bytes), manifest.
  기존 v2 메시 17,931정점의 payload checksum과 정점 수가 정확히 일치해야 읽는다.
- 메시는 종전 68 bytes 그대로다. 뼈 ID 4개(uint8)·가중치 4개(float), 별도 20-byte 스킨 버퍼를 사용한다.
- 기존 Decimate 결과의 가중치를 보존한다. 최대 4개, 합 1이며 밑동은 root 고정이다.
- CPU는 부모 순서의 로컬 위치/단위 쿼터니언을 보간하고 bind 역행렬을 곱해 팔레트를 만든다.
  회전은 최단 경로 SLERP(가까운 각도는 정규화 보간)로 처리하며 행렬 선형 보간으로 체적을 줄이지 않는다.
- GPU가 위치·법선·접선을 변형한다. 스킨이 켜진 나무에는 종전 셰이더 sway를 중복 적용하지 않는다.
- 하나의 공유 메시/스킨 VBO와 std140 UBO(8,192 bytes)의 4개 위상 팔레트를 사용한다. 위치 해시로 위상을 선택하므로
  나무마다 재생 객체·메시·Draw Call을 만들지 않는다. 팔레트 비용은 나무 수가 아니라 4×11본에 비례한다.
- world.time을 소비하므로 기존 일시정지를 따른다. 달력/게임 규칙을 갱신하거나 바람으로 충돌체를 옮기지 않는다.
- 누락/손상/구버전 메시와의 불일치 시 원자적으로 로딩을 거부하고 정점색/재질과 기존 sway를 유지한다.
  물은 별도 36-byte 정점, 스킨 속성 12/13 비활성·skinningEnabled=0을 유지한다.

## v1 파일 규약

little-endian, 64-byte 헤더와 연속 payload. FNV-1a는 우발적 손상 검사이며 인증이 아니다.

| byte offset | 항목 |
|---:|---|
| 0 | magic `SGSKIN1\0`, 8 bytes |
| 8 | version=1, uint32 |
| 12 | bone_count, uint32, 1~32 |
| 16 | vertex_count, uint32, 1~90,000이며 연결 메시와 일치 |
| 20 | frame_count, uint32, 2~1201; 닫힌 끝 샘플 포함 |
| 24 | fps, float32, 1~60 |
| 28 | duration_seconds, float32, 0 초과~20 |
| 32 | 연결 메시 payload checksum, uint64 |
| 40 | payload_bytes, uint32 |
| 44 | reserved=0, uint32 |
| 48 | payload checksum, uint64 |
| 56 | reserved=0, uint64 |

payload: 본당 parent int32(-1 root, 이후 부모가 먼저 나오는 순서)/ASCII name[32]/bind TRS[10 floats],
정점당 ID4+weight4, 프레임 우선 순서의 본별 TRS[10 floats]다. TRS는 위치3/XYZW 회전4/scale3이다.
v1은 **양의 단위 scale만** 지원한다. 비균일 본 스케일·shear는 조용히 근사하지 않고 거부한다.
Blender 좌표/크기/접지 변환을 뼈의 rest/pose 양쪽에 적용하며 bind를 역으로 상쇄한다.
부모 순서·고유 이름·유한값·쿼터니언 길이·가중치/합·ID 범위·정확한 파일 길이·닫힌 끝을 검사한다.
프레임 수/샘플률/시간의 일치도 확인하고 큰 시각은 나머지를 먼저 계산한다.

## 검증과 재생성

프로젝트 루트 PowerShell:

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/export_skeletal_pilot.py
.\Tests\Run_Skeletal_Validation.cmd
.\Tests\Run_Environment_Import_Validation.cmd
.\Tests\Run_Environment_Material_Render.cmd
```

내보내기는 skin v1과 `Art/Blender/SkeletonImport_v01/{validation.json,reference.tsv}`만 재생성한다.
수동 편집한 sidecar는 재생성 전 별도 이름으로 보관한다. 원본 .blend와 승인된 v2 메시/맵은 덮어쓰지 않는다.
cmd는 build-only 인자로 컴파일만 할 수 있다. 별도 GL 검사 외에 게임 빌드/실행은 하지 않았다.

- Blender 7항목: 기존 메시 일치, 원본 불변, 가중치 합, 밑동, 루프 끝, root 고정, 실제 뼈 움직임 통과.
- 골격 CPU 126건 통과. 합성 2본의 90도 회전/반각 거리 보존, 부호가 반대인 동일 쿼터니언,
  반복/음수/큰/비유한 시각, 손상/용량/계층/가중치/키 프레임/루프/메시 불일치의 원자성 검사 포함.
- 실제 Blender pose-bone 기준 행렬 88개와 CPU 샘플 비교: 최대 절대 오차 약 0.000017695(허용 0.0002).
- 기존 환경 로더/재질 CPU 63건과 환경/아이템 분류 회귀 통과.
- 별도 숨김 OpenGL에서 실제 환경 셰이더·스킨 활성·같은 시각의 재현·4초 루프·맵/호수/바인딩/해제 검사 통과.
- 실제 정점 셰이더의 transform feedback으로 17,931정점×5시각을 비교했다.
  GPU/CPU 위치 최대 차이 약 0.000000120, 법선 길이/접선 직교와 밑동 고정 검사 통과.
  GPU readback은 검사 프로그램에만 있으며 게임 루프/프로파일링에 넣지 않았다. glFinish는 사용하지 않는다.
- `Renders/01_engine_wind_frame0.png`, `02_engine_wind_frame30.png`는 실제 환경/후처리 셰이더의 별도 시험 이미지다.
  게임 플레이 화면·성능 증명이 아니다. Source SHA-256 보존, 프로젝트 XML/구문/포맷 확인도 별도로 수행한다.

## 성능·수명

CPU `skeleton_import`(ms)은 sidecar 읽기/검증/bind 계산, `animation_sample`(ms)은 보이는 나무의 4위상 계산/업로드다.
gauge `skeleton_bones=11`, `skeleton_vertices=17931`, 프레임 counter `animation_palettes=4`,
`animation_uniform_bytes=2816`(44행렬×64 bytes)을 추가한다. 나무가 안 보이면 팔레트 작업량은 0이다.
이 필드는 팔레트 UBO 갱신 bytes이며 gpu_upload_bytes에 포함되는 부분집합이므로 두 값을 합산하지 않는다.
팔레트는 큰 일반 vertex uniform 배열 대신 공유 UBO(binding 3)에 두고, 실제 본 11개씩의 구간만 갱신한다.
스킨 VBO는 공유 환경 정점 수×20 bytes를 초기화 때 한 번 업로드/해제하며 기존 DrawCallCounter를 사용한다.
매 프레임 정점/파일 로딩·개별 청크/Actor 골격 GPU 캐시·새 GPU 패스는 없다.
같은 Release·1920×1080·seed/줌/나무 수/동선에서 CPU/GPU World·scene_sync·충돌과 프레임 p95를 비교해야 한다.
60FPS 달성이나 성능 향상을 검증했다고 표시하지 않는다.

## 게임에서 사용자가 확인할 것

1. x64 Debug 재빌드. 모델/맵과 함께 skin 폴더가 실행 파일 옆 Assets로 복사된다.
2. 콘솔 `environment_skin_loaded bones=11 vertices=17931 duration_seconds=4`를 확인한다.
3. 줄기 밑동이 고정되고 가지·수관 군집이 부드럽게 움직이는지, 4초 경계에서 튀지 않는지 확인한다.
4. ESC 일시정지/복귀, 확대/축소, 낮밤 재질·호수·아이템, 채집/충돌/외부 청크 재방문을 확인한다.
5. 같은 Release 조건의 성능은 별도로 측정한다.

이번은 한 개 반복 클립/32본 한도/단위 스케일의 전달 시험이다. 캐릭터 3D 전환·다중 클립 선택/전환·이벤트·
공격 소켓·루트 모션·보스 리그는 해당 제작 단계에서 확장한다. 2단계 전체의 실제 게임 확인을 받은 뒤
3단계 최소 환경/나무 3종·생존 거점 순환으로 진행하며 주민 교류는 마지막이다.
