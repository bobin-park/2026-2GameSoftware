# 모닥불·꼬리 횃불 적용

> 2026-10-28 최신 요청: 기존 Torch_v01의 실제 3D 메시를 꼬리 소켓에 연결했다.
> 아래 2D 몸체 기록은 폴백용으로 남긴다. Docs/Monkey_Runtime_v02.md 참고.

## 횃불 2D 교체 (2026-10-27)

횃불 손잡이는 Blender 렌더 대신 `Assets/Sprites/Fire/torch-body-2d.png`를 사용한다.
내장 이미지 생성으로 투명 배경의 굵은 먹선·황갈색 나무·크림색 천 손그림을 제작했다.
제작 프롬프트 요약: upright unlit torch handle, flat hand-drawn storybook survival sprite,
thick dark outline, ochre wood, cream cloth, transparent background, no 3D shading or flame.
휴대 불꽃은 공유 quad 셰이더의 평면 먹선·주황/노랑 색면 애니메이션으로 교체했다.
모닥불의 기존 메시·불꽃 시트와 연료·저장 기능은 유지한다. 기존 Blender 원본은 보존한다.

승인된 Blender 모닥불/불꽃 v02와 횃불을 기존 환경 메시·공유 quad 경로에 연결했다.
최신 사용자 지시대로 횃불은 손이 아니라 꼬리 끝에 붙는다. 전체 게임 실행/성능 확인은 별도다.

횃불 보유 자세는 꼬리 끝을 수평으로 연결하고 고리의 원본 가로 비율을 유지한다.
손잡이를 고리 내부 중앙에 맞추고 횃불을 조금 줄여 바깥쪽으로 기울였다.
일반 대기·걷기·채집 꼬리와 모닥불 설치·연료 규칙은 변경하지 않는다.

## 사용

- 생존 분류에서 모닥불 꾸러미(목재 4/돌 4), 꼬리 횃불(목재 2/미역 1)을 제작한다.
  주민 없는 생존 해금 규칙과 기존 제작법 인덱스를 유지하며 새 2개만 뒤에 추가했다.
- 꾸러미 선택 → 마을 빈 땅 클릭. 기존 배치/BFS/최대 16시설 규칙을 따른다.
  모닥불 초기 연료 60초, 가까이서 E로 목재 1개당 60초 보충, 최대 240초다.
  60초를 모두 넣을 공간이 없으면 목재를 소비하지 않는다. 소진 후 불만 꺼지고 시설은 남는다.
- 횃불은 슬롯 선택 중 꼬리 끝으로 감아 들고 연소한다. 다른 아이템을 선택하면 꺼지고 보관한다.
  초기 120초는 조정 가능한 초안이며, 소진하면 기존 내구도 만료 경로로 제거된다.
  `player/tail/torch`는 꼬리 자식 Actor이고 충돌체가 없다. 손/도구 기준점은 사용하지 않는다.
- 횃불 선택 중 꼬리 채집은 시작하지 않는다. 다른 아이템 선택 후 기존 채집을 사용한다.
  공격/기존 도끼·곡괭이 손 부착은 변경하지 않는다.
- ESC/안내로 게임 시간이 멈추면 연료도 멈춘다. 모닥불은 사망 대기 중 월드 시간과 함께 탄다.
  보관함/사망 가방의 횃불은 타지 않는다. 체온 보호·요리 보너스·적 회피는 아직 추가하지 않았다.

## 리소스·렌더

`Tools/Blender/export_fire_runtime.py`는 승인 .blend를 재저장하지 않고 다음을 만든다.

- `Assets/Models/Environment_v1/campfire.sgmesh`: 5917삼각형/17751정점. 정점색/법선 기반 공유 3D다.
  Blender 재질 그래프/범프 맵의 완전한 전달을 뜻하지 않는다.
