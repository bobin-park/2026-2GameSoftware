# 이족보행 기린 주인공

> 2026-10-14: 아래 ModelCache/도형 메시 설명은 과거 구현 이력이다. 해당 코드/테스트는 폐기했고 현재 기린은 2D 정지/보행 시트를 사용한다. 이동·목 공격 게임 규칙은 유지한다. Docs/Legacy_3D_Removal.md 및 Docs/Sprite_World_Rendering.md 참고.

## 조작

- 빈 땅 좌클릭: 클릭 지점의 월드 좌표를 목표로 고정하고 도착하면 이동을 종료한다. 이후 마우스 이동·드래그만으로 목표가 바뀌거나 이동이 재개되지 않는다. 새 좌클릭으로 목표를 바꾸며 WASD·대상 클릭·ESC·창 이탈로 이동을 취소한다. 첫 레벨에서는 격자 탐색으로 장애물을 우회하고 튜토리얼에서는 직선 충돌 정지를 사용한다.
- WASD: 기존 수동 이동을 유지하며 클릭 목표를 취소한다. Shift는 명시적인 달리기 선택이다.
- 적/채집물 좌클릭: 사거리와 장애물 조건이 맞으면 고개 숙이기 공격/채집. C·Space·J 공격 입력은 폐기했다. 범위 밖 대상 클릭은 이동을 멈추며 자동 접근·예약 공격은 하지 않는다.
- E: 대화·의뢰·전리품 회수. 약초/수지/햇돌은 직접 클릭해 채집한다.
- 목 동작 중 이동/재공격은 잠근다. 시작할 때 조준 방향을 고정하고, 커서 정보가 없으면 현재 방향을 사용한다.
- 일시정지, 입력 초기화, 포커스 이탈, 사망, 레벨 재시작 시 이동 목표/목 동작을 취소한다. 채집으로 열린 대화 중에는 목이 원래 자세로 돌아간다.

No Sleep은 **게임 규칙**이다. 수면·피로도·스태미나를 만들지 않으며 시간대 속도 배율도 없다. 걷기는 5.0, 기존 Shift 달리기는 6.5다. 실제 기린이 잠을 자지 않는다는 생물학적 주장은 아니다.

## ModelCache와 팩토리

ModelFactory::Create(ModelKind::BipedGiraffe)가 큐브·실린더·타원체를 조합해 몸통, 다리, 긴 목, 머리의 로컬 좌표 메시를 생성한다. 두 다리는 같은 메시를 공유한다. 황금색 피부, 갈색 무늬, 뿔·귀·주둥이로 기린 실루엣을 표현한다.

ModelCache::Get은 모델 종류를 키로 shared_ptr<const GiraffeModel>을 반환한다. 동일 캐시에서 반복 요청하면 같은 불변 객체를 반환하며 도형을 다시 생성하지 않는다. Actor별 위치·애니메이션은 공유 정점을 수정하지 않는다. 기존 InstanceQueue는 각 부품 메시를 GPU에도 캐싱한다.

캐시는 Renderer 수명 동안 유지한다. GPU 인스턴스 캐시를 먼저 해제한 후 ModelCache를 비운다. 메인 스레드 전용이며 런타임 외형 편집, 비동기 로딩, 디스크 모델 저장, 전체 주민 모델 캐시 이전은 이번 범위가 아니다.

## 목 자세와 판정

SceneGraph 구조:

```text
player
├─ player/giraffe/body
├─ player/giraffe/left_leg
├─ player/giraffe/right_leg
└─ player/giraffe/neck
   └─ player/giraffe/head
```

NeckActionComponent는 약 0.25초 숙이기 → 최대점 1회 판정 → 약 0.35초 복귀로 동작한다. smoothstep으로 목의 로컬 Pitch를 0→65도→0으로 보간한다. Transform은 T * R_yaw * R_pitch * Scale 순서이고 양의 Pitch는 로컬 +Y를 +Z(정면)로 기울인다. 플레이어 Yaw와 분리하므로 어느 방향에서도 뒤로 꺾이지 않는다. 목 기준점은 Y=1.1, 머리 연결점은 로컬 (0, 2.4, 0.4)이다. 목·머리 스케일은 항상 (1,1,1)이며 머리는 부모 회전을 그대로 따른다.

기본 변환의 최대점 머리 중심은 전방 약 2.34, 높이 약 1.75다. 약 2~3 단위 떨어져 대상을 클릭한다. 시작 시 예상 머리 위치의 히트박스와 장애물을 검사하고 최대점에서 실제 머리 Actor 위치로 재검사한다. 움직여 벗어난 적은 빗나갈 수 있다. 클릭한 대상만 피해/채집 대상이며 복귀 중 재공격은 불가능하다.

클릭 선택은 고정 쿼터뷰의 대상 몸체 높이를 지면에 투영한 선분과 커서 사이 거리로 판정하는 프로토타입이다. GPU 메시 픽킹/가림 판정은 아니며 공격 경로의 정적 장애물은 별도로 검사한다. 첫 레벨의 살아 있는 의뢰 적과 활성 약초, 튜토리얼 수지/햇돌이 대상이다. 주민 대화는 E를 유지한다.

