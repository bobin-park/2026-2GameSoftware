# 모닥불 모델 시안 — 이미지 승인 대기

사용자 요청에 따라 추천안의 Blender 모델/이미지만 제작한다. 게임 적용은 이미지 승인 이후다.
앞 단계의 나무 3종/갈색 줄기/가까운 코코넛 배치는 사용자 정상 작동 확인을 받았다.

## 불꽃 개선 v02 — 사용자 승인

사용자가 불꽃 개선안을 승인하고 휴대용 횃불도 함께 제작하도록 요청했다.
승인된 모닥불은 아직 게임에 연결하지 않았다. 횃불은 `Art/Blender/Torch_v01/`의 별도 시안으로 제작한다.
나무 손잡이·천을 감싼 머리·그립 끈과 Grip_Anchor/Flame_Anchor를 구성하고, 모닥불과 같은
주황색 외곽/밝은 중심의 불꽃을 작게 조정했다. 캐릭터 실제 손 부착·휴대 동작·게임 조명/연료는 미구현이다.
현재 캐릭터/아이템 2D 경계를 임의로 변경하지 않았다. 원본은 `Woodland_Handheld_Torch_v01.blend`,
이미지는 `Renders/01_torch_comparison.png`, `02_torch_night_detail.png`다. 횃불 외형은 사용자 확인 대기다.

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/build_torch_preview.py
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/validate_torch_preview.py
```

사용자가 불꽃 퀄리티 개선을 요청해 v01을 보존하고 `Art/Blender/Campfire_v02/`에 새 시안을 제작한다.
원본은 `Woodland_Campfire_Fire_v02.blend`, 이미지는 `Renders/01_refined_comparison.png`와
`02_refined_night.png`다. v01의 돌·장작 정점/면·변환·색은 해시로 비교해 유지한다.

불투명 단색 불꽃 대신 5갈래×안/밖 10개 레이어에 노이즈로 흐트러지는 발광 볼륨,
밝은 중심~금빛~주황색의 높이별 그라데이션과 가장자리 감쇠를 구성했다.
드문 불티 13개, 옅은 연기, 작은 범위의 빛 번짐과 주변 반사광을 더했다.
불꽃 11본 리그/불티·노이즈의 4초 반복 키를 포함한다. 실제 게임에 볼륨/새 패스를 추가하지 않는다.
승인된 외형을 기존 sprite/quad 이펙트로 옮기는 작업과 성능 검증은 게임 적용 단계의 별도 범위다.

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/refine_campfire_fire.py
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/validate_campfire_fire_v02.py
```

재생성은 Campfire_v02의 같은 이름 파일만 덮어쓴다. 수동 편집본은 다른 이름으로 보관한다.
아래 v01 수치/이미지는 첫 시안의 기록이며, 최신 승인 대상은 v02다.

## 산출물

- `Art/Blender/Campfire_v01/Woodland_Campfire_v01.blend`: 편집 가능한 원본.
- `Renders/01_lit_unlit_comparison.png`: 꺼진 상태/점화 상태의 쿼터뷰 비교.
- `Renders/02_night_detail.png`: 야간 조명 제안. 실제 게임 화면/조명 구현 결과가 아니다.
- `manifest.json`, `validation.json`: 모델 구성과 저장 원본 검사 결과.

기존 승인된 Stone/Bark의 BaseColor/NormalGL/Height/Roughness를 공유하고 원본 안에 패킹했다.
돌 테두리 12개, 나이테/갈라짐이 보이는 장작 5개, 재/숯을 구성했다.
정적 몸체 6,500삼각형, 분리된 불꽃/불씨 시안 1,128삼각형이다. 런타임 LOD/예산은 적용 단계에서 검토한다.
불꽃은 root+8본/4초 바람 루프의 편집용 리그를 포함한다. 정적 돌/장작에는 불필요한 골격을 붙이지 않았다.
플랫폼/배경/조명/문자는 `Presentation_NOT_EXPORT`용이며 시설 모델에 포함하지 않는다.

불꽃 메시·리그는 시각 승인용이다. 실제 게임 이펙트는 프로젝트 원칙에 따라 기존 2D/공유 quad 경로를
재사용하는 방향으로 별도 연결한다. Blender 발광/점광원이 엔진에 자동 전달된다고 가정하지 않는다.
연료/제작/설치/저장/체온/야간 게임 규칙과 게임 소스·배포 Assets는 이번 작업에서 수정하지 않았다.

## 재생성과 검사

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/build_campfire_preview.py
& 'C:/Program Files/Blender Foundation/Blender 5.2/blender.exe' --background --factory-startup --python-exit-code 1 --python Tools/Blender/validate_campfire_preview.py
```

재생성은 Campfire_v01의 동일 이름 원본/렌더/보고서만 덮어쓴다. 수동 편집본은 별도 이름으로 보관한다.
저장 원본 재열기, 유한 메시, UV/정점색/흔들림 속성, 맵 패킹, 9본/루프/움직임/root 고정,
이미지 파일을 검사했다. 두 렌더를 눈으로 확인했다. 게임 빌드/실행/성능 측정은 하지 않았다.

사용자에게 돌 모양·장작 구성·불꽃 크기/색감 확인을 요청하고, 승인 후에만 게임 연결을 진행한다.