- `Assets/Sprites/Fire/fire-loop.png`: 승인 발광 볼륨의 1024² RGBA/16프레임 베이크. 4초 반복/프레임 보간.
  횃불 변형에서는 모닥불 바닥 불씨 띠를 제외한다.
- `Assets/Sprites/Fire/torch-body.png`: 256×1024 몸체 베이크. grip_v=.28333333/flame_v=.90833333이다.
  아이템/캐릭터 2D 경계를 유지하고 꼬리 고리와 몸체를 정렬한다.
- `Art/Blender/FireRuntime_v01/manifest.json`: 내보내기 보고서. 중간 PNG 16장은 배포하지 않는다.

프로젝트 빌드 복사 대상에 포함했다. 초기화에만 로드하고 기존 환경 11종/8192 제출 상한·sprite 배치를 쓴다.
최대 16모닥불+1횃불의 17광원을 uniform으로 전달한다. 그림자 없는 거리 감쇠 조명이며 Blender 볼륨과 같은
렌더링은 아니다. 새 볼륨/GPU 패스·Actor/청크 GPU 캐시·조명별 draw·프레임별 파일 로딩은 없다.

## 저장·계측

쓰기 v9/읽기 v1~v9, 새 안정 ID torch/campfire_kit와 시설 campfire를 추가했다.
모닥불 연료 0~240, 횃불 슬롯의 정수 초(내구도)와 가방의 소수 초 누적을 보존한다.
슬롯을 보관/사망 이동할 때 소수 초는 별도 슬롯 상태가 아니므로 최대 1초 미만 오차가 있을 수 있다.
이전 파일의 시간 설정/시설/아이템/채집 기록을 보존하며 오프라인 연료 감소나 자동 초기화는 없다.
사용자 세이브는 직접 수정/삭제하지 않았다.

연료는 기존 HomeBase CPU, 렌더는 World GPU, 업로드/draw는 DrawCallCounter를 재사용한다.
스키마 v1 추가 gauge fire_light_sources(0~17), tail_torch_active(0/1), 기존 sprite_atlas_bytes에 새 텍스처를 포함한다.
17광원/블렌딩/메시 비용은 늘 수 있다. glFinish나 중첩 GPU scope는 없고 FPS 향상을 주장하지 않는다.

## 검사·사용자 확인

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/export_fire_runtime.py
.\Tests\Run_Lifecycle_Validation.cmd CraftingTests HomeBaseTests SurvivalStartTests FireSurvivalTests SaveGameTests
.\Tests\Run_Fire_Render.cmd
```

CPU 회귀는 제작/시설/연료·소진/일시정지/꼬리 Actor/저장과 이전 버전 호환을 확인한다.
예전 120초 하루를 전제한 음식 fixture는 시간 설정을 명시하고, 이전 버전 fixture는 해당 버전의
tutorial/torch_clock/recipe 문법을 구성하도록 갱신했다. RendererHUD 구문 검사도 수행했다.
Crafting/HomeBase/SurvivalStart/FireSurvival CPU 검사와 저장 메모리·파일 검사를 통과했다.
파일 교체 검사는 sandbox의 OS 임시 폴더 접근 거부 후 승인된 동일 검사로 재실행해 통과했다.
임시 파일 검사는 테스트가 만든 고유 폴더에만 수행했고 사용자 세이브에는 쓰지 않았다.
별도 숨김 GL의 실제 SpriteWorldRenderer/Environment3D에서 꼬리 횃불 네 방향·선택 해제·야간 소화를 확인한다.
`01_tail_torch_engine.png`, `02_campfire_engine_night.png`는 격리 시험 장면이며 실제 플레이/FPS 증명이 아니다.

사용자: x64 Debug 재빌드 후 생존 제작, 꼬리 부착/걷기/회전/슬롯 변경, 채집 제한/해제,
모닥불 설치/E 보충/꺼짐, ESC 정지와 저장·불러오기를 확인한다. 체온 효과는 후속 범위다.
