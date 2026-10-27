# 겨울 그리즐리 손그림 컷아웃 애니메이션 1차

## 렌더러 초기화 수정

사용자 실행 로그의 frame_id=0 종료와 정상 배포된 PNG를 확인했다.
원인은 LoadAtlas가 decoded 버퍼 요청 경로에만 width/height를 기록하여,
GPU 업로드만 요청한 보스 시트의 출력 크기가 0×0으로 남은 것이었다.
성공한 디코드의 크기를 두 경로 모두 반환하고 선택 출력 포인터의 null을 검사하도록 수정했다.
보스 크기 검사 실패 시 기대/실제 크기를 콘솔에 남기며, 숨김 GL 회귀에 unit 11의 실제 크기 검사를 추가했다.
게임/저장/이미지 자체는 변경하지 않았다. C++ 문법 검사를 수행했으며 전체 게임 재실행은 사용자 확인 항목이다.

승인한 `Art/Concept/Grizzly_v02/grizzly-design-v2.png`를 Blender에서 2D 스킨 메시로 구성했다.
새 3D 곰을 렌더한 것이 아니며 원화의 먹선·해칭·눈/흙 무늬를 유지한다.

## 결과물

- 저작: `Art/Blender/GrizzlyCutout_v01/Woodland_Grizzly_Cutout_v01.blend`.
  7,857정점 UV 메시, 9본 armature/가중치, 색/알파를 사용한 평면 emission 재질, packed 원화.
- 액션 12개 × 8프레임 = 96프레임. 개별 PNG와 manifest, 시작/끝 접촉 시트 포함.
- 런타임: `Assets/Sprites/Grizzly/grizzly-cutout-v1.png`, 2048×3072 RGBA8, 256×256 프레임,
  가로 8/세로 12. 기본 픽셀 상주량 25,165,824 bytes. 초기화 1회 로드·종료 시 해제한다.
- 미리보기: 같은 Art 폴더의 `motion-review.mp4`(24초/192프레임/512²)와 `preview.html`.
  HTML은 해당 폴더 구조 그대로 브라우저에서 열어 동작·프레임·좌우 반전을 확인한다.

## 동작과 연결

| 행 | 동작 | 게임 재생 |
|---|---|---|
| 0 | 대기/호흡 | 대기 샘플 |
| 1 | 걷기 | Chase |
| 2/3 | 휩쓸기 전조/타격 | 해당 Windup/Strike |
| 4/5 | 내려찍기 전조/타격 | 해당 Windup/Strike |
| 6/7 | 솟구침 웅크림/비행·착지 | 해당 Windup/Strike |
| 8 | 회복 | Recovery |
| 9 | 포효 | Emerging/Transition |
| 10 | 피격 | Chase/Recovery 중 짧은 반동 |
| 11 | 쓰러짐 | 격파 직후 1.4초, 마지막 0.25초 페이드 |

`GrizzlyAnimation.h`는 게임의 elapsed/timer를 읽어 재생 프레임만 계산한다.
전조·공격·회복/포효는 기존 상태 시간을 따라가고 별도 임의 애니메이션 시계로 타격을 발생시키지 않는다.
휩쓸기/내려찍기 첫 타격 프레임은 기존 판정의 첫 활성 틱에 맞춘 접촉 자세다.
솟구침의 실제 이동/높이는 기존 게임 규칙이 담당하고 시트는 팔다리 접기·펴기만 표현한다.
피격 모션은 공격 전조를 덮지 않는다. 쓰러짐 중에는 타격 대상/보스 Active 상태가 아니다.

hit/death visual remaining은 표현 전용·비저장 필드다. 저장 v11과 HP/피해·보상·재도전 규칙은 유지한다.
이탈/청크 해제/로드 시 표현 타이머를 초기화하고 기존 소유 Actor·공유 quad/texture 배칭을 재사용한다.
GL texture unit 11, shader kind 16을 사용하며 별도 GPU 패스·청크 GPU 캐시·프레임별 로딩은 없다.
기존 sprite_world_collect/World GPU·DrawCallCounter·sprite_atlas_bytes에 비용/용량을 포함한다.

## 의도적인 1차 범위

- 정면 좌측 사선 원화와 우측 반전만 있다. 후면/8방향 전용 원화를 제작한 것으로 표시하지 않는다.
- 단일 원화의 가중치 변형 방식이다. 가려진 팔/턱 내부를 새로 그린 부위 분리 리그나
  완전히 뒷발로 일어서는 재작화 애니메이션은 아니다. 큰 동작의 볼륨/겹침은 후속 보완 대상이다.
- 2D 비조명 재질이므로 불필요한 표면 노멀/범프를 위조하지 않는다. 게임의 기존 낮밤/불빛은 적용한다.
- 전용 음향·타격 FX·최종 굴/전장 리소스는 아직 제작하지 않았다. 6단계 전체 완료가 아니다.

## 검사와 재생성

Blender 5.2.2에서 다음을 실행했다.

```
blender --background --factory-startup --python Tools/Blender/build_grizzly_cutout.py
blender --background --factory-startup --python Tools/Blender/validate_grizzly_cutout.py
blender --background --factory-startup --python Tools/Blender/render_grizzly_motion_review.py
```

9본/12액션/96프레임, 모든 프레임 유효 알파·테두리 최소 13px 여백, 클립별 픽셀 변화,
원화 packed 상태와 비디오 192프레임/512²를 검사했다. 원화/Blender 렌더·영상 대표 프레임을 직접 확인했다.
Blender의 사용자 썸네일 캐시 쓰기 경고는 있었으나 원본 저장·렌더·검사는 성공했다.

`GrizzlyAnimationTests.cpp`에 행/프레임·첫 타격 프레임·우선순위·표현 타이머 회귀를 추가했다.
CPU/테스트 컴파일·링크와 렌더러 C++ 문법 검사는 실제 GL 셰이더/게임 실행 검증을 대신하지 않는다.
기존 Device Guard 차단을 우회하지 않았으며 이번 변경의 실제 게임/1080p 60FPS는 사용자 확인이 필요하다.

사용자: x64 Debug 빌드 후 `SG_GRIZZLY_PREVIEW=1`로 실행하여 원화 교체/접지/좌우/3패턴/
반피 포효/피격·쓰러짐/일시정지·재도전/저장 불러오기를 확인한다.
성능은 같은 Release·해상도·seed·기후·배치·카메라 조건으로 World/업로드/메모리/프레임 p95를 비교한다.
