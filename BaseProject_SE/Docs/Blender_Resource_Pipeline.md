# Blender 리소스 제작 순서

> 2026-10-26 최신 지시: 생존·몬스터·보스가 우선이고 주민 모델/교류/서사는 마지막이다.
> 기존 제작물은 보존하며 현행 적용 상태와 신규 제작 계획은 구분한다.
> 기능·리소스 우선순위의 기준은 Docs/Story_Gameplay_Resource_Plan.md다.
> 첫 보스는 겨울잠을 방해받은 거대 그리즐리 곰으로 확정했다. Blender 전신 메시·골격/리그·3패턴/2페이즈 클립·재질/맵은 기능 프록시 검증 뒤 제작한다.

2026-10-26 사용자 지정 순서를 따른다. 콘셉트는 손으로 빚은 동화책 속 동물 마을이다.
현재 단계는 **3단계 시작: 바나나나무·야자수의 공유 메시/재질/리그 게임 연결**이다.
사용자 목표는 1920×1080·60FPS다. 기존 생존 3항목은 사용자 실행 정상 확인을 받았다.
2a 나무·바위 외형, 2b 강조 재질, 2c 활엽수 바람/일시정지는 사용자 정상 확인을 받았다.
신규 두 수종 게임 확인과 Release 성능 측정은 별도다. `Docs/Blender_Tree_Species.md` 참고.
현행 리그 전달은 `Docs/Blender_Skeletal_Pilot.md`, 재질은 `Docs/Blender_Environment_Materials.md`를 따른다.

## 다음 제작 단계 이미지: 나무 3종

2026-10-26 추가 이미지 요청에 따라 `Art/Blender/Trees_v01/`에 활엽수·바나나나무·야자수의
실제 Blender 모델 비교 렌더를 제작했다. 이는 다음 리소스의 시각화이며 2단계 엔진 로더가 완료됐다는 뜻은 아니다.

- 원본 `Woodland_Banana_Palm_v01.blend`, 이미지 `Renders/01_tree_collection.png`.
- 활엽수는 기존 v02 형태를 재현했다. 바나나나무는 넓고 처지는 잎 9장, 감싸는 줄기,
  나무에 붙은 바나나 송이와 꽃을 구성했다. 야자수는 기운 줄기·잎자국 마디·깃털형 잎 10개와 코코넛을 구성했다.
- 잎의 UV/Color/sway_weight, 재질과 2종 공유 1024px 텍스처 세트(8장), 각 나무의 4초 바람 리그 포함.
- 나무에 붙은 시험용 열매는 원본 모델의 일부다. 현재 게임의 2D 아이템/드롭/채집 상태를 변경하지 않았다.
- Blender 접지·메시 속성·스킨 가중치·바람 루프 검사만 수행한다. LOD/내보내기/게임 적용·성능 검증은 별도다.
- 종별 상세 렌더 `02_banana_detail.png`, `03_palm_detail.png`도 제공한다.

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --factory-startup --python Tools/Blender/build_tree_collection.py
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --factory-startup --python Tools/Blender/validate_tree_collection.py
```

재생성 시 Trees_v01의 동일 이름 산출물만 덮어쓰므로 수동 편집본은 별도 이름으로 보관한다.

## 품질 개선 v02

사용자의 추가 요청에 따라 v01을 덮어쓰지 않고 `Art/Blender/StylePilot_v02/`에 새 원본과 렌더를 제작했다.

- `Forest_Tone_Pilots_v02.blend`: 기존 구형 수관 대신 실제 곡면 잎 585장을 9개 군집 메시로 구성했다.
  잎 끝의 휨, 중앙 능선, 색 변화와 잎맥 텍스처를 더했다. 알파 카드가 아닌 실제 불투명 표면이며
  게임의 후면 컬링을 고려해 앞면 법선을 위쪽으로 정렬했다.
- 줄기: 곡선 분기, 접선 방향 단면, 비대칭 껍질 요철, 7개 뿌리, 입체 옹이와 흐르는 껍질 무늬.
- 바위: 넓은 절단면과 지면 접촉부, 석재 색 변화·층리, 작은 파편. 이끼는 바위의 실제 삼각형을
  세분·곡선 마스크로 잘라 만든 경계 메시와 짧은 잎으로 구성해 v01의 각진 경계를 줄였다.
  임의 XY 격자를 투영하는 방식의 능선 교차를 피하고, raycast 검사로 표면 간격도 확인한다.
- 4종 1024² 텍스처 세트(총 16장). Color 속성과 BaseColor 변조를 곱하고 NormalGL/Height/Roughness 사용.
  노멀은 높이 맵 미분으로 생성하며 고해상도 조각에서 베이크한 것이 아니다.
- root/crown/9개 spray의 총 11본 리깅. 30fps, 표시 1~120프레임, 121프레임에 닫히는 4초 바람 루프.
- 주 렌더는 v01과 같은 카메라 방향·직교 크기·조명·노출·해상도다. 메시·재질 변경을 비교할 수 있다.
  정점색 근사 렌더와 바위 근접 렌더도 제공한다. 미리보기 지면과 스튜디오는 게임용 자산이 아니다.
- v01보다 메시가 늘었다. 정확한 수는 v02 `manifest.json`/`validation.json`에 기록한다.
  아직 LOD, 엔진 내보내기·적용, Release 성능 측정은 수행하지 않았다. 렌더 품질을 게임 FPS 보장으로 보지 않는다.

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --factory-startup --python Tools/Blender/build_style_pilot_v02.py
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --factory-startup --python Tools/Blender/validate_style_pilot_v02.py
```

