# Blender 환경 임포트 2a — 정점색·바람 (2026-10-26)

> 후속 2b: 사용자가 나무·바위 외형을 정상 확인하고 질감 강조(2번)를 선택했다.
> UV/접선·텍스처/노멀/범프/거칠기 연결과 68-byte v2 포맷은 Blender_Environment_Materials.md를 따른다.
> 아래는 보존된 2a 기록이다. 2b 전체 게임/성능 검증과 2c 뼈/클립 연결은 구분한다.

사용자 목표는 **1920×1080·60FPS**다. 실제 성능 측정/보장 수치가 아니다.
이전 생존 단계의 주민 없는 제작/설치·사망 위치 E 회수·미회수 물품 저장은 사용자가 정상 실행을 확인했다.

## 이번 연결과 남은 범위

- 기존 `StylePilot_v02/Forest_Tone_Pilots_v02.blend`를 읽어 나무/이끼 바위의 삼각형·법선·정점색·바람 가중치를 내보낸다.
- 원본 .blend/재질/텍스처/골격/리그/클립·종전 버전은 덮어쓰거나 삭제하지 않는다. 미리보기 지면/조명/카메라는 내보내지 않는다.
- `Environment3D`가 초기화 때 실행 파일 옆 모델을 읽어 기존 공유 VBO/인스턴스 배치로 렌더링하도록 연결했다.
  누락·손상·미지원 파일은 기본형 Tree/Rock으로 fallback하며 다른 종류/월드 생성은 바꾸지 않는다.
- 이번 v1 런타임은 정점색과 작은 셰이더 바람뿐이다. **UV·텍스처·노멀맵·범프·거칠기·스켈레톤/스키닝·클립 재생은 아직 연결하지 않았다.**
  다음 2b는 UV/접선·텍스처 재질, 2c는 뼈대/클립 시험 경로다. 2단계 전체 완료로 표시하지 않는다.
- 현재 Tree 한 종류를 시험 활엽수로 교체하는 공통 경로다. 바나나나무/야자수의 종별 런타임 교체는 이후 환경 제작 묶음이다.
- 캐릭터·아이템·드롭 돌·수집 열매는 기존 2D다. Actor/부모 행렬·가시성·화면 컬링·채집 상태/보상·충돌·BFS·저장은 유지한다.

## 산출물과 초기 예산

| 모델 | 원본 삼각형 | 런타임 삼각형 | 비인덱스 정점 | 파일 bytes |
|---|---:|---:|---:|---:|
| 활엽수 | 16,532 | 5,977 | 17,931 | 717,272 |
| 이끼 바위 | 7,067 | 2,985 | 8,955 | 358,232 |

- 위치: `SimpleGame/Assets/Models/Environment_v1/{broadleaf,moss_rock}.sgmesh`, `manifest.json`.
- 축은 Blender `(x,y,z)` → 게임 `(x,z,-y)`로 회전한다. determinant +1이고 법선도 회전/정규화한다.
  반전된 원본 변환은 삼각형 winding을 보정한다. Armature 변형은 제외한 rest 형상이며 바람을 중복 베이크하지 않는다.
- 바닥은 Y=0으로 맞춘다. 나무 높이 1.02/수관 폭 최대 1.10, 바위 높이 최대 .60/폭 .80의 초기화된 단위 모델이다.
  실제 크기는 기존 Actor/인스턴스 배율을 사용한다. 기존 물리 충돌 크기를 메시 외곽으로 자동 변경하지 않는다.
- Blender 선형 Color를 display sRGB로 변환한다. 기존 게임의 근사 gamma/면 조명을 유지하므로 Blender 조명과 동일한 화면은 아니다.
- 밑동/바위 sway는 0이다. 나무 상단만 약하게 흔들며 월드 위치로 위상을 달리한다.
  시간은 world.time을 사용해 일시정지 시 멈춘다. 이는 원본 11본 리그/클립의 런타임 재생이 아니다.
- 삼각형 예산은 첫 감축본이며 LOD/60FPS 검증 완료를 뜻하지 않는다. 잎 실루엣/바위 이끼 경계는 실제 게임에서도 확인한다.

