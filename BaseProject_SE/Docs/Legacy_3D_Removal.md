# 사용하지 않는 3D 경로 제거 (2026-10-14)

## 범위

사용자의 3D 리소스 폐기 요청에 따라 복구용 ZIP 없이 영구 제거했다.
별도 FBX/BLEND/GLTF 원본은 없었으며, 과거 리소스는 C++에서 기본 도형을 조합하는 방식이었다.

삭제한 소스/헤더/테스트:

- ActorGeometry.cpp: 절차 메시와 Actor 연결용 전환 어댑터.
- ModelCache.cpp/.h 및 ModelCacheTests.cpp: 기린 도형 모델 팩토리/캐시.
- RenderQueue.cpp/.h: 3D 메시 인스턴싱/정적 청크 제출.
- RenderBounds.cpp/.h 및 RenderBoundsTests.cpp: 폐기한 3D 큐 전용 경계 검사.
- RendererLevel.cpp: 3D 레벨 출력 부분 제거. HUD는 RendererHUD.cpp로 분리하여 유지.
- TutorialView.cpp/.h: 참조 없는 과거 호환 별칭.
- Shaders/SolidRect.fs/.vs: 현재 사용하지 않는 초기 사각형 테스트 셰이더.

Renderer.cpp/.h의 Geometry/Vertex/ActorGeometryScope, 동물·인간·집·나무 생성,
legacy 3D 분기, shadow map 카메라/2048 텍스처/FBO, 구형 입자 모델/아틀라스와
사용하지 않는 VBO/프로그램도 제거했다. RenderShaders.h에는 현재 사용하는
화면 합성/블룸 셰이더만 남겼다. 프로젝트와 filters의 참조도 정리했다.
제거된 cpp의 오래된 obj 13개와 Debug/Release 출력의 SolidRect 셰이더 사본 4개를 삭제했다.

## 유지한 기능

- SpriteWorldRenderer, v5 정지 아틀라스 및 Walk 7종 시트.
- 고정 직교 쿼터뷰, XZ 이동/Y 높이, SceneGraph/Transform과 충돌/내비게이션.
- 기린 목/머리 Actor와 실제 채집·공격 판정.
- DayNightShadowController: 2D 접지 그림자의 방향/야간 생략에 필요하다.
- 기존 후처리, HUD/인벤토리, 한글, 미니맵, 계측, 모니터링, 퀘스트와 청크 수명.
- 게임 기획/개발 이력 문서는 삭제하지 않고 현재 구현과 구분해 보존했다.

프로파일 스키마의 과거 3D 카운터/패스 열거형은 기존 로그 호환을 위해 유지한다.
과거 모델/청크/3D shadow 지표가 0이어도 현재 2D가 실패했다는 뜻은 아니다.
render_target_estimated_bytes에서 더 이상 생성하지 않는 shadow map 용량을 제외했다.

## 확인 상태

프로젝트 XML 파싱, 소스 파일 참조와 삭제된 코드명 검색, clang-format만 확인했다.
빌드·실행은 수행하지 않았다. SimpleGame x64 Debug를 다시 빌드하여 초기화,
NPC/플레이어 보행, 목 공격/채집, HUD/Tab/C/미니맵, 낮밤/물/불과 청크 전환을 확인한다.
성능 비교는 같은 Release·seed·해상도에서 수행하며 초기화 단순화만으로 FPS 향상을 단정하지 않는다.