머리 Actor의 실제 월드 위치에 반크기 (0.85, 1.8, 0.85)의 월드 축 정렬 트리거 박스를 놓고, 적 중심/채집물 점과 검사한다. 높이 여유는 지면 채집물과 인간 상체를 함께 지원하기 위한 프로토타입 값이다. 기존 XZ 경로 충돌 검사로 벽·물·바위 너머 타격을 차단한다. 정확한 메시 충돌이나 물리 엔진은 아니다.

한 동작에서 최대점 이벤트는 한 번만 발생한다. 적 하나당 해당 이벤트에서 한 번만 피해/처치 보상을 주며 이미 채집한 지점은 재처리하지 않는다. 최대점 계산에는 렌더링과 같은 SceneGraph 행렬을 사용한다. 플레이어 부모 변환은 반영하되 이 프로토타입의 지면 이동/충돌은 기존 월드 XZ 규칙을 유지한다. 제어기가 목/머리/다리의 로컬 자세를 매 업데이트 소유하므로 외부 코드가 같은 로컬 변환을 동시에 덮어쓰면 안 된다.

## 파일과 계측

- ModelCache.h/.cpp: 모델 팩토리·불변 CPU 모델 캐시.
- GiraffeController.h/.cpp: 쿼터뷰 지면 좌표 역변환, 클릭 이동, 조준, 기존 키보드 이동.
- NeckActionComponent.h/.cpp: 목 동작 상태·자세·최대점 이벤트·트리거 검사.
- WorldScene.cpp: 입력 요청/업데이트 순서와 Actor 자세 연결.
- FirstLevel.cpp: 실제 채집·피해·경험치·전리품 처리.
- RendererLevel.cpp: 공유 부품 모델을 Actor 행렬로 제출.

이동 목표는 클릭 시에만 갱신하고 고정 목표를 향한 바라보기에 최단 각도 보간을 적용한다. 우회 경로는 클릭/경유점 도달 또는 0.25초 간격으로 갱신한다. 매 프레임 모델 재생성이나 BFS는 하지 않는다. 클릭 후보 검색은 클릭 시에만 interaction 구간에서 계측한다. 기존 giraffe_movement/neck_action/neck_target_hits 계측과 CPU/GPU 모델 캐시는 유지한다.

## 사용자 검증

빌드·게임 실행·테스트 실행은 하지 않았다. Visual Studio x64 Debug로 기능을 확인하고 x64 Release로 성능을 비교한다.

1. 첫 레벨·튜토리얼에서 두 다리·긴 목·기린 머리가 보이며 주민은 기존 모델인지.
2. 해상도 변경/줌/카메라 이동 후 좌클릭 위치와 도착점이 일치하는지.
3. 첫 레벨 장애물 우회, 불가능한 위치 클릭, WASD 전환, Shift·포커스 이탈·ESC 동작.
4. 네 방향의 적·채집물 클릭 시 목이 앞으로 숙여졌다 복귀하고, 최대점 이전 타격·복귀 중 재공격·C/Space/J 공격이 없는지.
5. 적·채집물 반복 보상 방지, 벽 너머 타격 방지, 사망·N/R/T 전환 시 상태 초기화.
6. CPU 모델 캐시 miss는 최초 요청 때만, 이후 hit 증가인지. 그림자와 목 컬링이 정상인지.

CPU 테스트 소스 GiraffeTests.cpp는 최대점 이벤트/머리 크기/복귀/취소, 클릭 이동/낮밤 속도, 채집 타이밍을 다룬다. 다음 명령은 사용자가 실행한다.

```bat
cl /nologo /EHsc /std:c++14 /utf-8 /DNOMINMAX /I SimpleGame Tests\GiraffeTests.cpp SimpleGame\SceneGraph.cpp SimpleGame\WorldScene.cpp SimpleGame\FirstLevel.cpp SimpleGame\TimeWeatherManager.cpp SimpleGame\InfiniteWorldManager.cpp SimpleGame\HumanNPC.cpp SimpleGame\StatComponent.cpp SimpleGame\HarvestableObject.cpp SimpleGame\WorldManager.cpp SimpleGame\TutorialWorld.cpp SimpleGame\Profiler.cpp SimpleGame\GiraffeController.cpp SimpleGame\NeckActionComponent.cpp /Fe:GiraffeTests.exe
GiraffeTests.exe
```

ModelCacheTests.cpp는 반복 요청 포인터 동일성·불변 공유 수명을 검사한다. 별도 테스트 대상에서 SimpleGame.cpp를 제외한 게임 구현 파일과 기존 GLEW/freeglut/OpenGL/GDI 라이브러리를 연결한다. Geometry 구현이 Renderer.cpp에 있어 링크 의존성은 남지만 이 테스트 자체는 GL 컨텍스트를 생성하거나 GPU 메서드를 호출하지 않는다. FirstLevelTests도 클릭 지연 타격 규칙에 맞춰 수정했다. 모두 미실행 상태다.