## 파일 v1과 방어적 로딩

Little-endian 헤더 32 bytes, 뒤에 비인덱스 삼각형 정점 배열을 둔다.

| offset | 항목 | bytes |
|---:|---|---:|
| 0 | magic `SGMESH1` + NUL | 8 |
| 8 | version=1 | 4 |
| 12 | stride=40 | 4 |
| 16 | vertex_count | 4 |
| 20 | payload_bytes | 4 |
| 24 | FNV-1a 64-bit payload checksum | 8 |

정점은 float32 위치3·법선3·display RGB3·sway1이다. 환경용 `EnvironmentVertex` 40 bytes와
물 전용 `LakeVertex` 36 bytes를 분리하고 물 VAO의 sway attribute는 비활성/0으로 둔다.

`EnvironmentMesh`는 버전/stride·0 초과 90,000 이하·3의 배수·정확한 파일 길이·체크섬·유한값·단위 법선·색/가중치 0~1·
좌표 범위/접지·퇴화 삼각형을 검사한다. 실패 시 출력 데이터와 기존 메시를 변경하지 않는 임시 로딩 방식이다.
체크섬은 우발적 손상 검출이며 보안 인증/암호화가 아니다. v1에 UV/뼈 데이터를 조용히 덧붙이지 않는다.

## 생성·확인 명령

프로젝트 루트 PowerShell에서 실행한다. 내보내기는 같은 폴더의 생성된 .sgmesh/manifest만 재생성한다.
수동 수정한 런타임 산출물은 먼저 별도 이름으로 보관한다.

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/export_environment_meshes.py
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/validate_environment_export.py -- --render
.\Tests\Run_Environment_Import_Validation.cmd
```

`build-only` 인자를 주면 CPU 테스트를 컴파일만 한다. 프로젝트 빌드 후 모델/manifest는 실행 파일 옆 Assets에 복사된다.
런타임은 cwd나 Art 원본을 탐색하지 않는다. 임의 source .blend를 배포 실행 파일에 넣을 필요가 없다.

## 검증 경계와 사용자 확인

- Blender 실제 내보내기 성공. C++ 실제 파일/손상·원자성 검사 24건과 기존 Environment3D 분류 테스트 실행 통과.
- 같은 원본 재수출 전후 두 .sgmesh의 SHA-256이 같고 원본 .blend의 SHA-256도 유지됨을 확인했다.
- Environment3D/SpriteWorldRenderer/로더/Profiler는 MSVC /Zs 구문 검사 통과. 프로젝트 XML 파싱 확인.
- 독립 Blender 재수입 검사 20건을 통과하고 `Art/Blender/RuntimeImport_v01/Renders/01_exported_mesh_check.png`를 렌더했다.
  이것은 내보낸 파일의 형태/법선/정점색 점검 이미지이며 **게임 화면/셰이더 실행/FPS 검증이 아니다**.
- 게임 전체 빌드/실행과 Release 성능 측정은 수행하지 않았다. 새 환경의 시각·충돌/가림은 사용자 확인이 남아 있다.

x64 Debug 재빌드 후 콘솔 `environment_mesh_loaded model=1 vertices=17931`, `model=2 vertices=8955`를 확인한다.
나무/이끼 바위의 비율·접지·색·작은 바람·일시정지, 호수 깨짐 없음, 돌 아이콘/열매/사망 드롭의 2D 유지,
채집/거점/미리보기·외부 청크 해제/재방문·저장 왕복을 확인한다. 파일 누락/손상 테스트는 배포 복사본만 별도 백업해 사용한다.

같은 x64 Release·1920×1080·seed/줌/동선에서 CPU/GPU World·충돌·scene_sync·메모리/업로드를 측정한다.
Profiler의 `environment_imported_models=2`, `environment_imported_vertices=26886`으로 초기화 성공을 확인할 수 있으나,
이 숫자만으로 화면 품질이나 60FPS 달성을 판정하지 않는다. 현재 렌더/해상도 설정은 임의로 강제 변경하지 않았다.