재생성은 v02 산출물만 덮어쓴다. 수동 편집본은 먼저 별도 이름으로 저장한다.
v02 소스 컬렉션은 `Pilot_v02_Broadleaf`와 `Pilot_v02_MossRock`이며 기존과 같은 인스턴스 미리보기 방식이다.

## 단계와 완료 경계

1. 두 시험 모델을 Blender에서 제작하고 쿼터뷰 렌더로 톤을 정한다.
2. 내보내기/엔진 로더·환경 재질/바람과 캐릭터 스키닝/클립의 최소 전달 경로를 만든다.
3. 나무 3종·바위·지면/호안과 최소 거점 환경을 게임에 연결한다. 주민별 집/일터 전체는 미룬다.
4. 원숭이 전신·꼬리·기본 이동/채집/전투와 생존 장비의 접점을 만든다.
5. 필수 생존 장비/시설(무기·보호구·횃불·모닥불·보관/조리)을 필요한 묶음부터 최종 제작한다.
6. 일반 몬스터 1종의 전조/타격/피격/죽음을 확인한 뒤 두 번째를 제작한다.
7. 첫 보스는 단순 모형으로 3패턴·2페이즈·전장/판정을 먼저 시험하고 최종 전신/리그/클립/효과를 만든다.
8. 보상 아이템/제작품·후속 생존/보스를 확장한다. **주민 모델·교류·일정·개인 서사는 마지막**이다.

최신 사용자 요청은 캐릭터·생물도 후속 제작 대상으로 포함한다. 기존 Hybrid_3D_World.md의
캐릭터/아이템 2D는 **현재 런타임 상태**이며 영구적인 신규 제작 금지 규칙이 아니다.
교체가 검증되기 전에는 기존 스프라이트·아이콘·애니메이션과 게임 규칙을 유지한다.
원숭이·일반 몬스터·보스의 스키닝/클립 재생은 환경 정점 포맷만으로 구현되지 않는다.
기존의 주민 우선/모든 아이템 최종 제작을 마지막까지 미루는 순서는 이 생존·보스 우선 순서로 대체한다.
최소 전투 프록시와 무기 접점은 정교한 최종 모델보다 먼저 검증한다.

## 1단계 결과

- 원본: `Art/Blender/StylePilot_v01/Forest_Tone_Pilots_v01.blend`.
- `Pilot_Broadleaf`: 곡선 줄기·뿌리·가지·넓은 수관·실루엣 잎. root/crown 2본 리그,
  버텍스 그룹과 Armature modifier, 30fps 바람 루프 1~121프레임(표시 구간 1~120).
- `Pilot_MossRock`: 크기가 다른 바위 3개와 상부 면에 붙는 이끼. 정적인 모델이므로 리그 없음.
- 모든 메시: 편집 가능한 UV, 선형 공간 `Color` 코너 속성, `sway_weight` 점 속성.
  현재는 반복되는 타일 UV이며 유일 UV 아틀라스/고해상도 조각 베이크가 아니다.
- 4종 텍스처 세트: Bark/Foliage/Stone/Moss, 각 512² BaseColor/Height/Roughness/NormalGL.
  BaseColor는 중립 변조 맵이며 재질 고유색과 곱한다. Height에서 유도한 약한 접선 노멀과
  Bump 노드를 함께 사용한다. 실제 고해상도 조각에서 베이크한 노멀은 아니다.
