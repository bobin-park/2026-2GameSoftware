# 겨울 그리즐리 3D 외형 검토 v01

2026-10-29. 기존 자체 제작 Grizzly_v02 콘셉트를 입체화한 Blender 외형 검토 단계다.
기존 2D 보스와 전투 규칙은 유지한다. 게임 적용, 골격, 가중치와 애니메이션은 이번 단계에 포함하지 않는다.

## 결과물

- 원본: `Art/Blender/Grizzly3D_v01/Woodland_Grizzly_3D_v01.blend`
- 이미지: 같은 폴더의 `Renders/`에 정면, 측면, 후면, 사선, 얼굴, 클레이, 게임 카메라 각도, 플레이어 크기 비교
- 텍스처: `Textures/`의 1024² 기본색 3종과 공통 roughness, OpenGL normal, height 맵. 원본에도 패킹했다.
- 생성/검사: `Tools/Blender/build_grizzly_3d.py`, `validate_grizzly_3d.py`, `render_grizzly_scale_review.py`

높은 어깨, 낮은 머리, 거대한 앞발과 구부러진 발톱, 겨울 눈 자국을 표현했다.
몸통·목·사지·발의 주 메시를 연결하고 털 덩어리, 입 안, 송곳니, 눈과 귀를 분리했다.
손그림 분위기는 붓결 재질, 표면 선과 Blender Freestyle 윤곽선으로 구성했다.

## 검사와 제작 경계

저장한 원본을 재개방해 주 메시 manifold, UV, 유한 좌표, 앞/뒷발 발톱 각 10개,
패킹 이미지 6개와 normal/bump 연결을 검사했다. 결과는 `validation.json`에 기록했다.
주 메시 정점 9,147개, 모델 객체 307개, 평가 후 삼각형 55,038개다.

현재는 제작용 원본이다. 표면 펜선은 `Coat_Ink_Guides_BAKE_LATER`에 분리되어 있으며
게임 전달 전 베이크·통합 및 메시 예산 검토가 필요하다. Freestyle은 Blender 검토용으로,
엔진에서 같은 윤곽선이 구현됐다는 의미가 아니다. `Presentation_NOT_EXPORT`는 조명·배경·카메라다.

크기 비교는 원숭이 1.4 / 보스 1.8의 제안 배율을 사용했다. 게임 수치나 충돌 크기를 변경하지 않았다.
Blender 렌더 및 원본 검사는 게임 실행·성능 검증을 대신하지 않는다.
다음 제작 단계는 승인 외형을 기준으로 사족 보행과 일어서기, 휩쓸기·내려찍기·솟구침에 필요한 골격을 구성하는 것이다.