- 외부 PNG와 packed image를 함께 보관한다. 노멀·높이·거칠기는 Non-Color,
  BaseColor는 sRGB. 정상적인 OpenGL +Y 노멀 규약을 사용한다.
- 렌더 `01_day_quarterview.png`: 텍스처·재질·Blender 조명 포함.
- 렌더 `02_vertex_color_approximation.png`: 색/노멀 텍스처 연결을 끊은 근사 비교.
  Blender 조명과 거칠기는 남으므로 엔진과 동일한 화면은 아니다.

렌더 카메라는 Blender (+X,-Y,+Z), 직교, 고도 약 35.26도다.
게임의 Y-up (+X,+Y,+Z) 쿼터뷰에 대응한다. 바닥·스튜디오·조명은 미리보기 전용이며 내보내지 않는다.
소스 컬렉션은 view layer에서 제외하고 스테이지에 컬렉션 인스턴스를 배치했다.
편집 시 Outliner에서 해당 소스 컬렉션의 체크를 켜고 스테이지 인스턴스를 숨기면 된다.

## 재생성 및 검사

프로젝트 루트 PowerShell에서 실행한다. 기존 동일 이름 산출물을 재생성하므로
Blender에서 수동 편집한 버전은 다른 이름으로 저장한 다음 실행한다.

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --factory-startup --python Tools/Blender/build_style_pilot.py
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --factory-startup --python Tools/Blender/validate_style_pilot.py
```

Blender 검사는 UV/재질/정점 속성·접지·삼각형 수·텍스처·리그의 실제 변형과 루프 연결을 확인한다.
이는 게임 실행·성능·GL 셰이더 검증을 대체하지 않는다.

## 2단계에서 지킬 포맷과 경계

2b 최신: 환경 GPU 정점과 v2 파일은 UV2/접선4/재질1을 더한 **17 float(68 bytes)**다.
v1 파일은 40 bytes로 계속 읽어 정점색 전용으로 확장하고, 물은 **별도 36 bytes**를 유지한다.
새 환경 재질은 공유 배열 2개·4층·mip을 사용하고 캐릭터/아이템·물의 재질과 분리한다.
2c는 20-byte 별도 스킨 스트림/SGSKIN1 sidecar와 4개 공유 팔레트를 사용한다. 캐릭터 교체는 아직 아니다.
아래 2a의 10-float 한계는 당시 기록이며, 새 스킨/클립 전달은 Blender_Skeletal_Pilot.md를 따른다.

2a에서 환경을 `EnvironmentVertex`의 위치·법선·색·흔들림 가중치 **10 float(40 bytes)**로 분리했다.
호수는 `LakeVertex`의 **9 float(36 bytes)**와 별도 VAO를 그대로 유지한다. 물의 sway attribute는 비활성/0이다.

- Blender `(x,y,z)` → 게임 `(x,z,-y)`, 법선도 같은 회전. 좌표계 회전의 determinant는 +1.
- 원점은 접지 중심. 시험 모델 높이를 그대로 런타임 배율에 넣지 않고 기존 Actor 크기와 대조한다.
- 색 공간을 명시한다. 현재 엔진 색 보정과 Blender 선형 속성을 그냥 연결하면 톤이 달라진다.
- 파일 버전·정점 수/용량 상한·삼각형 정렬·유한값·법선·범위 검사 후 임시 버퍼에서 원자적으로 적용.
- 공유 모델별 초기화 1회 로드/업로드. 기존 인스턴스 배칭·Actor·충돌·청크 수명·계측 유지.
- 기존 모델 fallback 보존, 프레임별 I/O와 청크별 GPU 캐시 금지.
- 10 float 경로는 UV/접선/뼈 인덱스·가중치를 담지 않는다. 따라서 시험 모델의
  텍스처·노멀맵·범프·리깅이 런타임에서 자동 작동한다고 표현하지 않는다.
  이번에는 정점색과 셰이더 바람만 연결했다. 텍스처/스키닝은 2b/2c로 이어서 구현한다.

## 후속 확인

게임 적용 단계에서 x64 Debug로 사용자가 나무·바위 비율, 캐릭터와의 조화,
가림·접지·낮밤 톤·채집·충돌을 확인한다. 성능은 같은 Release/seed/해상도/카메라 조건에서
Docs/Performance_Profiling.md대로 비교하며 Blender 렌더 속도로 게임 FPS를 추정하지 않는다.
